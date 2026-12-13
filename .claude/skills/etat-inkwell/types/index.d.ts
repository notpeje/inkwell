export type Statut = 'fait' | 'encours' | 'afaire' | 'na'
export type EtapeId = 'roadmap' | 'build' | 'validation' | 'docs' | 'commit' | 'push'
export type Etape = { id: EtapeId; titre: string; icone: string; statut: Statut; resume: string; details: string[] }
export type Etat = {
  branche: string
  heure: string
  etapes: Etape[]
}

declare module 'claude-code' {
  interface PluginState {
    'etat-inkwell': {
      etat: Shaped<Etat | null>
    }
  }
}
