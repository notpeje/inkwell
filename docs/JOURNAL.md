# Journal des sessions

Une entrée par session, la plus récente en bas : fait, décisions, problèmes, reste à faire.

## 2026-12-13 — Démarrage, étape 1
**Fait**
- Plan et architecture validés (voir `docs/ARCHITECTURE.md`).
- Dépôt git, licence GPL-3.0, `CMakeLists.txt` (bibliothèque `inkwell_core` + exécutable `iw`),
  `cmake/FindQScintilla.cmake`.
- `main.cpp` + `CommandLine` (interprétation de `iw`, `iw <dossier>`, `iw <fichiers…>`),
  option `--quit-after-start` pour les tests et la mesure du démarrage.
- `MainWindow` (séparateur, menus Fichier/Affichage, ctrl-\), `FileTree`, un QsciScintilla basique.
- Tests `tst_commandline`, `scripts/valider.sh`, `scripts/empreinte.sh`.
- Documentation : `CLAUDE.md`, `docs/`.
- Mod `etat-inkwell` (panneau d'état) : 13 tests verts, chargement réel vérifié (`/etat`).
  `tsc` absent de la machine : vérification des types non faite.

**Décisions**
- Tout le code sauf `main.cpp` dans une bibliothèque statique `inkwell_core`, liée par les tests.
- `tests/local.valide` = trace de validation, empreinte = sha256 des sources (pas le hash de commit).

**Reste à faire**
- Étape 2 : onglets et fichiers.

**Compilation (paquets installés)**
- Compilation sans avertissement, `tst_commandline` vert, `scripts/valider.sh` réussi.
- Mesure hors écran (`QT_QPA_PLATFORM=offscreen`, projet + 1 fichier) : démarrage 90 ms,
  RSS 53 Mo. Au-dessus de l'objectif de 50 Mo : à mesurer sous X (xcb) et à réduire à l'étape 9
  (pistes : malloc_trim, ne pas charger QFileSystemModel avant affichage, polices).

## 2026-12-13 — Étape 2, onglets et fichiers
**Fait**
- `EditorTab` (hérite de QsciScintilla) : chargement UTF-8, fichier absent = onglet vide créé
  au premier enregistrement, enregistrement atomique `QSaveFile` (repli en écriture directe),
  enregistrer sous, fins de ligne conservées, nom « sans titre ».
- `EditorTabs` (QTabWidget) : ouverture sans doublon, `●` sur l'onglet modifié, infobulle
  avec le chemin, onglets déplaçables, fermeture par la croix ou ctrl-w avec confirmation
  (Enregistrer / Ne pas enregistrer / Annuler), `confirmCloseAll` pour la fenêtre.
- `MainWindow` : menu Fichier complet (ctrl-n, ctrl-o, ctrl-shift-o, ctrl-s, ctrl-shift-s,
  ctrl-w, ctrl-q), titre `fichier[*] — projet`, confirmation dans `closeEvent`.
- Tests `tst_editortab` (9) et `tst_editortabs` (10 dont 3 cas de données). Validation verte.

**Décisions**
- Dialogues injectables et erreurs par signal (voir ARCHITECTURE).
- Ajout de ctrl-n (nouveau fichier sans titre), nécessaire pour « enregistrer sous ».
- Sans fichier ouvert, la zone d'édition est vide (plus d'éditeur créé au démarrage).

**Problème trouvé**
- Après ouverture, ctrl-z annulait le chargement et vidait le fichier : historique vidé
  (`SCI_EMPTYUNDOBUFFER`) après `setText`.

**Reste à faire**
- Étape 3 : config, thème, lexers.
- Raccourcis posés en dur dans `MainWindow` : à passer par `CommandRegistry` à l'étape 4.
