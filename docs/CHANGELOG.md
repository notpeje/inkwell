# Versions d'Inkwell

Une section par version publiée, la plus récente en haut, sous la forme
`## vX.Y.Z — AAAA-MM-JJ`. Rédigée par le skill `/release` ; la section du tag devient
le texte de la Release GitHub (`.github/workflows/release.yml`).

## v0.1.0 — 2026-12-13

Première version publiée.

**Nouveau**
- Éditeur léger en Qt 6 et QScintilla, sans moteur web : onglets, arborescence du projet
  avec icônes, thème sombre ou clair, fonctionne en déport d'écran.
- Coloration de Python, Java, C/C++, Bash, JavaScript, JSON, YAML (et Ansible), Markdown,
  SQL, HTML, CSS, XML, TOML, INI, CMake, Makefile ; choix du langage avec ctrl-shift-l.
- Multi-curseur, opérations de ligne, commentaires, raccourcis de Pulsar modifiables.
- Rechercher / remplacer (regex), recherche dans les fichiers du projet avec aperçu.
- Recherche floue de fichiers (ctrl-p), d'onglets (ctrl-b), palette de commandes
  (ctrl-shift-p).
- Snippets de Pulsar et complétion pendant la frappe, snippets personnels.
- Terminal intégré (ctrl-shift-t).
- Fichiers surveillés : rechargés s'ils changent sur le disque, bandeau en cas de conflit.
- Barre d'état : curseur, fins de ligne, encodage, langage, mémoire, branche Git (changement
  de branche d'un clic).
- Git : statut des fichiers dans l'arborescence, graphe des commits et des modifications
  en cours (ctrl-shift-g).
- `ik` sans argument ouvre le dossier courant comme projet.

**Sécurité**
- Ouvrir un dossier ou un dépôt piégé ne lance aucune commande : filtres et réglages git
  du dépôt neutralisés (sous-modules compris), liens symboliques et fichiers spéciaux
  écartés, infobulles affichées en texte brut.
