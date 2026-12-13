# Architecture d'Inkwell

## Objectifs qui guident les choix
- Léger : < 50 Mo de RAM avec quelques fichiers, démarrage quasi instantané.
- Rendu logiciel Qt Widgets : fonctionne en xrdp / X forwarding.
- Dépendances : Qt 6 (Widgets ; Test pour les tests) et QScintilla, rien d'autre.
  Qt fournit le JSON, les processus (QProcess) et la surveillance de fichiers.

## Découpage

| Dossier | Classe | Rôle | État |
|---|---|---|---|
| `src/` | `main.cpp` | QApplication, QCommandLineParser, ouverture initiale | ✓ |
| `src/app` | `CommandLine` | chemins de la ligne de commande → projet + fichiers | ✓ |
| | `MainWindow` | assemble arbre + onglets, menus, barre d'état, confirmation à la fermeture | ✓ |
| | `CommandRegistry` | actions nommées (`core:save`…) → QAction ; pivot menus/palette/keymap | étape 4 |
| | `KeymapManager` | raccourcis par défaut + surcharges de la config | étape 4 |
| `src/config` | `Config` | `~/.config/inkwell/config.json`, défauts, signal `changed()` | étape 3 |
| `src/editor` | `EditorTab` | hérite de QsciScintilla, un par fichier : chargement, QSaveFile, état modifié | ✓ |
| | `EditorTabs` | QTabWidget, ouverture sans doublon, `●`, confirmations de fermeture | ✓ |
| | `LexerFactory` | extension → QsciLexer, + syntaxe de commentaire par langage | étape 3 |
| | `Theme` | thème sombre, couleurs des lexers et des marges | étape 3 |
| | `MultiCursor` | ctrl-d, ctrl-shift-l, ctrl-alt-↑/↓, ctrl-u, échap | étape 5 |
| | `LineOps` | commenter, supprimer, déplacer des lignes | étape 5 |
| `src/project` | `FileTree` | QTreeView + QFileSystemModel, une colonne | ✓ |
| | `ProjectIndex` | liste des fichiers du projet, construite au premier ctrl-p | étape 7 |
| | `FileWatcher` | QFileSystemWatcher, rechargement / conflit | étape 8 |
| `src/ui` | `FuzzyPopup` | popup générique champ + liste + score flou | étape 7 |
| | `FileFinder`, `CommandPalette` | ctrl-p, ctrl-shift-p, au-dessus de FuzzyPopup | étape 7 |
| | `FindBar` | rechercher/remplacer sous l'éditeur | étape 6 |

## Construction
- `inkwell_core` : bibliothèque statique avec **tout** sauf `main.cpp` ; les tests la lient.
- `iw` : `main.cpp` + ressources (`resources/inkwell.qrc`).
- `cmake/FindQScintilla.cmake` : `find_path(Qsci/qsciscintilla.h)` sous les dossiers d'en-têtes
  de Qt 6, `find_library(qscintilla2_qt6 …)`, cible importée `QScintilla::QScintilla`.
  `QScintilla_ROOT` permet d'indiquer une installation maison.

## Propriété des objets
Tout widget a un parent Qt (le séparateur, la fenêtre…). Ce qui n'est pas dans l'arbre
Qt est tenu par `std::unique_ptr`. Jamais de `new` sans parent ni de `delete` manuel.

## Flux
- **Démarrage** : `main` → `parseOpenRequest` → `MainWindow::openProject` puis `openFile` pour
  chaque fichier → `show()`. Rien d'autre n'est chargé (index du projet, lexers non utilisés).
- **Ouverture depuis l'arbre** : `FileTree::fileActivated(path)` → `MainWindow::openFile`
  → `EditorTabs::openFile` (onglet existant réactivé si le chemin normalisé est déjà ouvert).
- **Fermeture** : ctrl-w → `EditorTabs::closeTab` (confirmation si modifié) ;
  fermeture de la fenêtre → `EditorTabs::confirmCloseAll` dans `MainWindow::closeEvent`.
- **Commandes (à partir de l'étape 4)** : chaque fonction s'enregistre dans `CommandRegistry`
  sous un identifiant stable ; `KeymapManager` pose les raccourcis (défauts puis config) ;
  menus et palette lisent le registre.

## Décisions techniques
- **Multi-curseur** : Scintilla natif. `SCI_SETMULTIPLESELECTION`, `SCI_SETADDITIONALSELECTIONTYPING`,
  `SCI_SETMULTIPASTE`. ctrl-d = `SCI_MULTIPLESELECTADDNEXT` (après `SCI_TARGETWHOLEDOCUMENT`),
  ctrl-shift-l = `SCI_MULTIPLESELECTADDEACH`, ctrl-alt-↑/↓ = `SCI_ADDSELECTION` sur la ligne voisine
  (colonne visuelle conservée), ctrl-u = pile des sélections ajoutées + `SCI_DROPSELECTIONN`.
  Les raccourcis Scintilla par défaut en conflit sont retirés (`SCI_CLEARCMDKEY`).
- **Dialogues d'EditorTabs** : confirmation et choix du nom passent par des `std::function`
  remplaçables (`setCloseAsker`, `setPathAsker`) ; les erreurs sortent par le signal
  `errorOccurred`, affiché par `MainWindow`. Les tests n'ouvrent ainsi aucune fenêtre modale.
- **Chemins** : `EditorTab::normalizedPath` (canonique si le fichier existe, sinon absolu nettoyé)
  sert à reconnaître un fichier déjà ouvert. « Enregistrer sous » vers un fichier ouvert
  dans un autre onglet est refusé.
- **Chargement** : UTF-8, fin de ligne du fichier détectée (`\r\n`, `\r`, `\n`) et conservée ;
  l'historique d'annulation est vidé après chargement (sinon ctrl-z viderait le fichier).
  Attention en test : `QsciScintilla::append()` vide aussi l'historique.
- **TOML/INI** : QsciLexerProperties (pas de lexer TOML dans QScintilla).
- **Enregistrement** : QSaveFile (écriture atomique) ; il change l'inode, donc FileWatcher
  doit réarmer le chemin et ignorer l'événement causé par notre propre écriture.
- **Validation** : `scripts/valider.sh` écrit `tests/local.valide` (date + empreinte sha256 des
  sources). L'empreinte ne dépend pas du commit : commiter n'invalide pas la validation.

## Points d'accroche pour plus tard
- **LSP** (`src/lsp/`) : `LspClient` JSON-RPC sur QProcess (QJsonDocument), un par langage ;
  branché sur un signal `EditorTab::textChangedDebounced` ; diagnostics en indicateurs Scintilla,
  complétion via QsciAbstractAPIs ou liste maison, aller à la définition = commande du registre.
- **Terminal** (`src/terminal/`) : panneau sous les éditeurs dans un QSplitter vertical.
- **Git** (`src/git/`) : `git status --porcelain` via QProcess, décoration de FileTree
  par un QIdentityProxyModel.
- **Outil IA externe** (`src/tools/`) : `ExternalTool` lance une commande configurée via QProcess,
  envoie sélection/fichier sur stdin, résultat dans un onglet ou en remplacement. Aucune
  dépendance IA dans l'éditeur.
