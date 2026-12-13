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
| | `MainWindow` | assemble arbre + onglets, enregistre les commandes, menus, barre d'état | ✓ |
| | `CommandRegistry` | actions nommées (`core:save`…) → QAction ; pivot menus/palette/keymap | ✓ |
| | `KeymapManager` | notation Atom → QKeySequence, défauts + surcharges de la config | ✓ |
| `src/config` | `Config` | `~/.config/inkwell/config.json`, défauts, JSON invalide toléré, signal `changed()` | ✓ |
| | `EditorSettings` | struct des réglages de la section `editor` (valeurs par défaut) | ✓ |
| `src/editor` | `EditorTab` | hérite de QsciScintilla, un par fichier : chargement, QSaveFile, état modifié | ✓ |
| | `EditorTabs` | QTabWidget, ouverture sans doublon, `●`, confirmations, ordre d'utilisation (ctrl-tab) | ✓ |
| | `LexerFactory` | nom, extension ou `#!` → langage → QsciLexer, + syntaxe de commentaire | ✓ |
| | `Theme` | thèmes sombre et clair : lexers, marges, palette de l'application | ✓ |
| | `MultiCursor` | un par éditeur : ctrl-d, ctrl-shift-l, ctrl-u, curseurs voisins, ctrl-clic, échap, copier/coller multiples | ✓ |
| | `LineOps` | commenter, supprimer, déplacer, dupliquer, joindre, sélectionner des lignes (toutes les sélections) | ✓ |
| `src/project` | `FileTree` | QTreeView + QFileSystemModel, une colonne | ✓ |
| | `FileIconProvider` | icônes de l'arbre dessinées à la volée : dossier, étiquette colorée par langage, image, page | ✓ |
| | `ProjectIndex` | liste des fichiers du projet, construite au premier ctrl-p | étape 7 |
| | `FileWatcher` | QFileSystemWatcher, rechargement / conflit | étape 8 |
| `src/ui` | `AppStyle` | Fusion retouché (QProxyStyle) : croix de fermeture des onglets sobre | ✓ |
| | `MemoryIndicator` | mémoire résidente (« 38 Mo ») en gris pâle à droite de la barre d'état | ✓ |
| | `FuzzyPopup` | popup générique champ + liste + score flou | étape 7 |
| | `FileFinder`, `CommandPalette` | ctrl-p, ctrl-shift-p, au-dessus de FuzzyPopup | étape 7 |
| | `FindBar` | rechercher/remplacer sous l'éditeur | étape 6 |

## Construction
- `inkwell_core` : bibliothèque statique avec **tout** sauf `main.cpp` ; les tests la lient.
- `ik` : `main.cpp` + ressources (`resources/inkwell.qrc`).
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
- **Configuration** : aucun écran de réglages, uniquement config.json. Au démarrage,
  `MainWindow::reloadConfig` crée le fichier s'il manque (toutes les options, commentées)
  puis le lit ; `Config::changed` → `MainWindow::applyConfig` → palette de l'application +
  `EditorTabs::applySettings` (tous les éditeurs). Enregistrer config.json dans Inkwell
  (`EditorTab::saved` → `EditorTabs::fileSaved`) relit la config.
- **Commandes** : `MainWindow::registerCommands` enregistre chaque fonction dans
  `CommandRegistry` sous un identifiant stable (une QAction enfant du registre, ajoutée aussi
  à la fenêtre pour que son raccourci marche hors des menus) ; `buildMenus` remplit la barre
  de menus d'après `MainWindow::menuLayout` ; `KeymapManager::apply` pose les raccourcis,
  au démarrage (défauts, même si config.json est illisible) puis à chaque `Config::changed`
  (défauts + section `keymap`). Ses avertissements rejoignent ceux de la config dans la
  barre d'état. La palette (étape 7) lira le même registre.

## Décisions techniques
- **Multi-curseur** : sélections multiples natives de Scintilla (`SCI_SETMULTIPLESELECTION`,
  `SCI_SETADDITIONALSELECTIONTYPING`, `SCI_SETMULTIPASTE` = chaque sélection). ctrl-d =
  `SCI_MULTIPLESELECTADDNEXT` après `SCI_TARGETWHOLEDOCUMENT` : parti d'un simple curseur, mot
  entier ensuite (comme Pulsar), parti d'une sélection, n'importe quelle occurrence.
  ctrl-shift-l = `SCI_MULTIPLESELECTADDEACH`. Curseurs voisins : `SCI_ADDSELECTION` à la même
  colonne visuelle (`SCI_GETCOLUMN` / `SCI_FINDCOLUMN`), lignes trop courtes sautées comme
  Pulsar. ctrl-u : pile des sélections ajoutées + `SCI_DROPSELECTIONN` ; une entrée devenue
  introuvable (texte modifié depuis) est sautée. Échap garde la sélection 0 (la plus ancienne).
- **ctrl-clic** : le Scintilla de QScintilla 2.14 (Debian 13) ignore ctrl au clic, même avec
  la sélection multiple active ; `EditorTab::mousePressEvent` le gère (`SCI_POSITIONFROMPOINT`,
  hors des marges) : ajoute un curseur, ou retire celui qui est déjà là.
- **Copier / coller multiples** : `core:copy` / `cut` / `paste` passent par `MultiCursor` :
  plusieurs sélections copiées = une ligne chacune ; un collage d'autant de lignes que de
  sélections en donne une à chacune (comme Pulsar), sinon le texte entier à chacune.
