# Architecture d'Inkwell

## Objectifs qui guident les choix
- Léger : < 50 Mo de RAM avec quelques fichiers, démarrage quasi instantané.
- Rendu logiciel Qt Widgets : fonctionne en xrdp / X forwarding.
- Dépendances : Qt 6 (Widgets, Network pour l'IA ; Test pour les tests), QScintilla et
  QTermWidget (terminal), rien d'autre.
  Qt fournit le JSON, les processus (QProcess) et la surveillance de fichiers.

## Découpage

| Dossier | Classe | Rôle | État |
|---|---|---|---|
| `src/` | `main.cpp` | QApplication, QCommandLineParser, ouverture initiale | ✓ |
| `src/ai` | `AiClient` | API compatible OpenAI (Qt Network) : `POST {url}/chat/completions`, `GET {url}/models` ; asynchrone, une requête à la fois, `QNetworkAccessManager` créé à la première requête ; pas de redirection suivie (la clé ne part pas ailleurs), clé jamais dans les messages | ✓ |
| | `AiCommenter` | `ai:comment-selection` : sélection + langage + syntaxe de commentaire (`EditorTab::commentSyntax`) envoyés, code commenté remis en une action annulable ; réponse écartée si le code a changé ou l'onglet est fermé | ✓ |
| | `AiReviewer` | `ai:explain-selection`, `ai:check-selection` : sélection envoyée (numérotée comme l'éditeur pour vérifier), réponse Markdown transmise à `AiResultView` ; code jamais modifié | ✓ |
| | `AiNoteWriter` | `notebook:ai-rewrite` : note entière envoyée avec le texte de son modèle (`type:`), réponse passée au garde-fou (`check`) puis proposée ; remplace la note sur `accept()` seulement, en une action (`EditorTab::restoreText`), si elle n'a pas changé. Mode `Draft` (`notebook:ai-draft`) : consigne de rédaction d'une fiche (date du jour fournie), garde-fou sans règle de longueur mais qui exige chaque mail et téléphone (9 derniers chiffres) du texte | ✓ |
| `src/app` | `FileSyncController` | relie onglets, FileWatcher et DiskChangeBar : rechargement, conflit, suppression | ✓ |
| | `SearchController` | relie barre de recherche, page de résultats, onglets et FileSearch : aperçu, dossier, tout remplacer | ✓ |
| | `RecoveryOffer` | bandeau des textes non enregistrés retrouvés, commun au code et au cahier | ✓ |
| | `CommandLine` | chemins de la ligne de commande → projet + fichiers | ✓ |
| | `HealthCheck` | `ik --doctor` : outils, configuration, dossier d'état ; rapport avec les commandes à lancer, sans fenêtre ni écriture | ✓ |
| | `MemoryTrimmer` | onglets fermés : mémoire rendue au système (`malloc_trim`) 2 s après le dernier | ✓ |
| | `AppSpace` | base d'une appli de la fenêtre (agents) : titre, réglages, fermeture, message ; créée au premier affichage | ✓ |
| | `MainWindow` | assemble arbre + onglets, enregistre les commandes, menus, barre d'état | ✓ |
| | `GitPages` | graphe et changements Git à droite des éditeurs, tenus à jour avec le dépôt | ✓ |
| | `TerminalPage` | terminal à droite des éditeurs : montrer, focus, `script:run` | ✓ |
| | `AgentHost` | agents de la fenêtre : `AgentRuns` commun au code et à l'appli, page « Agent » ; créés au premier usage | ✓ |
| | `MarkdownPreview` | aperçu Markdown du code : suit l'onglet courant, se ferme avec lui | ✓ |
| | `AiActions` | commandes de l'IA sur le code (commenter, expliquer, vérifier) et leur page de réponse | ✓ |
| | `CommandRegistry` | actions nommées (`core:save`…) → QAction ; pivot menus/palette/keymap | ✓ |
| | `KeymapManager` | notation Atom → QKeySequence, défauts + surcharges de la config | ✓ |
| `src/config` | `Config` | `~/.config/inkwell/config.json`, défauts, JSON invalide toléré, signal `changed()` ; relu aussi quand il change hors d'Inkwell (`MainWindow`) | ✓ |
| | `ConfigTemplate` | texte commenté de config.json à sa création, et sections ajoutées à un ancien fichier | ✓ |
| | `Language` | langue de l'interface : choix (config, système, sinon anglais), traductions et dates, avant la première fenêtre | ✓ |
| | `JsonText` | JSON commenté sans le reformater : commentaires ôtés, place d'une valeur | ✓ |
| | `EditorSettings` | struct des réglages de la section `editor` (valeurs par défaut) | ✓ |
| `src/editor` | `EditorTab` | hérite de QsciScintilla, un par fichier : chargement, QSaveFile, état modifié | ✓ |
| | `EditorAccessibility` | accessibilité de QScintilla en veille tant qu'aucun lecteur d'écran n'est actif (elle recompte le document à chaque mouvement du curseur) | ✓ |
| | `EditorTabs` | QTabWidget, ouverture sans doublon, `●`, confirmations, ordre d'utilisation (ctrl-tab) ; une colonne | ✓ |
| | `EditorColumns` | une ou deux colonnes d'`EditorTabs` : colonne active, tous les éditeurs ouverts, passage d'un côté à l'autre | ✓ |
| | `CodeHighlighter` | couleurs d'un bloc de code hors de l'éditeur (aperçu Markdown, réponses de l'IA) : lexers et thème des onglets dans un éditeur caché, créé au premier besoin ; blocs inchangés gardés d'un rendu à l'autre | ✓ |
| | `LexerFactory` | nom, extension ou `#!` → langage → QsciLexer, + syntaxe de commentaire | ✓ |
| | `CodeFont` | police du code par défaut (JetBrains Mono si installée, sinon système), variante sans ligatures, interligne égal | ✓ |
| | `Theme` | couleurs d'un thème appliquées aux lexers, aux marges et à la palette de l'application | ✓ |
| | `AppColor` | couleur d'une appli, à part des thèmes de code : `#rrggbb` ou thème, nuances tirées de la couleur avec contraste garanti | ✓ |
| | `ThemeCatalog` | les 20 thèmes intégrés (id, nom, lien, couleurs, 16 couleurs ANSI) ; liste commentée de config.json | ✓ |
| | `MultiCursor` | un par éditeur : ctrl-d, alt-f3, ctrl-u, curseurs voisins, ctrl-clic, échap, copier/coller multiples | ✓ |
| | `LineOps` | commenter, supprimer, déplacer, dupliquer, joindre, sélectionner des lignes (toutes les sélections) | ✓ |
| | `Reindenter` | calcul de l'indentation d'un texte selon le langage ; règles par famille dans `ReindentBlocks`, `ReindentScripts`, `ReindentMarkup`, `ReindentLevels` (interface interne `ReindentRules.h`) | ✓ |
| | `Snippet` | corps d'un snippet (syntaxe TextMate de Pulsar) → texte + champs (imbriqués, miroirs) ; indentation et fins de ligne de l'éditeur | ✓ |
| | `SnippetLibrary` | snippets fournis (`:/snippets/<langage>.json`, repris de Pulsar, lus au premier besoin) + `snippets.json` de l'utilisateur ; préfixe avant le curseur | ✓ |
| | `SnippetSession` | un par éditeur : snippet déployé, champs suivis pendant l'édition, tab / shift-tab, fin | ✓ |
| | `Autocomplete` | un par éditeur : liste de complétion native de Scintilla (snippets puis mots des onglets), ctrl-space, alt-shift-s | ✓ |
| | `SearchPattern` | même motif que TextSearch sur du texte brut (QRegularExpression), sans éditeur : recherche dans les fichiers | ✓ |
| | `TextSearch` | recherche / remplacement dans l'éditeur (Scintilla, ou PCRE pour les regex) : casse, mot entier, regex, groupes `$1` | ✓ |
| `src/git` | `GitRepository` | dépôt du projet via `git` (QProcess, sans verrou) : branche, amont ↑↓, état des fichiers ; relu sur changement de `.git`, enregistrement, retour dans la fenêtre | ✓ |
| | `GitLog` | historique pour le graphe : `git log --all --topo-order --decorate=full -z` (2000 commits au plus), lu à la demande, une commande à la fois | ✓ |
| | `GitGraphLayout` | placement des voies du graphe (colonne, segments entrant / sortant / traversant, couleur par voie) ; pur, sans widgets | ✓ |
| | `GitLogModel` | modèle table du graphe : description, auteur, date, commit court ; ligne « Modifications en cours » en tête ; voies recalculées à chaque historique | ✓ |
| | `GitBranches` | branches pour la barre d'état : `git for-each-ref refs/heads refs/remotes`, `git switch` (`--track` pour une distante, `-c` pour en créer une) ; à la demande, une commande à la fois | ✓ |
| | `GitCommand` | une commande git sans bloquer (QProcess) : lecture des filtres de la config puis la commande, résultat (sortie, erreur, code), abandon, sortie coupée ; utilisée par `GitRepository`, `GitLog`, `GitShow`, `GitBranches` | ✓ |
| | `GitSafety` | garde-fous de toute commande git face à un dépôt piégé : `core.fsmonitor`, hooks et descente dans les sous-modules coupés, filtres définis par le dépôt neutralisés, réseau interdit | ✓ |
| | `GitShow` | modifications sous le graphe : `git show --stat --patch <oid>`, ou `git diff HEAD` + fichiers non suivis ; à la demande, une lecture à la fois, coupée au-delà de 2 Mo | ✓ |
| `src/draw` | `DrawPage` | page de dessin : barre d'outils et feuille ; ni fichier ni onglet | ✓ |
| | `DrawImage` | image d'un `.excalidraw` pour l'aperçu | ✓ |
| | `DrawCanvas`, `TextOverlay` | feuille : souris, sélection, zoom, saisie du texte | ✓ |
| | `DrawScene`, `DrawElement` | éléments, annulation, format `.excalidraw` (champs inconnus gardés) | ✓ |
| | `DrawRenderer`, `RoughGenerator`, `StrokeSmoother`, `HandFont`, `ToolIcons` | tracé fait main (portage de rough.js), police Virgil, icônes | ✓ |
| `src/notebook` | `NotebookSpace` | le cahier : second espace de la fenêtre (onglets, arbre, recherche, ctrl-p, aperçu) sur son dossier ; état dans `<cahier>/.inkwell`, chemins relatifs ; créé à la première bascule | ✓ |
| | `NotebookHost` | le cahier dans la fenêtre : dossier, verrou (`NotebookClaim`), création, fermeture, export et import ; `MainWindow` le branche et l'affiche | ✓ |
| | `NoteRewriter` | notes réécrites sans les ouvrir : liens après un renommage, propriété du tableau ; rien sans le verrou | ✓ |
| | `NoteAiPage` | réécriture d'une note par l'IA : demande (`AiNoteWriter`), page de la proposition, accord ou refus | ✓ |
| | `NoteSaver` | enregistrement automatique des notes ; attend si le fichier du disque n'est plus celui qu'on connaît | ✓ |
| | `PageTab` | base d'une page posée sur l'`EditorTab` d'un fichier JSON : tient la page et le texte d'accord, montre le texte si le fichier est illisible | ✓ |
| | `DrawingTab` | `PageTab` d'un `.excalidraw` : une `DrawPage` | ✓ |
| | `TodoList` | liste de tâches d'un `.todo` (JSON, champs inconnus gardés) : à faire puis faites, annulation par instantanés, recherche dans le texte, filtres (tag, période en cours) ; sans widgets | ✓ |
| | `TodoPage` | page d'une liste : titre, champ d'ajout, tâches à faire (cocher, modifier, glisser) et faites repliées dans une seule zone qui défile ; garde ses touches | ✓ |
| | `TodoFilterBar` | rangée de filtres de la liste : pastilles de tags (un seul à la fois), période du … au …, « Effacer les filtres » ; émet, ne filtre pas | ✓ |
| | `TodoEditor` | modification d'une tâche sur sa ligne : tag et texte côte à côte, tab de l'un à l'autre, entrée / échap / clic ailleurs | ✓ |
| | `TodoDelegate` | ligne d'une tâche : rond à cocher, tag en pastille, texte, date (création ou fin), crayon et corbeille au survol | ✓ |
| | `TodoTab` | `PageTab` d'un `.todo` : une `TodoPage` | ✓ |
| | `WikiLinks` | lecture des `[[liens]]`, tags et propriétés ; réécriture ; Markdown pour l'aperçu | ✓ |
| | `NoteIndex` | index du cahier en tâche de fond, cache `.inkwell/index.json` ; résolution, rétroliens, renommage | ✓ |
| | `NoteLinks` | liens dans l'éditeur : couleur, ctrl-clic, complétion (`Autocomplete::setSource`) | ✓ |
| | `BacklinkFinder` | liste des notes qui mènent à celle-ci | ✓ |
| | `NotebookArchive` | cahier en un fichier `tar` chiffré par `gpg` (symétrique, AES-256) ; phrase de passe sur l'entrée standard, jamais gardée ; tar en clair seulement dans `.inkwell`, import plafonné par `--max-output` | ✓ |
| | `NotebookTransfer`, `ArchivePrompts` | export et import vus d'une fenêtre : questions, dates, échange des dossiers | ✓ |
| | `FrontMatter` | en-tête YAML : lire les propriétés, en changer une sans toucher au reste | ✓ |
| | `NoteTableView`, `NoteTableModel`, `NoteTableFilter` | tableau des fiches d'un type : colonnes, tri, filtre, saisie | ✓ |
| | `NoteTemplates`, `NewNoteDialog` | modèles (notes du dossier `Modèles`) et dialogue de création ; `templateText` : modèle brut montré à l'IA ; `forFolder` : modèle d'un dossier (ligne `dossier:`) | ✓ |
| | `NotebookClaim` | une seule fenêtre tient le cahier : `flock` sur `<cahier>/.inkwell/lock`, demande par socket locale, reprise forcée d'un tenant figé | ✓ |
| | `NotebookLocator` | dossier du cahier : réglé, demandé, créé ou refusé (racine, dossier personnel) | ✓ |
| `src/opencode` | `AgentFile` | en-tête d'un agent (nom, mode, modèle, règles V2 et V1), agents appelés, accès hors du dossier ; ce qui n'est pas compris est signalé ; pur | ✓ |
| | `AgentCatalog` | agents, commandes, skills et réglages d'un emplacement ; liste fermée de noms, bornée | ✓ |
| | `AgentTree` | liste groupée, chefs d'abord, exécutions en cours ; demande seulement | ✓ |
| | `AgentTerminals` | pile où se montrent les terminaux d'agents, une dans le code, une dans l'appli | ✓ |
| | `AgentPage` | page « Agent » du code : agents du projet, règles, consigne, terminal | ✓ |
| | `AgentRuns` | agents lancés, communs à la fenêtre : un `TerminalPanel` par agent et dossier, limites, dossiers refusés, programme | ✓ |
| | `AgentPanel` | colonne de droite : règles, consigne, dossiers, terminal ; demande seulement | ✓ |
| | `NewAgentDialog` | nom et emplacement d'un nouvel agent, fichier de départ | ✓ |
| | `AgentSpace` | l'appli : onglets, liste et exécution reliés | ✓ |
| `src/project` | `FileTree` | QTreeView + QFileSystemModel, une colonne | ✓ |
| | `GitStatusProxy` | QIdentityProxyModel entre le modèle de fichiers et FileTree : noms colorés d'après l'état Git (modifié, nouveau, conflit, ignoré), dossiers parents compris | ✓ |
| | `FileIconProvider` | icônes de l'arbre dessinées à la volée : dossier, image, page ; grises, accent sur la ligne choisie | ✓ |
| | `FileTreeDelegate` | ligne de l'arbre : nom estompé sauf le fichier courant, état Git en point à droite | ✓ |
| | `FileSearch` | recherche récursive dans un dossier, fil de fond ; remplacement sur le disque | ✓ |
| | `SearchHits` | structures des résultats (occurrences par fichier) | ✓ |
| | `ProjectIndex` | liste des fichiers du projet, construite en fond au premier ctrl-p, reparcourue à chaque ouverture | ✓ |
| | `FileWatcher` | QFileSystemWatcher + dossiers parents, empreinte du contenu connu, événements regroupés | ✓ |
| `src/terminal` | `ScriptRunner` | commande qui exécute un script Python ou Bash (interpréteur, environnement virtuel, apostrophes) ; pur, ne lance rien | ✓ |
| `src/terminal` | `TerminalColorScheme` | schéma .colorscheme assorti au thème, écrit dans ~/.cache/inkwell/terminal à l'ouverture du terminal | ✓ |
| | `TerminalPanel` | page à droite des éditeurs : un QTermWidget, shell lancé au premier usage, touches laissées au shell | ✓ |
| `src/config` | `AiSettings` | struct de la section `ai` (url, model, apiKey) ; `model` vide = IA désactivée | ✓ |
| `src/config` | `TerminalSettings` | struct de la section `terminal` (shell, police, taille, couleurs) | ✓ |
| `src/config` | `AgentSettings` | struct de la section `opencode` (programme, dossiers de chaque agent) | ✓ |
| `src/ui` | `AppColorIndicator`, `AppColorMenu` | couleur de l'appli affichée dans la barre d'état, menu pour en changer (`app:color`) ; demande seulement, `MainWindow` écrit | ✓ |
| | `SidePages` | pages à droite des éditeurs (code et cahier) : une visible à la fois, largeur, focus rendu | ✓ |
| | `AppBar`, `AppButton` | barre des applis à gauche, icônes dessinées, pastille ; demande seulement, `MainWindow` affiche | ✓ |
| | `AppStyle` | Fusion retouché (QProxyStyle) : onglets en pastilles et leur croix, barres de défilement fines, menus, champs et boutons plats, chevrons, lignes aérées (`setAiry`) | ✓ |
| | `RoundedPanel` | panneaux flottants : coins arrondis posés sur un widget, fond de la fenêtre (`backdrop`) | ✓ |
| | `ThemeIndicator` | nom du thème dans la barre d'état, menu pour en changer (`Config::writeTheme`) | ✓ |
| | `StatusItem` | élément de la barre d'état : texte réduit, couleur estompée suivant le thème, cliquable au besoin (fond au survol) | ✓ |
| | `EditorStatus` | barre d'état de l'éditeur courant : chemin, `ligne:colonne` (sélections), LF/CRLF (clic : conversion), encodage, langage (clic : ctrl-shift-l) | ✓ |
| | `GitBranchIndicator` | branche Git (« ⎇ main ↑1 ↓2 ») dans la barre d'état, masquée hors dépôt | ✓ |
| | `BranchSelector` | popup floue au clic sur la branche (ou `git:switch-branch`) : branches locales (actuelle en tête), distantes non suivies, « Créer la branche « nom » » en dernier ; erreur de git dans la barre d'état | ✓ |
| | `GitGraphView` | page du graphe Git à droite des éditeurs (place des résultats de recherche, l'un ou l'autre) : en-tête, liste des commits, et dessous le diff de la ligne choisie (QsciScintilla en lecture seule, QsciLexerDiff) ; ctrl-c copie le commit, échap ferme | ✓ |
| | `GitGraphDelegate` | dessin des voies (QPainter), des badges (branche, distante, étiquette, HEAD), du sujet et de la date courte | ✓ |
| | `ToolTip` | infobulle en texte brut (HTML échappé) pour tout texte venu du projet : chemins, lignes, branches | ✓ |
| | `AiIndicator` | état de l'IA dans la barre d'état (○ non configurée, ● prête, … en cours, ✕ erreur) ; clic : test de connexion (`GET /models`) | ✓ |
| | `MenuButton` | bouton ☰ : menu de la fenêtre (pas de barre de menus), en haut de l'arbre ou à gauche des onglets si l'arbre est caché | ✓ |
| | `AiProposalView` | page de validation d'une réécriture (cahier), à la place de l'aperçu : proposition dans un `EditorTab` en lecture seule ; lignes (marqueurs de fond 20 et 21) et mots (indicateur 20) changés d'après `LineDiff`, posés aussi dans la note et retirés à la fermeture ; défilement lié ; ctrl-entrée, échap, n / p | ✓ |
| | `AiResultView` | page de réponse de l'IA à droite des éditeurs (place des résultats et du graphe, une seule à la fois) : titre, origine, Markdown sans HTML brut (QTextBrowser, liens non suivis) ; échap ferme | ✓ |
| | `MarkdownBrowser` | Markdown rendu aux couleurs du thème (QTextBrowser), commun à l'aperçu et à l'IA : HTML brut montré en texte, images du projet seulement, ancres des titres | ✓ |
| | `MarkdownSource` | Markdown préparé pour Qt, hors du code : commentaires retirés, `:::` et attributs de Pandoc, largeur et texte des images | ✓ |
| | `MarkdownView` | aperçu de l'onglet Markdown courant, à droite des éditeurs : frappe suivie (délai selon la durée du rendu), liens | ✓ |
| | `MemoryIndicator` | mémoire résidente (« 38 Mo ») en gris pâle à droite de la barre d'état | ✓ |
| | `FuzzyMatcher` | score flou à la fzy (sous-suite sans casse ni accents, bonus début de mot / consécutif, nom de fichier) | ✓ |
| | `PanelHeader` | en-tête des pages de droite : titre, résumé, boutons, fermer | ✓ |
| | `PanelButton` | petit bouton d'en-tête à symbole dessiné (fermer, relire) | ✓ |
| | `DetailHeader` | sujet et détails au-dessus d'un commit | ✓ |
| | `ShortDate` | date courte des listes (heure, jour, ou jour et année) | ✓ |
| | `FuzzyPopup` | popup générique en haut de la fenêtre : champ + liste triée, touches, focus rendu ; coins arrondis et ombre peints dans ses marges | ✓ |
| | `FuzzyItemDelegate` | dessin d'une ligne : lettres trouvées en gras, raccourci à droite, détail dessous | ✓ |
| | `FileFinder` | ctrl-p (projet) et ctrl-b (onglets ouverts), « nom:ligne » | ✓ |
| | `LanguageSelector` | ctrl-shift-l : langage de l'onglet courant (détection automatique, texte brut, langages) | ✓ |
| | `CommandPalette` | ctrl-shift-p : commandes du registre, titre + identifiant + raccourci | ✓ |
| | `SearchResultsView` | page de résultats à droite des éditeurs : par fichier, aperçu des remplacements, clic | ✓ |
| | `SearchResultDelegate` | dessin d'une ligne de résultat : numéro, occurrence, ancien barré / nouveau en vert | ✓ |
| | `PaintedItemDelegate` | base des trois délégués ci-dessus : fond de ligne (sélection, survol) par le style, sans le texte | ✓ |
| | `DiskChangeBar` | bandeau au-dessus des éditeurs : fichier courant changé sur le disque (recharger / garder) ou supprimé (enregistrer / fermer) | ✓ |
| | `FindBar` | barre rechercher/remplacer sous les onglets : options, compteur, surlignage, touches des champs | ✓ |
| `src/app` | `BackupStore` | copies de secours des textes non enregistrés (`~/.local/state/inkwell/backups`), reprises après la mort d'une fenêtre (verrou) | ✓ |
| | `SessionStore` | onglets, colonnes, curseurs et dernier projet (`sessions.json`) | ✓ |
| | `FileActions` | créer, renommer (les onglets suivent), corbeille, depuis l'arborescence | ✓ |
| `src/editor` | `TextEncoding` | UTF-8, Latin-1, Windows-1252 : lecture, écriture, octets perdus signalés ; pur | ✓ |
| | `SymbolList` | fonctions et classes d'un texte Python ou Bash ; pur | ✓ |
| `src/lint` | `LintTool` | ruff et shellcheck : choix, arguments, lecture du JSON ; pur | ✓ |
| | `LintController` | analyse de l'onglet courant de chaque colonne en arrière-plan, processus borné | ✓ |
| `src/git` | `LineDiff` | différences ligne à ligne (Myers) ; pur | ✓ |
| | `GitGutter` | (un par colonne) changements de l'onglet courant par rapport à l'index, dans la marge ; rétablir un bloc | ✓ |
| | `GitChanges` | fichiers changés, indexation, commit, différences d'un fichier | ✓ |
| `src/ui` | `NoticeBar` | bandeau texte + deux boutons (base de `DiskChangeBar`, récupération) | ✓ |
| | `LintIndicator` | erreurs et remarques dans la barre d'état ; clic : problème suivant | ✓ |
| | `SymbolSelector`, `GoToLine` | ctrl-r et ctrl-g | ✓ |
| | `DiffView` | différences colorées en lecture seule, ligne cliquée → ligne du fichier | ✓ |
| | `GitChangesView` | page des changements : cases, différences, message et commit | ✓ |

## Construction
- `inkwell_core` : bibliothèque statique avec **tout** sauf `main.cpp` ; les tests la lient.
- `ik` : `main.cpp` + ressources (`resources/inkwell.qrc`).
- `cmake/FindQScintilla.cmake` : `find_path(Qsci/qsciscintilla.h)` sous les dossiers d'en-têtes
  de Qt 6, `find_library(qscintilla2_qt6 …)`, cible importée `QScintilla::QScintilla`.
  `QScintilla_ROOT` permet d'indiquer une installation maison.
- Préfixe `IK_` pour les options CMake (`IK_BUILD_TESTS`, `IK_LTO`) et les définitions
  (`IK_VERSION`), `ik_add_test` dans `tests/` (plus aucun `IW`/`iw` de l'ancien nom).
- Installation : `bin/ik`, `share/applications/inkwell.desktop`,
  `share/icons/hicolor/scalable/apps/inkwell.svg`. Le nom du `.desktop` est celui passé à
  `QApplication::setDesktopFileName` : la classe de fenêtre X11 est `ik`, `inkwell`
  (`StartupWMClass=inkwell`). `tst_install` installe dans un préfixe temporaire.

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
  `MainWindow::reloadConfig` crée le fichier s'il manque (toutes les options, commentées ;
  droits 600, il peut recevoir une clé d'API)
  puis le lit ; `Config::changed` → `MainWindow::applyConfig` → palette de l'application +
  `EditorTabs::applySettings` (tous les éditeurs). Enregistrer config.json dans Inkwell
  (`EditorTab::saved` → `EditorTabs::fileSaved`) relit la config ; modifié ailleurs, il est
  relu par `m_settingsWatcher` (voir « Relecture de config.json et snippets.json »).
- **Commandes** : `MainWindow::registerCommands` (une méthode `register…Commands` par
  menu ; `addEditorCommand` pour celles qui agissent sur l'éditeur courant) enregistre
  chaque fonction dans `CommandRegistry` sous un identifiant stable (une QAction enfant du registre, ajoutée aussi
  à la fenêtre pour que son raccourci marche hors des menus) ; `buildMenus` remplit la barre
  de menus d'après `MainWindow::menuLayout` ; `KeymapManager::apply` pose les raccourcis,
  au démarrage (défauts, même si config.json est illisible) puis à chaque `Config::changed`
  (défauts + section `keymap`). Ses avertissements rejoignent ceux de la config dans la
  barre d'état. La palette (`CommandPalette`) lit le même registre.
- **Surveillance du disque** : `EditorTabs::editorOpened` → `FileSyncController::track` →
  `FileWatcher::watch` (référence = contenu du disque). Chaque `EditorTab::saved` et
  `filePathChanged` refait la référence (ou change de chemin) ; destruction de l'onglet →
  `unwatch`. `FileWatcher::fileChanged` → rechargement si l'éditeur n'est pas modifié, sinon
  `DiskState::Changed` ; `fileRemoved` → `Removed` (onglet « (supprimé) ») ; `fileRestored`
  → `Synced`. `DiskChangeBar` suit l'onglet courant et se montre hors de `Synced`.
- **Deux colonnes** : clic droit → `FileTree::openBesideRequested` → `EditorColumns::openBeside`. Déjà
  ouvert : `releaseEditor` puis `adoptEditor`, le même `EditorTab` change de `EditorTabs` (texte, curseur et
  historique intacts, `editorOpened` non émis : les suivis en place continuent). Les classes communes
  (`SearchController`, `FileSyncController`, `BackupStore`, `FileActions`, `LintController`, `FileFinder`…)
  reçoivent un `EditorColumns` ; le cahier et les agents en ont un à une seule colonne. La colonne active suit
  `QApplication::focusChanged`, sauf quand le focus fuit un widget qui se cache : il revient à l'active.
  `currentEditorChanged` ne parle que de la colonne active, `shownEditorsChanged` des deux. Gauche vidée :
  les deux `EditorTabs` échangent leurs places, `left()` n'est jamais vide si l'autre ne l'est pas.
- **Terminal** : page de droite comme les autres (`SidePages`). Premier
  ctrl-shift-t → `TerminalPage` crée le `TerminalPanel` (deux cinquièmes de la largeur)
  puis `start` lance le shell dans le projet, sinon le dossier du fichier courant, sinon
  `$HOME`. `QTermWidget::finished` (exit) → le QTermWidget est jeté (`deleteLater`), le
  panneau caché, le focus rendu à l'éditeur ; le ctrl-shift-t suivant relance un shell.
  `Config::changed` et `KeymapManager::shortcutsApplied` → `TerminalPage::applySettings`.
  `openProject` avec un shell lancé → `TerminalPanel::changeDir` : ` cd -- '<dossier>'`
  envoyé seulement si le shell est à l'invite (`getForegroundProcessId() == getShellPID()`),
  espace devant pour rester hors de l'historique ; occupé : message dans la barre d'état.
- **Taille du terminal** : QTermWidget coupe les lignes affichées quand il rétrécit. Une bascule
  de page passe par des largeurs quelconques (dont 0) : `TerminalPanel` ne retaille le terminal
  qu'une fois la taille stable (minuterie à 0) et jamais caché ; `showTerminal` lui rend sa largeur.
- **Exécuter le script** : ctrl-shift-r → `TerminalPage::runScript` : langage, enregistrement au
  besoin, `ScriptRunner::command`, `showTerminal`, `TerminalPanel::run`. `env -C` plutôt que `cd` :
  le shell garde son dossier, et la syntaxe vaut pour bash, zsh et fish. Shell tout juste lancé
  (rien affiché) : la commande est envoyée quand même, le tty la garde jusqu'à l'invite. Un
  caractère de contrôle (`isSafeToType`) agirait comme une touche même entre apostrophes : refusé
  dans `run` et `changeDir`.
- **Recherche floue** : ctrl-p / ctrl-b / ctrl-shift-p → `MainWindow` crée la popup au premier
  usage (enfant de la fenêtre, rien au démarrage). ctrl-p fixe la racine de `ProjectIndex`
  (projet, sinon dossier du fichier courant) et le reparcourt en fond ; la liste précédente
  reste affichée, puis `ProjectIndex::updated` la remplace en gardant le motif.

## Décisions techniques
- **Multi-curseur** : sélections multiples natives de Scintilla (`SCI_SETMULTIPLESELECTION`,
  `SCI_SETADDITIONALSELECTIONTYPING`, `SCI_SETMULTIPASTE` = chaque sélection). ctrl-d =
  `SCI_MULTIPLESELECTADDNEXT` après `SCI_TARGETWHOLEDOCUMENT` : parti d'un simple curseur, mot
  entier ensuite (comme Pulsar), parti d'une sélection, n'importe quelle occurrence.
  alt-f3 = `SCI_MULTIPLESELECTADDEACH`. Curseurs voisins : `SCI_ADDSELECTION` à la même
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
- **Réindenter** (`Reindenter`, appelé par `LineOps::reindent`) : seuls les blancs de début
  de ligne changent. Chaînes et commentaires viennent des styles du lexer, sauf HTML, XML,
  YAML et CMake, lus directement (le lexer CMake ignore `[[ … ]]`). Contenu des chaînes,
  heredocs et `<pre>` intact ; suites d'instruction décalées avec leur première ligne, pour
  garder l'alignement manuel. Python et YAML : la structure est relue après coup, et rien
  n'est modifié si elle diffère ; refus aussi si un bloc Bash, CMake ou XML est mal fermé.
  Une sélection se cale sur la ligne qui la précède. Le texte changé est remplacé d'une
  pièce : un remplacement par ligne prend un temps quadratique dans QScintilla.
- **Touches de Scintilla retirées** : QScintilla réclame (ShortcutOverride) toute touche liée
  à l'une de ses commandes internes (ctrl-d dupliquer, ctrl-u minuscules, ctrl-l couper la
  ligne, échap, alt-shift-↑/↓ sélection rectangulaire…), avant les raccourcis de la fenêtre.
  À chaque `KeymapManager::apply` (signal `shortcutsApplied`), la première frappe
  des raccourcis posés est retirée des commandes internes de chaque éditeur
  (`EditorTab::setReservedKeys`) ; les autres retrouvent leur touche d'origine. La suite
  d'une séquence n'est pas retirée : Qt la donne au raccourci sans consulter l'éditeur, et
  `alt-g down` priverait sinon l'éditeur de la flèche ↓.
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
- **Snippets** : contenu repris des paquets `language-*` de Pulsar (MIT), converti une fois
  de CSON en JSON (un fichier par langage, `resources/snippets/`, mention MIT à côté) et
  modernisé ; seuls les langages qu'Inkwell reconnaît. Les sections de Pulsar propres à un
  contexte (dans une balise HTML, dans une classe JS…) sont écartées : Inkwell ne connaît
  que le langage du fichier. `resources/snippets.qrc` est compilé dans `inkwell_core`
  (`Q_INIT_RESOURCE` dans `SnippetLibrary`, bibliothèque statique) pour que les tests y aient
  accès. Snippets perso : `snippets.json` à côté de config.json, tenu par `MainWindow`
  (`std::unique_ptr`), relu au démarrage et à chaque enregistrement dans Inkwell.
- **Relecture de config.json et snippets.json** : un `FileWatcher` de `MainWindow`
  (`m_settingsWatcher`) suit les deux fichiers ; un changement fait hors d'Inkwell les relit.
  Enregistrés dans Inkwell, ils sont relus aussitôt (`onFileSaved`) et la référence du
  watcher est refaite, pour que l'événement disque qui suit ne relise pas une seconde fois.
- **Champs d'un snippet** : positions suivies à la main sur `SCN_MODIFIED` (insertion,
  suppression), pas par indicateur Scintilla : un champ vide (`$1`, `$0`) n'a pas d'étendue
  à marquer. Règles : une insertion dans le champ courant (limites comprises) l'agrandit,
  ainsi que les champs qui le contiennent (parenté gardée par `Snippet`) ; une insertion à la
  limite d'un autre champ le décale ; un champ effacé avec celui qui le contenait est sauté.
  Les miroirs sont des sélections multiples natives (saisie sur toutes). Annuler / rétablir,
  échap, $0 ou le curseur hors du snippet (vu à `cursorPositionChanged`, donc au dessin)
  terminent la session. Le déploiement est une seule action d'annulation.
- **Complétion** : liste « utilisateur » de Scintilla (`showUserList`, `userListActivated`),
  ordre `SC_ORDER_CUSTOM` (le tri est le nôtre : snippets puis mots, score de
  `FuzzyMatcher`, première lettre imposée), séparateur de type `\x1e` (des noms de snippets
  contiennent « ? »). La liste est recalculée après chaque frappe dans
  `EditorTab::keyPressEvent` (après Scintilla, qui sinon refiltrerait à sa façon).
  Mots d'un document gardés en cache, relus seulement s'il a changé, au plus 5000, sur les
  2 premiers millions de caractères. Échap : `EditorTab::event` prend le ShortcutOverride
  quand une liste ou un snippet est en cours, sinon il va à `editor:consolidate-selections`.
  Attention en test : `QsciScintilla::selectedText()` et `cursorPositionChanged` dépendent de
  `SCN_UPDATEUI`, émis au dessin ; lire les sélections avec `MultiCursor::ranges`.
- **Ansible** : langage à part (lexer YAML) pour que ses snippets (`copy`, `file`, `user`…)
  n'apparaissent pas dans les autres YAML. Reconnu au chemin seulement (pas de lecture du
  contenu) : un `.yml`/`.yaml` sous `roles/*/{tasks,handlers,defaults,vars,meta}/`,
  `group_vars/`, `host_vars/`, `ansible/`, `playbooks/`, ou nommé `playbook*`, `site`.
  Ailleurs : ctrl-shift-l. L'icône de l'arborescence passe donc le chemin entier à
  `LexerFactory::languageForFile`. Snippets écrits pour Inkwell (`resources/snippets/ansible.json`),
  indentation de 2 espaces en clair (un `\t` vaudrait la largeur de tabulation de l'éditeur).
- **Terminal (QTermWidget)** : seule dépendance hors Qt et QScintilla, choisie (demandé)
  plutôt qu'un émulateur VT maison. Bibliothèque liée (0,3 Mo de PSS au démarrage) mais
  widget créé au premier usage. La cible CMake de Debian cite `libutf8proc.so`, que
  `libqtermwidget-dev` n'installe pas : le `CMakeLists.txt` écarte les chemins absents de
  `INTERFACE_LINK_LIBRARIES` (inutiles pour lier une bibliothèque partagée). Touches : les
  raccourcis sont de portée fenêtre ; un filtre sur l'affichage du terminal (focus proxy du
  QTermWidget) accepte le `ShortcutOverride` de toute frappe sans ctrl+shift
  (`TerminalPanel::keyGoesToShell`), sauf celles des pages de droite et des applis
  (`KeymapManager::terminalShortcuts`, `setReservedKeys`). ctrl-shift-c / v sont pris au KeyPress. `core:copy` / `core:paste`
  (menu) visent le terminal s'il a le focus. Couleurs : schéma assorti au thème
  (`TerminalColorScheme`, passé par son chemin complet à `setColorScheme`) ; `DarkPastels` /
  `BlackOnWhite` si le cache n'est pas inscriptible. `TERM=xterm-256color` et
  `COLORTERM=truecolor` ajoutés à l'environnement.
  Raccourci : ctrl-shift-t (choix de l'utilisateur, libre dans Inkwell, et pris par
  Inkwell même depuis le terminal puisqu'il est en ctrl+shift) ; ctrl-` et ctrl-²
  retirés à l'étape 57. Raccourci sans commande : `EditorTab` n'écrit pas son caractère, ce que ferait QScintilla.
- **TOML/INI** : QsciLexerProperties (pas de lexer TOML dans QScintilla).
- **Langage d'un fichier** : nom complet (`CMakeLists.txt`, `Makefile`, `.bashrc`…), puis
  extension, puis ligne `#!` (scripts sans extension). Recalculé au chargement et après
  « enregistrer sous ». Le lexer est créé par l'éditeur qui en a besoin, enfant de celui-ci.
  Un langage choisi à la main (ctrl-shift-l, `EditorTab::forceLanguage`) passe avant tout et
  reste jusqu'à la fermeture de l'onglet (rechargement et « enregistrer sous » compris), comme
  dans Pulsar ; « Détection automatique » (`clearForcedLanguage`) revient aux règles ci-dessus.
  Rien n'est mémorisé entre deux sessions.
- **Couleurs des lexers** : pas de table par lexer. `Theme::roleForStyle` range chaque style
  d'après sa description QScintilla (« Comment », « Double-quoted string »…) dans un rôle
  (commentaire, mot-clé, chaîne…), qui a une couleur. Un nouveau lexer est coloré sans code.
- **Thèmes** (`ThemeCatalog`) : une table de couleurs par thème, en C++ (pas de fichier à
  lire au démarrage, pas de thème perso : choix de l'utilisateur). Réglé par
  la clé `theme` de config.json, dont le commentaire liste les thèmes avec un lien d'exemple,
  généré depuis la table (`configHelp`) pour ne jamais diverger. Thème par défaut (et repli
  d'un nom inconnu) : `ThemeCatalog::defaultId()` = `minuit`, choix de l'utilisateur.
  Le menu de la barre d'état écrit cette clé (`Config::writeTheme`) en ne remplaçant que sa
  valeur dans le texte : réécrire le JSON perdrait les commentaires.
  Ajouter un thème = une entrée de `specs` ; `tst_theme` vérifie contrastes et cohérence sombre/clair.
- **Ordre d'application du style** (`EditorTab::applyStyle`) : thème sur le lexer, `setLexer`,
  `setFolding`, puis `Theme::applyToEditor`. `setLexer` réinitialise les styles prédéfinis
  (numéros de ligne, accolades) et `setFolding` les couleurs des marqueurs de pliage.
- **Commentaires dans config.json** : `Config::stripComments` remplace `//` et `/* */` hors
  chaînes par des espaces avant `QJsonDocument` (positions d'erreur conservées). Le lexer
  JSON a `setHighlightComments(true)`.
- **Config invalide** : JSON illisible → valeurs en place gardées (défauts au démarrage),
  message dans la barre d'état ; clé de mauvais type → défaut pour cette clé + avertissement.
- **Icônes de l'arborescence** : `FileIconProvider` (QAbstractFileIconProvider) ; type tiré
  du nom seul (aucun fichier lu) : dossier, image ou page. Pas de couleur par langage : avec
  les couleurs de Git, l'arbre en avait trop (avis de l'utilisateur, étape 23).
  Un `QIconEngine` dessine chaque glyphe à la taille demandée (net en HiDPI) ; les gris
  suivent la palette au moment du dessin. QFileSystemModel appelle le fournisseur depuis son
  fil de collecte : cache sous QMutex, et le modèle (unique_ptr) est détruit avant le
  fournisseur (ordre des membres de `FileTree`).
- **Style Qt** : Fusion (fixé dans `main`), qui suit la palette du thème (tous les thèmes,
  clairs compris depuis l'étape 19 : Solarized Light ou Gruvbox Light teintent la fenêtre).
  Enveloppé par `AppStyle` (QProxyStyle) : Fusion prend la croix
  des onglets dans le thème d'icônes du bureau (rouge vif sous Xubuntu) ; `AppStyle` la
  dessine en couleur du texte, estompée, avec un fond léger au survol, et la cache sur les
  onglets d'arrière-plan que la souris ne survole pas.
- **Panneaux flottants** (étape 23) : `MainWindow::paintEvent` peint `RoundedPanel::backdrop()`
  (fond de fenêtre du thème, assombri) derrière les panneaux. Coins : quatre petits widgets de
  la couleur du fond posés sur chaque panneau. QScintilla peint des rectangles pleins et
  `setMask` n'est pas lissé ; pas d'effet graphique (QGraphicsEffect), qui redessinerait tout
  hors écran. Barres de défilement : couleur `Base` de la vue, d'où la palette posée par
  `Theme::applyToEditor`. `FileTree` dessine sa sélection (pleine largeur), dans un panneau qui
  porte les marges : QTreeView remet à zéro ses propres `viewportMargins`.
- **Menu ☰** : un seul `QMenu` (`MainWindow::mainMenu`), deux `MenuButton` dont un seul visible.
  Alt pressé puis relâché seul l'ouvre (filtre sur l'application) ; un raccourci avec alt annule
  dès `ShortcutOverride`, car Qt n'envoie alors pas de `KeyPress`. Les raccourcis ne dépendent
  pas du menu : les actions sont posées sur la fenêtre. Place du bouton à gauche des onglets :
  `AppStyle::setTabInset` (un `cornerWidget` disparaît avec le dernier onglet).
- **Accent** : `Theme::accent()` = bleu ANSI du thème (mauve pour Dracula), dans
  `QPalette::Accent` ; d'où Qt 6.6 au minimum (Debian 13 : 6.8).
- **Enregistrement** : QSaveFile (écriture atomique) ; il change l'inode, donc FileWatcher
  doit réarmer le chemin et ignorer l'événement causé par notre propre écriture.
- **Surveillance** (`FileWatcher`) : pas de comparaison de date (grain d'une seconde sur
  certains systèmes, et une écriture identique ne doit rien déclencher) mais une empreinte
  SHA-1 du contenu connu, refaite après chaque chargement / enregistrement : nos propres
  écritures retombent sur la référence et sont ignorées, sans drapeau « j'écris ». Le dossier
  parent est surveillé aussi (compteur par dossier) : QFileSystemWatcher perd un fichier
  remplacé par renommage (QSaveFile, vim, git) ; chaque événement réarme le chemin s'il
  existe, et la recréation d'un fichier supprimé est vue. Événements regroupés 100 ms (une
  suppression puis recréation rapide ne donne qu'une vérification). QFileSystemWatcher créé
  au premier fichier surveillé.
- **Rechargement** (`EditorTab::reload`) : `SCI_TARGETWHOLEDOCUMENT` + `SCI_REPLACETARGET`,
  une seule modification annulable (ctrl-z rend la version d'avant, comme Pulsar), puis
  point d'enregistrement ; curseur (ligne, colonne bornées) et première ligne visible gardés.
  Modifié des deux côtés : rien n'est écrasé, le bandeau propose « Recharger » (annulable)
  ou « Garder la mienne ». Si le disque reçoit exactement le texte de l'éditeur, celui-ci
  redevient « non modifié ». Fichier supprimé : l'onglet reste ouvert avec son texte
  (Pulsar le fermerait s'il n'est pas modifié ; ici on préfère ne rien perdre).
- **Recherche** (`TextSearch`) : texte littéral par `SCI_SEARCHINTARGET` ; regex, et littéral
  accentué sans casse (Scintilla ne replie que l'ASCII), par `SearchPattern` (PCRE), ligne par
  ligne. Jamais `SCFIND_CXX11REGEX` : le `std::regex` de Scintilla est récursif, il plantait sur
  une ligne de 12 000 caractères et gelait sur `(a+)+$`. PCRE abandonne une ligne trop coûteuse ;
  la recherche s'arrête après 20 abandons. Remplacement regex à la manière de Pulsar (`$1`, `$&`,
  `$$`, `\n`, `\t`) construit par Inkwell. Occurrences vides : un
  caractère plus loin, pour ne pas boucler. Tout remplacer = une action d'annulation.
- **Barre de recherche** (`FindBar`) : sous les onglets (`MainWindow::m_editorArea`),
  suit l'éditeur courant (`EditorTabs::currentEditorChanged`). Recherche à la frappe depuis
  le début de la sélection ; `setPattern` (ctrl-e, ctrl-f3…) ne déplace rien. Occurrences
  surlignées par l'indicateur `TextSearch::Indicator` (style posé par `Theme`, couleur
  `findMatch`), valeurs alternées pour que deux occurrences collées restent distinctes ;
  au plus 2000 surlignées, 10000 comptées ; recalcul 150 ms après une modification du texte.
  Entrée / maj- / alt- / ctrl-entrée gérées par un filtre sur les champs (touches locales,
  ctrl-entrée reste libre pour l'éditeur). Échap passe par `editor:consolidate-selections`,
  qui ferme la barre avant de réduire les sélections (QLineEdit ne réclame pas échap).
- **Recherche dans les fichiers** : la barre a deux portées. Portée fichier (ctrl-f) :
  `SearchController` ouvre la page dès la saisie d'un remplacement (`FindBar::replacementEdited`)
  et la recalcule à chaque `FindBar::searchChanged` (motif, options, texte, onglet) avec
  `TextSearch` — exactement ce que fera « Tout remplacer » ; au plus 2000 occurrences ; la page
  se ferme avec la barre. Portée dossier (ctrl-shift-f, clic droit dans l'arborescence) :
  entrée lance `FileSearch` (fil de fond, `QThread::create`, résultats renvoyés au fil
  principal par `invokeMethod` en file, numéro de génération pour ignorer une recherche
  remplacée) ; moteur `SearchPattern` (QRegularExpression, `(*ANYCRLF)`, propriétés Unicode),
  le même que dans l'onglet. Fichiers ouverts : texte de l'éditeur (non enregistré
  compris), remplacés dans l'onglet en une annulation ; les autres sur le disque (QSaveFile,
  BOM gardé), après confirmation. Écartés : `FileSearch::ignoredNames` (à réutiliser par
  ProjectIndex), liens vers des dossiers, > 2 Mo, octet nul dans les 8000 premiers, pas UTF-8.
  Au plus 10000 occurrences. Chaque occurrence garde ses groupes : l'aperçu se recalcule sans
  relancer la recherche quand le remplacement change.
- **Page de résultats** : dans un QSplitter à droite des onglets (comme project-find de
  Pulsar, qui ouvre ses résultats dans un panneau à droite) ; elle prend 2/5 de la largeur à
  son apparition. Lignes dessinées par `SearchResultDelegate` (rôles avant / occurrence /
  après), raccourcies autour de l'occurrence (40 caractères avant, 160 après). Le remplacement
  n'est **pas** stocké dans les éléments : le délégué le demande à la vue au dessin
  (`setReplacementProvider`), donc une frappe ne redessine que les lignes visibles. Pas de
  colonne `ResizeToContents` ni de hauteurs variables (`setUniformRowHeights(true)`) : chaque
  `setData` y remesurait toutes les lignes (gel d'une minute par frappe à 10000 lignes).
- **Tout remplacer (dossier)** : la liste affichée doit correspondre à la barre (dossier,
  motif, options) et la recherche être finie ; sinon la recherche est relancée et le
  remplacement suit (`m_replaceAfterSearch`). Le bouton de la page agit selon ce qu'elle
  montre (`Mode`), celui de la barre selon sa portée. Jamais d'échec silencieux : chaque
  cas laisse un message (barre et barre d'état).
- **Score flou** (`FuzzyMatcher`) : algorithme de fzy (programmation dynamique en O(motif ×
  texte), matrices D « lettre placée ici » / M « meilleur jusqu'ici », remontée pour les
  positions) ; bonus « / » 0,9, « _ - espace » 0,8, majuscule après minuscule 0,7, « . » 0,6,
  consécutif 1, pénalité 0,005 à 0,01 par caractère sauté. Casse et accents repliés
  (décomposition canonique : « é » → « e »). Mode chemin : score du nom seul + 1 s'il contient
  tout le motif. Une vérification de sous-suite écarte d'abord les non-candidats ; positions
  calculées seulement pour les 100 lignes gardées (`std::partial_sort`). Égalité : texte le
  plus court, puis ordre d'origine.
- **Popup floue** : widget enfant de la fenêtre (pas une fenêtre `Qt::Popup`) : marche en
  xrdp / hors écran et dans les tests. Le champ garde le focus (liste `NoFocus`) ; échap,
  flèches, pages et entrée sont réclamés en `ShortcutOverride` par un filtre sur le champ,
  sinon échap partirait à `editor:consolidate-selections`. `QApplication::focusChanged` ferme
  la popup quand le focus sort. Le focus revient au widget d'avant (l'éditeur) **avant** de
  lancer la commande choisie. Une seule popup à la fois (`MainWindow` ferme l'autre).
- **ctrl-p** : motif vide = onglets récents (le précédent en tête, le courant à la fin, comme
  Pulsar) puis l'index ; doublons écartés en comparant les chemins relatifs à la racine
  canonique (aucun accès disque par fichier). « nom:42 » : le motif est « nom », la ligne
  est posée après ouverture (bornée à la dernière). Au plus 100 000 fichiers indexés.
- **Validation** : `scripts/valider.sh` écrit `tests/local.valide` (date + empreinte sha256 des
  sources). L'empreinte ne dépend pas du commit : commiter n'invalide pas la validation.
  Il commence par `scripts/regles.sh`, les règles de `CLAUDE.md` qu'un grep sait vérifier
  (`Q_SIGNALS`/`Q_SLOTS`/`Q_EMIT`, toute source de `src/` déclarée dans `inkwell_core`).
- **Présentation** : `scripts/presentation.py` assemble `docs/presentation.html` à partir de
  `docs/presentation/` (modèle et captures), de `docs/CONFIG.md` (commandes) et de `ThemeCatalog`.
  Il s'arrête si une commande du code manque dans CONFIG. Lancé par `/release`.
  La page a une bande par appli, à la couleur de son thème (`BANDS`). `.cut` montre un détail d'une capture de
  1800 px (`--x --y --w --h`) : à revoir si la scène bouge.
- **Captures** : `scripts/captures.sh` lance `ik_captures` (`tests/captures`, hors de ctest) sur un projet et un
  cahier de démonstration, dans un faux dossier personnel (`bwrap`, sans réseau). `Scene` met la fenêtre dans l'état
  à montrer, `PaletteReducer` allège l'image. Deux prises du même écran sont identiques (mémoire masquée, dates
  passées, curseur fixe) : une image réécrite est un écran qui a changé.
- **Mesures** : `scripts/mesurer.sh` (démarrage = médiane de 10 `--quit-after-start` avec
  5 fichiers ; RSS et PSS lues dans `/proc` après 3 s). L'objectif < 50 Mo se lit en PSS :
  la RSS compte en entier Qt et GTK (chargé d'office par Qt 6.8 sous Xfce via le thème de
  plateforme `gtk3`, même avec `QT_QPA_PLATFORMTHEME=generic`).
- **Barre d'état** : à gauche le chemin (widget normal : la barre le cache pendant un message
  temporaire ; jamais masqué à la main, sinon Qt ne le remontre plus), à droite des éléments
  permanents dans l'ordre curseur, fins de ligne, encodage, langage, branche, mémoire.
  Colonne en caractères (`SCI_COUNTCHARACTERS`), sélection « (lignes, caractères) » ou
  « (n sélections) ».
- **Aperçu Markdown** : `loadResource` ne renvoie jamais un résultat vide, sinon Qt ouvre lui-même
  le chemin de l'image (un tube nommé bloquerait l'éditeur) : image refusée = cadre vide. Seuls
  http, https et mailto partent vers le bureau, après un clic. Tests : `tst_markdownview`.
  Les retouches de style se font dans un seul `beginEditBlock` : faites une par une, Qt laisse des
  paragraphes sans mise en page (hauteur nulle, invisibles). Fonds et filets sont dessinés sous le
  texte (`paintEvent`), pas portés par les formats.
- **Encodage** : UTF-8 seulement. Le BOM est retiré du texte de l'éditeur (positions et
  `text()` cohérents) et remis à l'enregistrement ; un fichier invalide est décodé avec
  remplacement (U+FFFD) et signalé (« UTF-8 ⚠ »). `EditorTab` refuse alors d'écraser ce
  fichier (`wouldLoseBytes`) : ses octets d'origine seraient perdus. Une copie en UTF-8 sous un
  autre nom reste possible.
- **Fins de ligne** : conversion `convertEols` en une action annulable ; après ctrl-z le mode
  des nouvelles lignes reste le dernier choisi.
- **Git** : `git` en ligne de commande (pas de libgit2 : aucune dépendance). `rev-parse
  --show-toplevel --absolute-git-dir` une fois, puis `--no-optional-locks status
  --porcelain=v2 --branch --ignored=matching -z` (sans verrou : rien n'est écrit dans
  `.git`, donc pas de boucle avec la surveillance de `.git`, `HEAD` et `index`). Une commande à la fois, relances
  regroupées sur 300 ms. Lancé seulement à l'ouverture d'un dossier, après l'affichage.
- **Sécurité face à un dossier piégé** : un dossier ouvert (archive, copie) peut venir de
  n'importe qui. Règles :
  - toute commande git est lancée par `GitCommand` (garde-fous de `GitSafety`) :
    `-c core.fsmonitor=false` (commande lancée par `status`), `-c core.hooksPath=/dev/null`
    (hooks, dont `post-checkout` au `switch`), `-c submodule.recurse=false`, et pour chaque
    filtre de portée `local` ou `worktree` (`git config -z --show-scope --get-regexp
    ^filter\.`, processus lancé juste avant, sans bloquer, et relu à chaque commande : une
    inclusion peut pointer vers un fichier suivi qu'un `switch` change) `clean`, `smudge`, `process` vides et
    `required=false`, passés par `GIT_CONFIG_COUNT` / `GIT_CONFIG_KEY_n` /
    `GIT_CONFIG_VALUE_n` (un nom de filtre peut contenir « = », que `-c` couperait). Les
    filtres de l'utilisateur (git-lfs dans `~/.gitconfig`) restent actifs. Même traitement
    pour les programmes de signature du dépôt (`gpg.program`, `gpg.ssh.defaultKeyCommand`…,
    lancés par un commit signé) et ses hooks déclarés en config (`hook.<nom>`). Un nom de
    filtre vide compte ; un nom qui n'est pas de l'UTF-8 ne peut pas être neutralisé, et git
    n'est alors pas lancé (pas plus que si la config ne se lit pas) ;
  - git n'a pas de réseau (`GIT_NO_LAZY_FETCH=1`, `GIT_ALLOW_PROTOCOL=none`) : pour un objet
    manquant d'un clone partiel, il lancerait le programme nommé par le dépôt
    (`remote.<nom>.uploadpack`). Une future commande `fetch` ou `push` devra en tenir compte ;
  - cahier reçu d'ailleurs : refusé si `.inkwell` contient autre chose que des fichiers et des
    dossiers (lien, tube nommé) ; une copie de secours d'un fichier hors du cahier est rendue
    sans titre (`BackupStore`, `onlyIn`), sinon l'enregistrement automatique l'écrirait dehors ;
  - `show` / `diff` : `--no-ext-diff --no-textconv --submodule=short` (avec
    `diff.submodule=diff`, git se relance dans le sous-module, avec le `diff.external` de
    celui-ci) ; nom de branche ou commit précédé de
    `--end-of-options` ;
  - sous-modules : git n'y entre jamais (leur config, donc leurs filtres, n'est pas
    neutralisée) : `status` et `diff` en `--ignore-submodules=dirty` (un sous-module
    modifié sans nouveau commit n'apparaît pas), `switch -q` (sinon il relance `status`
    dedans pour lister les modifications, même avec `ignore` dans `.gitmodules`) ;
  - indexer passe par `update-index` (chemins exacts), commiter coupe les hooks (donc aussi
    pre-commit, même voulu), le ménage automatique et le résumé des sous-modules ;
  - linters : programme du PATH (ou `~/.local/bin`), jamais du projet ; texte sur l'entrée
    standard ; `shellcheck --norc` (un `.shellcheckrc` lui ferait lire d'autres fichiers) ;
    ruff garde la configuration du projet (elle n'exécute rien) ; mémoire, calcul et durée
    bornés (`extend = "/dev/zero"`) ;
  - recherche dans les fichiers : un lien vers un fichier hors du projet n'est pas parcouru,
    un lien interne est listé (ouverture rapide) mais sauté par la recherche, et
    « Remplacer » n'écrit jamais à travers un lien (la cible interne est traitée pour
    elle-même) ;
  - un éditeur n'ouvre qu'un fichier ordinaire de 128 Mo au plus (ni tube, ni
    périphérique comme `/dev/zero`) ;
  - infobulle montrant du texte du projet : `ToolTip::plain`.
  Tests : `tst_gitsafety` et `tst_gitchanges::depotPiege` (dépôt piégé, témoins), `tst_notebook` (`etatPiege`,
  `etatAvecTube`, `secoursHorsDuCahier`), `tst_textsearch::ligneGeanteEtRegexCouteuse`, `tst_lint`, `tst_filesearch::liensSymboliques`,
  `tst_editortab::fichierSpecialRefuse`, `tst_tooltip`. Skill `/audit-securite` pour
  rejouer l'audit.
- **Ne rien perdre** : `BackupStore` écrit les textes modifiés 2 s après la frappe (16 Mo au
  plus) dans un dossier par fenêtre, tenu par un `QLockFile` ; un dossier sans verrou vivant
  est celui d'une fenêtre morte, proposé au lancement suivant par un bandeau. Restaurer rouvre
  le texte sans toucher au fichier (fichier changé depuis : bandeau de conflit habituel).
  Copies en 600, effacées dès l'enregistrement ou la fermeture normale. La session n'est
  suivie que pour un lancement sans fichier : `ik fichier` ne remplace pas celle du projet.
  Avec `--quit-after-start`, ni session ni récupération.
- **Encodage** : UTF-8 d'abord ; sinon Latin-1 ou Windows-1252, dont chaque octet a un
  caractère (rien n'est perdu) ; octet nul ou sans caractère : binaire, jamais réécrit.
- **Marge des changements** : comparaison du texte de l'éditeur avec l'index
  (`cat-file blob :0:chemin`, objet brut), relu quand la date ou la taille de l'index change.
  Au-delà de 1000 différences, un seul bloc.
- **État Git pendant le travail d'un agent** : relu au plus toutes les 3 s tant que le terminal
  intégré ou un agent affiche quelque chose, et quand un fichier ouvert change sur le disque.
- **Changer de branche** : `BranchSelector` (créé au premier clic sur la branche) lit les
  branches à chaque ouverture, puis lance `git switch` ; il ne touche pas à
  `GitRepository`, qui voit le nouveau `HEAD` par sa surveillance (relance en plus à la fin).
  Les fichiers changés sur le disque passent par `FileSyncController`, comme pour un
  `git switch` fait dans le terminal. Les erreurs de git (modifications locales qui seraient
  écrasées, nom refusé) sont montrées telles quelles, réduites à leur première ligne.
- **Statut Git dans l'arbre** : `GitStatusProxy` ne lance aucune commande, il relit
  `GitRepository::status()` à chaque `changed`. Chemins absolus précalculés : fichiers et
  dossiers nommés, dossiers parents (couleur la plus forte : conflit > modifié > nouveau ;
  « ignoré » ne remonte pas), et dossiers non suivis / ignorés (`dir/`) qui colorent tout
  leur contenu. `--ignored=matching` ne donne que `build/`, pas son contenu. Seules les
  lignes déjà chargées (rowCount ne lit rien sur le disque) dont la couleur change reçoivent
  `dataChanged`. Projet ouvert par un lien : la racine du dépôt est retrouvée en retirant
  du chemin de l'arbre la même fin que dans le chemin réel.
- **Graphe Git** : page créée au premier `git:graph` (ctrl-shift-g), dans le séparateur des
  éditeurs comme les résultats de recherche ; une seule page de droite visible à la fois.
  `git log` lu à l'ouverture, puis sur `GitRepository::changed` tant que la page est visible ;
  modèle remplacé seulement si l'historique a changé (la sélection suit son commit).
  Voies : algorithme classique, voies fixes réutilisées une fois libérées (pas de
  compactage : une voie ne se décale jamais) ; sujets alignés sur le graphe le plus large
  jusqu'à 12 voies. Références en nom complet (`--decorate=full`) pour distinguer branches
  locales, distantes et étiquettes.
- **Modifications dans le graphe** : page coupée en deux (QSplitter vertical). La ligne
  courante (clic, flèches ; regroupé sur 80 ms) lance `GitShow`, qui abandonne la lecture
  précédente. Une fusion est montrée par rapport à son premier parent
  (`--diff-merges=first-parent`). La ligne « Modifications en cours » est un faux commit
  (oid vide, parent = HEAD) mis en tête du modèle : le placement des voies la relie à HEAD
  sans code de plus. Elle est présente si `GitRepository::status()` a un fichier non ignoré
  (`MainWindow::updateWorkingChanges`, sur `changed`). Si elle est choisie, son diff est relu
  à chaque changement. Le texte n'est remplacé que s'il a changé (la position reste).
  Rien n'est lu tant qu'aucune ligne n'est choisie.

- **IA (compatible OpenAI)** : un seul `AiClient`, tenu par `MainWindow`, partagé par
  `AiCommenter`, `AiReviewer` (créés au premier usage) et `AiIndicator` ; chaque commande
  ne traite que la réponse de sa propre requête, les commandes IA sont grisées tant que le
  client est occupé. Rien n'est envoyé
  sans action de l'utilisateur (pas de test au démarrage). Menu du clic droit :
  `EditorTab::contextMenu` = seulement les actions posées par
  `EditorTabs::setContextActions` (commandes du registre) ; le menu de QScintilla (couper,
  copier…) n'est pas montré, ces actions passent par le clavier. La plage envoyée est retenue en
  positions Scintilla avec son texte : à la réponse, si ce texte a changé, rien n'est
  touché. Le code renvoyé reprend les fins de ligne du document et le retour à la ligne
  final de la sélection ; un bloc ``` éventuel est retiré.
- **IA dans le cahier** : le cahier reste sans IA (étape 34), sauf `notebook:ai-rewrite` (étape 43), qui
  partage le même `AiClient` et la section `ai`. `NotebookSpace::rewriteWithAi` crée au premier usage
  `AiNoteWriter` et `AiProposalView` (page du `m_editorSplitter`, l'aperçu caché le temps de la validation ;
  `showMarkdown` ne le rouvre pas tant qu'elle est là). Changer d'onglet refuse la proposition, échap pendant
  l'attente annule la requête (`AiClient::cancel`). Rien n'est remplacé sans accord : la réponse passe
  `AiNoteWriter::check` (en-tête, liens, tags, adresses, cases, longueur), puis la page ; accepter remplace
  par `EditorTab::restoreText` (lignes communes laissées en place, une seule annulation). La commande est
  grisée pendant la requête et tant que la page est ouverte (`rewritingChanged` → `updateCommandStates`).
  `notebook:ai-draft` (étape 44) passe par le même chemin (`rewriteWithAi(…, draft)`, `AiNoteWriter::Mode::Draft`) ;
  seul change le choix du modèle : `type:`, sinon `NoteTemplates::forFolder` du dossier de la note, et sans modèle
  rien n'est envoyé. Les deux commandes sont grisées ensemble.

## Langues
- Le code reste en français : chaque texte montré passe par `tr()`. Les autres langues sont `translations/ik_*.ts`, compilées dans
  le programme (`:/i18n`) par `lrelease` ; sans lui, `cmake` prévient et Inkwell est en français seulement.
- `scripts/traductions.sh` met les fichiers à jour ; `tst_language` échoue s'il manque une traduction ou un paramètre.
- Ajouter une langue : `scripts/traductions.sh <code>`, sa ligne dans `IK_TRANSLATIONS` (`CMakeLists.txt`), dans
  `Language.cpp`, `presentation.py` (`LOCALES`) et, pour ses mots du cahier, dans `NotebookNames`.
- `NotebookNames` : noms et mots-clés du cahier dans toutes les langues. Ce qui existe est reconnu, la langue ne sert qu'à créer.
- Langue changée pendant l'exécution : au prochain lancement. Retraduire les fenêtres ouvertes coûterait un `changeEvent`
  dans chaque classe pour un geste rare.
- Page de présentation : un seul modèle, en français, traduit phrase par phrase par `docs/presentation/<langue>/textes.json`.
  `presentation.py --verifier` (dans `ctest`) refuse une phrase sans traduction. Seule la page française est dans le dépôt ;
  les autres sont assemblées par `pages.yml`. Captures : `scripts/captures.sh --langue <code>`.
- En français seulement : le reste de `docs/`, les commentaires, le nom des thèmes.

## Dépôt et publication
- Dépôt : `git@github.com:notpeje/inkwell.git` (SSH), branche `main`. Public depuis le 2026-12-24.
- Identité des commits fixée dans la config git **locale** du dépôt :
  `notpeje <3115145+notpeje@users.noreply.github.com>` (adresse masquée de GitHub).
- Site : <https://notpeje.github.io/inkwell/> (GitHub Pages). `.github/workflows/pages.yml` y met seulement
  la page de présentation, une par langue, et son image d'aperçu, quand elles changent sur `main` ; le reste de `docs/` n'y est pas.
- Failles : signalement privé sur GitHub (`SECURITY.md`). `main` protégée contre le push forcé et la suppression.
- Règles, puisque tout l'historique est public :
  - aucun secret, jeton, mot de passe, adresse e-mail ou chemin personnel dans les fichiers
    suivis, les messages de commit, les tests ou la documentation ;
  - exemples de chemins génériques dans les tests (`/home/u/…`) ;
  - fichiers locaux hors du dépôt : `build/`, `.claude/settings.local.json` et autres
    réglages personnels (`.gitignore`) ; `tests/local.valide` ne contient qu'une date et
    une empreinte ;
  - avant chaque push : recherche dans tout l'historique
    (`git grep … $(git rev-list --all)`) et contrôle des auteurs (`git log --format='%an <%ae>'`).
- Versions : skill `/release` (`.claude/skills/release`) → bump de `VERSION` dans
  `CMakeLists.txt`, section `## vX.Y.Z — date` dans `docs/CHANGELOG.md`, validation, commit,
  tag annoté `vX.Y.Z` poussé sur `origin`. Le push du tag lance
  `.github/workflows/release.yml` (conteneur `debian:trixie`) : garde tag = version CMake,
  compilation, tests hors écran, démarrage à blanc, `cpack` → `inkwell_X.Y.Z_amd64.deb`
  (dépendances par `dpkg-shlibdeps`), Release GitHub avec le `.deb` et la section du CHANGELOG.
  Un tag poussé n'est jamais déplacé : un échec se corrige par une version suivante.
- `.github/workflows/verification.yml` : compilation, tests et démarrage à blanc dans `debian:trixie` à
  chaque push d'une branche qui touche au code. La publication garde ses propres contrôles.
- Validation locale : le hook `Stop` de Claude Code (`.claude/hooks/validation.sh`) compare l'empreinte des
  sources à `tests/local.valide`. L'empreinte trie en `LC_ALL=C` pour être la même sur toute machine.
- Agents de Claude Code (`.claude/agents/`, étape 58), un fichier par rôle, la cible dans la consigne :
  `codeur` (seul à écrire du code et à compiler), `relecteur`, `chasseur` et `auditeur` (lecture seule),
  `traducteur` (une langue, écriture sans Bash). `/methode coder` enchaîne codeur et relecteur, deux
  allers-retours au plus ; `/chasse-bugs`, `/audit-securite` et `/release` en lancent plusieurs en
  parallèle, puis Claude prouve ou vérifie lui-même. Aucun agent ne commite. `scripts/regles.sh` vérifie
  leur en-tête et leurs outils. Un agent ajouté en cours de session n'est pas lançable tout de suite : il
  apparaît un moment plus tard, ou à la session suivante.
- Anticipation de la prochaine Debian : le même tag (ou un lancement à la main) lance aussi
  `.github/workflows/debian-testing.yml` (conteneur `debian:testing`) : compilation avec les
  avertissements de dépréciation de Qt listés dans le résumé, tests, `.deb` construit,
  installé et démarré. Fichier séparé : un échec n'empêche pas la Release. Debian 12 et
  Windows ne sont pas visés (QTermWidget pour Qt 6 absent de l'une, Unix seulement).

## Points d'accroche pour plus tard
- **LSP** (`src/lsp/`) : `LspClient` JSON-RPC sur QProcess (QJsonDocument), un par langage ;
  branché sur un signal `EditorTab::textChangedDebounced` ; diagnostics en indicateurs Scintilla,
  complétion via QsciAbstractAPIs ou liste maison, aller à la définition = commande du registre.
- **Autres actions IA** (`src/ai/`) : corriger, compléter… sur le modèle d'`AiCommenter`
  (remplacement) ou d'`AiReviewer` (page de réponse), même `AiClient`.

## Applis : agents opencode
- Une appli hérite d'`AppSpace` et s'ajoute à la pile `m_spaces`. `activeApp()` est nul dans le code et le cahier,
  `inCode()` vrai dans le code seulement.
- Appli affichée : seules les commandes globales et celles qu'elle accepte (`AppSpace::supports`) restent actives ; ces
  dernières vont à ses propres onglets (`tabs`, `findBar`).
- Pas de pilotage d'opencode : `opencode run` tourne dans un terminal ordinaire, lancé sans shell. Consigne après `--` et
  nom collé à `--agent=` : ni l'un ni l'autre ne peut passer pour une option.
- `--standalone` : sans lui, l'agent travaille dans un serveur partagé qui survit au terminal. Ne pas appeler
  `opencode debug` ni `service`, qui laissent ce serveur derrière eux.
- Arrêt : SIGTERM, puis SIGKILL ; `TerminalPanel` surveille le processus (pidfd), QTermWidget se taisant quand un signal le
  tue. Le même `TerminalPanel` sert au code et aux agents : mêmes réglages, mêmes touches, couleur de l'appli.
- Fichiers non fiables (`.opencode` d'un dépôt cloné) : rien ne part à l'ouverture, règles montrées avant de lancer, noms avec
  caractères de contrôle écartés, lecture et parcours bornés, textes échappés.
- Les règles montrées sont celles du fichier : le résultat final dépend aussi d'`opencode.json`, Inkwell ne le calcule pas.
- Les dossiers vont dans config.json, pas dans l'agent : son fichier reste celui d'opencode. Tests : `tst_agents`.
- Une exécution, deux vues : `AgentHost` tient l'`AgentRuns` de la fenêtre, et le terminal passe d'une `AgentTerminals` à
  l'autre (page du code, appli) quand la vue s'affiche, avec les couleurs de celle-ci. Une vue cachée n'y touche pas. Arrivé
  dans une pile plus étroite, il demande sa largeur (`widthWanted`) : rétréci, il couperait ses lignes.
- `AgentPage` ne lit et ne surveille les fichiers que visible. Avant un lancement, `AgentSpace::prepareRun` enregistre l'agent
  modifié dans l'appli. Un agent en cours qui n'est plus proposé (fichier disparu) reste dans la page et
  dans l'appli, à suivre ou arrêter seulement. Tests : `tst_agentpage`.

## Deux espaces : code et cahier
- `MainWindow` empile deux espaces (`QStackedWidget`) : le sien (code) et `NotebookSpace`. Le code
  n'a pas été découpé : le cahier est un assemblage neuf des mêmes classes, sans rien partager.
- Les commandes passent par `activeTabs()`, `activeFindBar()`, `activeSearch()` ; celles sans objet
  dans le cahier sont grisées (`updateCommandStates`). Toute nouvelle commande doit choisir.
- Les accesseurs publics (`editorTabs()`, `findBar()`…) désignent toujours le mode code.
- Le cahier n'est ouvert que dans une fenêtre (`NotebookClaim`). Toute écriture dans le cahier doit
  passer par la garde (`NotebookSpace::setGuard`) : une fenêtre figée peut l'avoir perdu.
- Un dessin est un `EditorTab` ordinaire dont le texte (JSON) est couvert par une `DrawPage` :
  enregistrement, conflits, copies de secours et session sont ceux des notes. Une commande d'édition
  passe par `DrawPage::runCommand`, sinon elle est sans effet (`textEditor()` nul).
