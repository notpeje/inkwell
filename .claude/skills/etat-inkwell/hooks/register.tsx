import { atom, read, update } from 'claude-code'
import type { Register, EngineInterface } from 'claude-code'

import type { Etape } from '../types'
import { evaluer } from './evaluer'

const PANE = 'etat-inkwell'
const TITRE = 'État d\'Inkwell'
// Changer le shape dès que le type Etat change : l'état gardé d'une version précédente est alors ignoré
const etat = atom({ plugin: 'etat-inkwell', key: 'etat' } as const, null, { shape: 'etat-1' })
// Sources suivies par DOCS (la trace de validation n'en fait pas partie)
const SOURCES = ['src', 'tests', 'cmake', 'resources', 'translations', 'CMakeLists.txt']
// Sources de build/ik ; tests/ est suivi à part (TESTS_PERIMES)
const SOURCES_BINAIRE = ['src', 'cmake', 'resources', 'translations', 'CMakeLists.txt']
// Chaque tests/tst_X.cpp face à son binaire build/tests/tst_X (absent : à compiler), et
// tests/CMakeLists.txt face à build/build.ninja (régénéré par cmake quand il change)
const TESTS_PERIMES = [
  'for f in tests/tst_*.cpp; do',
  '  [ -e "$f" ] && [ "$f" -nt "build/tests/$(basename "$f" .cpp)" ] && echo "$f"',
  'done',
  '[ tests/CMakeLists.txt -nt build/build.ninja ] && echo tests/CMakeLists.txt',
  'true',
].join('\n')

// Palette : fond, texte
const COULEURS = {
  fait: { fond: '#1f7a4d', texte: 'white' },
  encours: { fond: '#2563eb', texte: 'white' },
  afaire: { fond: '#c0392b', texte: 'white' },
  ensuite: { fond: '#e67e22', texte: 'black' },
  na: { fond: '#555555', texte: 'white' },
} as const
type Role = keyof typeof COULEURS

let racine = ''
let enCalcul = false
let aRefaire = false // une demande arrivée pendant un calcul : on relance à la fin

const lancer = async ($: EngineInterface, cmd: string[]) =>
  (await $.process.run(cmd, { cwd: racine, timeoutMs: 10_000 }).catch(() => undefined)) ?? null
const sortie = async ($: EngineInterface, cmd: string[]) => {
  const r = await lancer($, cmd)
  return r && r.exitCode === 0 ? r.stdout : null
}
const git = ($: EngineInterface, ...args: string[]) => sortie($, ['git', ...args])
// Fichiers sources plus récents que la référence ; null si la référence n'existe pas
const plusRecents = ($: EngineInterface, reference: string, sources = SOURCES) =>
  sortie($, ['find', ...sources, '-type', 'f', '!', '-name', '*.valide', '-newer', reference])

async function rafraichir($: EngineInterface) {
  if (!racine) return
  if (enCalcul) { aRefaire = true; return }
  enCalcul = true
  aRefaire = false
  try {
    const [branche, statut, avanceRetard, sujets, empreinte, trace, roadmap, apresBinaire, testsPerimes, apresJournal, now] =
      await Promise.all([
        git($, 'rev-parse', '--abbrev-ref', 'HEAD'),
        git($, 'status', '--porcelain', '--untracked-files=all'),
        git($, 'rev-list', '--left-right', '--count', '@{u}...HEAD'),
        git($, 'log', '@{u}..HEAD', '--format=%s'),
        sortie($, ['scripts/empreinte.sh']),
        $.fs.read(`${racine}/tests/local.valide`).catch(() => null),
        $.fs.read(`${racine}/docs/ROADMAP.md`).catch(() => null),
        plusRecents($, 'build/ik', SOURCES_BINAIRE),
        sortie($, ['sh', '-c', TESTS_PERIMES]),
        plusRecents($, 'docs/JOURNAL.md'),
        $.clock.now(),
      ])
    const d = new Date(now)
    const nouvel = evaluer({
      branche: (branche ?? 'pas de dépôt').trim(),
      heure: `${String(d.getHours()).padStart(2, '0')}:${String(d.getMinutes()).padStart(2, '0')}`,
      statut: statut ?? '', avanceRetard, sujetsAPousser: sujets ?? '',
      empreinte: empreinte?.trim() || null, trace, roadmap, apresBinaire, testsPerimes: testsPerimes ?? '', apresJournal,
    })
    await update($, etat, () => nouvel)
  } finally {
    enCalcul = false
  }
  if (aRefaire) await rafraichir($)
}


// Ce que le bouton d'une étape à faire met dans la saisie (sans l'envoyer)
const AMORCES: Partial<Record<Etape['id'], { touche: string; texte: (x: Etape) => string }>> = {
  roadmap: { touche: 'e', texte: x => `continue l'étape en cours de docs/ROADMAP.md (${x.details[0] ?? x.resume})` },
  build: { touche: 'b', texte: () => 'compile Inkwell (cmake --build build) et corrige les erreurs' },
  validation: { touche: 'l', texte: () => 'lance scripts/valider.sh et corrige ce qui échoue' },
  docs: { touche: 'o', texte: () => 'mets à jour docs/ (ROADMAP, JOURNAL, ARCHITECTURE) avec le travail fait' },
  commit: { touche: 'c', texte: () => 'commite les modifications' },
  push: { touche: 'p', texte: () => 'pousse sur origin' },
}

const ouvrir = ($: EngineInterface) => $.ui.open({ id: PANE, title: TITRE, columns: 71 })

