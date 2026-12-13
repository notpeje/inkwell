import { expect, test } from 'claude-code/testing'
import { evaluer, lireRoadmap, lireTrace } from '../hooks/evaluer'
import type { Mesures } from '../hooks/evaluer'

const trace = (empreinte: string) => `date: 2026-11-04\nempreinte: ${empreinte}\n`
const ROADMAP_FINIE = '## Étape 1 — Squelette\n- [x] a\n- [x] b\n\n## Plus tard\n- [ ] lsp\n'
const ROADMAP_EN_COURS = '## Étape 1 — Squelette\n- [x] a\n\n## Étape 2 — Onglets\n- [x] b\n- [ ] c\n- [ ] d\n'
const base: Mesures = {
  branche: 'main', heure: '12:00', statut: '', avanceRetard: '0\t0', sujetsAPousser: '',
  empreinte: 'abc', trace: trace('abc'), roadmap: ROADMAP_FINIE, apresBinaire: '', testsPerimes: '', apresJournal: '',
}
const statuts = (m: Mesures) => Object.fromEntries(evaluer(m).etapes.map(x => [x.id, x.statut]))
const etape = (m: Mesures, id: string) => evaluer(m).etapes.find(x => x.id === id)!

test('tout est à jour : toutes les étapes sont faites', () => {
  expect(evaluer(base).etapes.every(x => x.statut === 'fait')).toBe(true)
})

test('lecture de la roadmap : étapes, cases, « Plus tard » ignoré', () => {
  const r = lireRoadmap(ROADMAP_EN_COURS + '\n## Plus tard\n- [ ] x\n')
  expect(r.length).toBe(2)
  expect(r[1]).toEqual({ numero: 2, titre: 'Onglets', faites: 1, total: 3, restantes: ['c', 'd'] })
})

test('roadmap : à faire quand le reste est propre, en cours sinon', () => {
  const propre = etape({ ...base, roadmap: ROADMAP_EN_COURS }, 'roadmap')
  expect(propre.statut).toBe('afaire')
  expect(propre.resume).toBe('étape 2/2 · 1/3')
  expect(propre.details).toEqual(['Onglets', '[ ] c', '[ ] d'])
  expect(statuts({ ...base, roadmap: ROADMAP_EN_COURS, statut: ' M a\n' }).roadmap).toBe('encours')
  expect(statuts({ ...base, roadmap: null }).roadmap).toBe('na')
})

test('build : à faire sans binaire ou avec des sources plus récentes', () => {
  expect(statuts({ ...base, apresBinaire: null }).build).toBe('afaire')
  expect(statuts({ ...base, apresBinaire: 'src/main.cpp\n' }).build).toBe('afaire')
  expect(statuts(base).build).toBe('fait')
})

test('build : un test plus récent que son binaire, compté avec les sources', () => {
  const b = etape({ ...base, testsPerimes: 'tests/tst_theme.cpp\n' }, 'build')
  expect(b.statut).toBe('afaire')
  expect(b.resume).toBe('1 source modifiée')
  const deux = etape({ ...base, apresBinaire: 'src/main.cpp\n', testsPerimes: 'tests/tst_theme.cpp\n' }, 'build')
  expect(deux.resume).toBe('2 sources modifiées')
  // Sans binaire : jamais compilé, même si les tests sont à jour
  expect(etape({ ...base, apresBinaire: null }, 'build').resume).toBe('jamais compilé')
})

test('docs : à faire si le journal est antérieur aux sources ou absent', () => {
  expect(statuts({ ...base, apresJournal: 'src/a.cpp\n' }).docs).toBe('afaire')
  expect(statuts({ ...base, apresJournal: null }).docs).toBe('afaire')
})

test('un fichier modifié : commit à faire', () => {
  expect(statuts({ ...base, statut: ' M a\n?? b\n' }).commit).toBe('afaire')
})