- **Opérations de ligne** (`LineOps`) : sur les blocs de lignes de toutes les sélections
  (une sélection finie en début de ligne n'en prend pas la ligne ; blocs voisins fusionnés),
  une seule action d'annulation. Les sélections sont notées en (ligne, octet dans la ligne)
  avant la modification et reposées après, décalées au besoin. Déplacer échange le bloc et
  la ligne voisine en gardant chaque fin de ligne à sa place (`\r\n` conservés).
- **Touches de Scintilla retirées** : QScintilla réclame (ShortcutOverride) toute touche liée
  à l'une de ses commandes internes (ctrl-d dupliquer, ctrl-u minuscules, ctrl-l couper la
  ligne, échap, alt-shift-↑/↓ sélection rectangulaire…), avant les raccourcis de la fenêtre.
  À chaque `KeymapManager::apply` (signal `shortcutsApplied`), toutes les frappes des
  raccourcis posés sont retirées des commandes internes de chaque éditeur
  (`EditorTab::setReservedKeys`) ; les autres retrouvent leur touche d'origine.
- **Raccourcis** : de portée fenêtre (`Qt::WindowShortcut`). Les touches que QScintilla
  réclamerait lui sont retirées (voir plus haut) ; vraies frappes testées dans l'éditeur.
- **ctrl-tab (ordre d'utilisation)** : `EditorTabs` tient la liste des onglets du plus
  récent au plus ancien (`QPointer`, onglets fermés écartés à la lecture). Au premier
  ctrl-tab, la liste est figée et un filtre d'événements est posé sur l'application ; au
  relâchement de ctrl (ou d'une touche sans modificateur, pour un raccourci reconfiguré),
  le filtre est retiré et l'onglet atteint passe en tête. En test, `QTest::keyClick`
  relâche ctrl à chaque frappe : utiliser `keyPress`, ou envoyer les QKeyEvent à la main.
- **Raccourcis par défaut** : ceux de la keymap Linux de Pulsar ; une table dans `KeymapManager::defaultBindings` (comme les
  keymaps d'Atom), séparée de l'enregistrement des commandes. Le fichier config.json généré
  reçoit la liste (`KeymapManager::configHelp` → `Config::setKeymapHelp`).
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
- **Langage d'un fichier** : nom complet (`CMakeLists.txt`, `Makefile`, `.bashrc`…), puis
  extension, puis ligne `#!` (scripts sans extension). Recalculé au chargement et après
  « enregistrer sous ». Le lexer est créé par l'éditeur qui en a besoin, enfant de celui-ci.
- **Couleurs des lexers** : pas de table par lexer. `Theme::roleForStyle` range chaque style
  d'après sa description QScintilla (« Comment », « Double-quoted string »…) dans un rôle
  (commentaire, mot-clé, chaîne…), qui a une couleur. Un nouveau lexer est coloré sans code.
- **Ordre d'application du style** (`EditorTab::applyStyle`) : thème sur le lexer, `setLexer`,
  `setFolding`, puis `Theme::applyToEditor`. `setLexer` réinitialise les styles prédéfinis
  (numéros de ligne, accolades) et `setFolding` les couleurs des marqueurs de pliage.
- **Commentaires dans config.json** : `Config::stripComments` remplace `//` et `/* */` hors
  chaînes par des espaces avant `QJsonDocument` (positions d'erreur conservées). Le lexer
  JSON a `setHighlightComments(true)`.
- **Config invalide** : JSON illisible → valeurs en place gardées (défauts au démarrage),
  message dans la barre d'état ; clé de mauvais type → défaut pour cette clé + avertissement.
- **Icônes de l'arborescence** : `FileIconProvider` (QAbstractFileIconProvider) ; type tiré
  du nom seul (`LexerFactory::languageForFile`, aucun fichier lu), images avant XML (svg).
  Un `QIconEngine` dessine chaque glyphe à la taille demandée (net en HiDPI) ; les gris
  suivent la palette au moment du dessin. QFileSystemModel appelle le fournisseur depuis son
  fil de collecte : cache sous QMutex, et le modèle (unique_ptr) est détruit avant le
  fournisseur (ordre des membres de `FileTree`).
- **Style Qt** : Fusion (fixé dans `main`), qui suit la palette du thème ; thème clair =
  palette standard de Fusion. Enveloppé par `AppStyle` (QProxyStyle) : Fusion prend la croix
  des onglets dans le thème d'icônes du bureau (rouge vif sous Xubuntu) ; `AppStyle` la
  dessine en couleur du texte, estompée (onglets d'arrière-plan plus encore), avec un fond
  léger au survol.
- **Enregistrement** : QSaveFile (écriture atomique) ; il change l'inode, donc FileWatcher
  doit réarmer le chemin et ignorer l'événement causé par notre propre écriture.
- **Validation** : `scripts/valider.sh` écrit `tests/local.valide` (date + empreinte sha256 des
  sources). L'empreinte ne dépend pas du commit : commiter n'invalide pas la validation.

## Dépôt et publication
- Dépôt : `git@github.com:notpeje/inkwell.git` (SSH), branche `main`. Privé, public plus tard.
- Identité des commits fixée dans la config git **locale** du dépôt :
  `notpeje <3115145+notpeje@users.noreply.github.com>` (adresse masquée de GitHub).
- Règles, puisque tout l'historique sera public :
  - aucun secret, jeton, mot de passe, adresse e-mail ou chemin personnel dans les fichiers
    suivis, les messages de commit, les tests ou la documentation ;
  - exemples de chemins génériques dans les tests (`/home/u/…`) ;
  - fichiers locaux hors du dépôt : `build/`, `.claude/settings.local.json` et autres
    réglages personnels (`.gitignore`) ; `tests/local.valide` ne contient qu'une date et
    une empreinte ;
  - avant chaque push et avant le passage en public : recherche dans tout l'historique
    (`git grep … $(git rev-list --all)`) et contrôle des auteurs (`git log --format='%an <%ae>'`).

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