export const register: Register = on => {
  on('session.start', async ($, e, next) => {
    const r = await next(e)
    const root = (await $.session.root()).replace(/\/$/, '')
    if (!root.endsWith('/ik')) return r
    racine = root
    await $.command.register({ name: 'etat', description: `Ouvre le panneau « ${TITRE} »` })
    await rafraichir($)
    void ouvrir($)
    // Filet de sécurité pour les changements faits hors de Claude : la fin de tour fait l'essentiel
    $.clock.every(120_000, () => {
      void rafraichir($)
    })
    return r
  })

  on('command.run', { command: 'etat' }, async $ => {
    await rafraichir($)
    await ouvrir($)
    return { text: `Panneau « ${TITRE} » ouvert.` }
  })

  // Une lettre seule envoyée devient la demande de l'étape, si elle est à faire
  on('prompt.submit', async ($, e, next) => {
    const lettre = e.text.trim().toLowerCase()
    if (!racine || e.command || e.isMeta || !/^[a-z]$/.test(lettre)) return next(e)
    const s = await read($, etat)
    const x = s?.etapes.find(x => x.statut === 'afaire' && AMORCES[x.id]?.touche === lettre)
    return next(x ? { ...e, text: AMORCES[x.id]!.texte(x) } : e)
  }).catch(($, e, next) => next(e))

  on('turn.complete', async ($, e, next) => {
    const r = await next(e)
    if (racine && e.agentId === undefined) void rafraichir($).catch(() => undefined)
    return r
  }).catch(($, e, next) => next(e))

  on('tool.call', async ($, e, next) => {
    const r = await next(e)
    if (racine && (e.tool === 'Edit' || e.tool === 'Write' || e.tool === 'Bash')) {
      void rafraichir($).catch(() => undefined)
    }
    return r
  }).catch(($, e, next) => next(e))

  on('ui.render', { component: 'Pane', requestId: PANE }, async ($, e) => {
    const { Box, Text, Button } = $.ui.resolve(e)
    const s = await read($, etat)
    if (!s) return <Text dimColor>Lecture de l'état du projet…</Text>

    const largeur = Math.max(20, e.props.bodyColumns)
    const iAFaire = s.etapes.findIndex(x => x.statut === 'afaire')
    const role = (x: Etape, i: number): Role =>
      x.statut === 'afaire' ? (i === iAFaire ? 'afaire' : 'ensuite') : x.statut
    const faits = s.etapes.filter(x => x.statut === 'fait' || x.statut === 'encours').length

    const barreLong = Math.max(8, largeur - 12)
    const plein = Math.round((faits / s.etapes.length) * barreLong)

    const puce = (r: Role) => (r === 'afaire' ? '◎' : r === 'ensuite' || r === 'na' ? '○' : '◉')
    const lignesDetail = Math.max(1, Math.min(3, (e.viewport?.rows ?? 30) - 18))

    return (
      <Box flexDirection="column" width={largeur}>
        <Box justifyContent="space-between">
          <Text bold>{TITRE.toUpperCase()}</Text>
          <Text dimColor>ik · {s.branche}</Text>
        </Box>
        <Box>
          <Text color={faits === s.etapes.length ? '#1f7a4d' : '#2e9e66'}>{'█'.repeat(plein)}</Text>
          <Text dimColor>{'░'.repeat(barreLong - plein)}</Text>
          <Text bold> {faits}/{s.etapes.length}</Text>
          <Text dimColor>  {s.heure}</Text>
        </Box>
        <Text> </Text>
        {s.etapes.map((x, i) => {
          const r = role(x, i)
          const c = COULEURS[r]
          const focus = r === 'afaire'
          const details = focus || r === 'encours' ? x.details.slice(0, lignesDetail) : []
          const amorce = x.statut === 'afaire' ? AMORCES[x.id] : undefined
          const hauteur = 3 + details.length + (amorce ? 1 : 0)
          const dernier = i === s.etapes.length - 1
          const fil = Array.from({ length: hauteur }, (_, k) =>
            k === 1 ? puce(r) : k === 0 ? (i === 0 ? ' ' : '│') : dernier ? ' ' : '│')
          return (
            <Box key={x.id} flexDirection="row">
              <Box flexDirection="column" width={3}>
                {fil.map((g, k) => (
                  <Text color={k === 1 ? c.fond : undefined} dimColor={k !== 1}>{g}{k === 1 ? '─' : ' '}</Text>
                ))}
              </Box>
              <Box
                flexDirection="column" flexGrow={1} paddingX={1}
                borderStyle={focus ? 'double' : 'round'}
                borderColor={focus ? 'white' : c.fond}
                backgroundColor={c.fond}
              >
                <Box justifyContent="space-between">
                  <Text bold color={c.texte} backgroundColor={c.fond}>{x.icone} {x.titre}</Text>
                  <Text bold={focus} color={c.texte} backgroundColor={c.fond}>
                    {x.resume}{focus ? '  ← à faire' : ''}
                  </Text>
                </Box>
                {details.map(d => (
                  <Text color={c.texte} backgroundColor={c.fond} wrap="truncate-end">  ▸ {d}</Text>
                ))}
                {amorce && (
                  <Box justifyContent="flex-end">
                    <Button
                      key={`amorce-${x.id}`} plain hotkey={amorce.touche}
                      onPress={() => void $.prompt.fill({ text: amorce.texte(x) })}
                    >
                      <Text bold color={c.texte} backgroundColor={c.fond} wrap="truncate-end">[{amorce.touche}] {amorce.texte(x)}</Text>
                    </Button>
                  </Box>
                )}
              </Box>
            </Box>
          )
        })}
        {s.etapes.some(x => x.statut === 'afaire' && AMORCES[x.id]) && (
          <Text dimColor wrap="truncate-end">[lettre] : envoyer la lettre seule, ou ctrl+x tab puis la lettre</Text>
        )}
      </Box>
    )
  })
}
