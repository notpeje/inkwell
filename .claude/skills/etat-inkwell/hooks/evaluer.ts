import type { Etape, Etat } from '../types'

// Tout ce que le panneau mesure : evaluer() en déduit l'état, sans rien lire lui-même
export type Mesures = {
  branche: string
  heure: string
  roadmap: string | null // contenu de docs/ROADMAP.md
  apresBinaire: string | null // find src … -newer build/ik : sources plus récentes que le binaire, null sans binaire
  testsPerimes: string // tests/tst_X.cpp plus récents que build/tests/tst_X (ou sans binaire), tests/CMakeLists.txt
  apresJournal: string | null // find src … -newer docs/JOURNAL.md, null sans journal
  statut: string // git status --porcelain --untracked-files=all
  avanceRetard: string | null // git rev-list --left-right --count @{u}...HEAD, null sans branche suivie
  sujetsAPousser: string // git log @{u}..HEAD --format=%s
  empreinte: string | null // sortie de scripts/empreinte.sh, null s'il échoue
  trace: string | null // contenu de tests/local.valide
}

const lignes = (s: string) => s.split('\n').filter(l => l.trim() !== '')
const pluriel = (n: number, un: string, plusieurs: string) => `${n} ${n > 1 ? plusieurs : un}`
const chemin = (ligne: string) => {
  const p = ligne.slice(3)
  const fleche = p.indexOf(' -> ')
  return (fleche >= 0 ? p.slice(fleche + 4) : p).replace(/^"|"$/g, '')
}
const resumeListe = (l: string[]) => (l.length > 4 ? [...l.slice(0, 3), `+${l.length - 3} autres`] : l)

// Trace « clé: valeur » par ligne (date, empreinte…) : une validation ne vaut que pour son empreinte
export const lireTrace = (texte: string) => {
  const t: Record<string, string> = {}
  for (const l of lignes(texte)) {
    const i = l.indexOf(':')
    if (i > 0) t[l.slice(0, i).trim()] = l.slice(i + 1).trim()
  }
  return t
}

// Étapes de docs/ROADMAP.md : « ## Étape N — titre » suivi de cases « - [ ] » / « - [x] ».
// Les autres titres de niveau 2 (« Plus tard ») ferment la liste des étapes.
export type EtapeRoadmap = { numero: number; titre: string; faites: number; total: number; restantes: string[] }
export const lireRoadmap = (texte: string): EtapeRoadmap[] => {
  const etapes: EtapeRoadmap[] = []
  let courante: EtapeRoadmap | null = null
  for (const l of texte.split('\n')) {
    const titre = /^##\s+[ÉE]tape\s+(\d+)\s*[—–-]\s*(.+?)\s*$/.exec(l)
    if (titre) {
      courante = { numero: Number(titre[1]), titre: titre[2]!, faites: 0, total: 0, restantes: [] }
      etapes.push(courante)
      continue
    }
    if (/^##\s/.test(l)) { courante = null; continue }
    const caseCochee = /^\s*[-*]\s+\[([ xX])\]\s*(.*)$/.exec(l)
    if (courante && caseCochee) {
      courante.total++
      if (caseCochee[1] === ' ') courante.restantes.push(caseCochee[2]!.trim())
      else courante.faites++
    }
  }
  return etapes
}

export function evaluer(m: Mesures): Etat {
  const attente = lignes(m.statut).map(chemin)

  // BUILD : build/ik plus récent que ses sources, chaque test plus récent que le sien
  // (un test modifié ne recrée pas build/ik : le comparer à build/ik donnerait une fausse alerte)
  const apresBinaire = m.apresBinaire === null ? null : [...lignes(m.apresBinaire), ...lignes(m.testsPerimes)]
  const build: Etape = {
    id: 'build', titre: 'BUILD', icone: '⚙',
    statut: apresBinaire === null || apresBinaire.length ? 'afaire' : 'fait',
    resume: apresBinaire === null ? 'jamais compilé'
      : apresBinaire.length ? pluriel(apresBinaire.length, 'source modifiée', 'sources modifiées')
      : '✓ build/ik à jour',
    details: resumeListe(apresBinaire ?? []),
  }

  // VALIDATION : la trace de scripts/valider.sh ne vaut que pour son empreinte
  const t = m.trace ? lireTrace(m.trace) : null
  const valide = t !== null && m.empreinte !== null && t.empreinte === m.empreinte
  const validation: Etape = {
    id: 'validation', titre: 'VALIDATION', icone: '▣',
    statut: m.empreinte === null ? 'na' : valide ? 'fait' : 'afaire',
    resume: m.empreinte === null ? 'empreinte illisible' : valide ? `✓ le ${t?.date ?? '?'}`
      : t ? `modifié depuis le ${t.date ?? '?'}` : 'jamais validé',
    details: [],
  }

  // DOCS : le journal doit avoir été écrit après la dernière modification des sources
  const apresJournal = m.apresJournal === null ? null : lignes(m.apresJournal)
  const docs: Etape = {
    id: 'docs', titre: 'DOCS', icone: '▤',
    statut: apresJournal === null || apresJournal.length ? 'afaire' : 'fait',
    resume: apresJournal === null ? 'pas de docs/JOURNAL.md'
      : apresJournal.length ? `journal antérieur à ${pluriel(apresJournal.length, 'source', 'sources')}`
      : '✓ journal à jour',
    details: resumeListe(apresJournal ?? []),
  }

  const commit: Etape = {
    id: 'commit', titre: 'COMMIT', icone: '●',
    statut: attente.length ? 'afaire' : 'fait',
    resume: attente.length ? `${attente.length} en attente` : '✓ tout est commité',
    details: resumeListe(attente),
  }

  const ar = m.avanceRetard?.trim().split(/\s+/).map(Number)
  const avance = ar && ar.length === 2 && !ar.some(Number.isNaN) ? ar[1] ?? 0 : null
  const push: Etape = {
    id: 'push', titre: 'PUSH', icone: '↑',
    statut: avance === null ? 'na' : avance > 0 ? 'afaire' : 'fait',
    resume: avance === null ? 'pas de branche suivie' : avance > 0 ? `${avance} à pousser` : '✓ à jour avec origin',
    details: lignes(m.sujetsAPousser).slice(0, 3),
  }

  // ROADMAP : l'étape en cours est la première avec une case vide. Elle n'est « à faire »
  // (bouton e) que quand le reste est propre ; sinon elle est « en cours ».
  const etapes = m.roadmap === null ? [] : lireRoadmap(m.roadmap)
  const enCours = etapes.find(x => x.faites < x.total)
  const resteFini = [build, validation, docs, commit].every(x => x.statut !== 'afaire')
  const roadmap: Etape = m.roadmap === null || etapes.length === 0
    ? { id: 'roadmap', titre: 'ROADMAP', icone: '✎', statut: 'na', resume: 'docs/ROADMAP.md illisible', details: [] }
    : !enCours
      ? { id: 'roadmap', titre: 'ROADMAP', icone: '✎', statut: 'fait', resume: `✓ ${etapes.length} étapes finies`, details: [] }
      : {
          id: 'roadmap', titre: 'ROADMAP', icone: '✎',
          statut: resteFini ? 'afaire' : 'encours',
          resume: `étape ${enCours.numero}/${etapes.length} · ${enCours.faites}/${enCours.total}`,
          details: [enCours.titre, ...enCours.restantes.map(r => `[ ] ${r}`)],
        }

  return {
    branche: m.branche,
    heure: m.heure,
    etapes: [roadmap, build, validation, docs, commit, push],
  }
}