test('une trace d\'une autre empreinte ne vaut plus', () => {
  expect(statuts({ ...base, empreinte: 'neuf' }).validation).toBe('afaire')
  expect(statuts({ ...base, trace: null }).validation).toBe('afaire')
  expect(statuts({ ...base, empreinte: null }).validation).toBe('na')
})

test('lecture d\'une trace', () => {
  expect(lireTrace('date: 2026-11-04\nempreinte: abc\n')).toEqual({ date: '2026-11-04', empreinte: 'abc' })
})

test('push', () => {
  expect(statuts({ ...base, avanceRetard: '0\t2' }).push).toBe('afaire')
  expect(statuts({ ...base, avanceRetard: null }).push).toBe('na')
})



const PANE = {
  plugin: 'etat-inkwell', component: 'Pane', requestId: 'etat-inkwell',
  props: { title: 'État d\'Inkwell', isFocused: false, bodyColumns: 71, placement: 'dock', scroll: { offset: 0, bodyRows: 40 }, view: {} },
} as const

// Le vrai enchaînement du panneau : seules ses entrées sont simulées (fichiers, processus, réseau)
const demarre = async ($: any, on: any, sortieGit: (args: string[]) => string, publiee: string | null = null) => {
  const contenus: Record<string, string> = { 'local.valide': trace('abc'), 'ROADMAP.md': ROADMAP_FINIE }
  on('session.root', () => ({ value: '/maison/ik' }))
  on('session.start', (_: unknown, e: { cwd: string }) => ({ cwd: e.cwd }))
  on('command.register', () => ({ value: { command: 'etat' } }))
  on('ui.open', () => ({ value: { isPlaced: true } }))
  on('clock.now', () => ({ value: new Date(2026, 10, 4, 12, 0).getTime() }))
  on('clock.every', () => ({ value: undefined }))
  on('store.get', () => ({ value: undefined }))
  on('store.set', () => ({ value: undefined }))
  on('fs.read', (_: unknown, e: { path: string }) => {
    const c = contenus[e.path.split('/').pop()!]
    if (c === undefined) throw new Error('absent')
    return { value: c }
  })
  on('process.run', (_: unknown, e: { argv: string[] }) => ({
    value: {
      exitCode: 0, stderr: '',
      stdout: e.argv[0] === 'git' ? sortieGit(e.argv.slice(1)) : e.argv[0] === 'scripts/empreinte.sh' ? 'abc\n' : '',
    },
  }))
  on('http.fetch', () => (publiee
    ? { value: { ok: true, status: 200, text: JSON.stringify({ version: publiee }) } }
    : { value: { ok: false, status: 503, text: '' } }))
  await $.session.start({ cwd: '/maison/ik', surface: 'terminal', isInteractive: true })
}
const propre = (args: string[]) =>
  args[0] === 'rev-parse' ? 'main\n' : args[0] === 'rev-list' ? '0\t0\n' : ''
const modifie = (args: string[]) => (args[0] === 'status' ? ' M a\n' : propre(args))

for (const surface of ['terminal', 'desktop'] as const) {
  test(`le panneau : tout est fait (${surface})`, async ($, on) => {
    await demarre($, on, propre)
    const ui = await $.ui.mount({ ...PANE, surface })
    expect((await ui.find({ type: 'Text', text: /6\/6/ }))?.text).toContain('6/6')
    expect((await ui.find({ type: 'Text', text: /tout est commité/ }))?.text).toContain('tout est commité')
    await ui.unmount()
  })

  test(`le panneau propose l'étape à faire (${surface})`, async ($, on) => {
    await demarre($, on, modifie)
    const ui = await $.ui.mount({ ...PANE, surface })
    expect((await ui.find({ type: 'Text', text: /← à faire/ }))?.text).toContain('← à faire')
    expect((await ui.find({ type: 'Text', text: /\[c\] commite/ }))?.text).toContain('commite les modifications')
    await ui.unmount()
  })

}
