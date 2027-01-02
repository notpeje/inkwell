# Feuille de route d'Inkwell

Source de vérité de l'avancement, lue par le skill `/methode`.
Format à respecter : un titre `## Étape N — titre` par étape, puis des cases
`- [ ]` / `- [x]`. L'étape en cours est la première qui a une case vide.

## Étape 1 — Squelette
- [x] CMakeLists.txt, cmake/FindQScintilla.cmake, exécutable `ik`
- [x] Ligne de commande : `ik`, `ik <dossier>`, `ik <fichier…>` (CommandLine)
- [x] MainWindow avec séparateur, FileTree (QTreeView + QFileSystemModel), ctrl-\
- [x] Un QsciScintilla basique au centre
- [x] Tests Qt Test + `scripts/valider.sh`
- [x] Documentation : CLAUDE.md, docs/
- [x] Compilation réussie et validation locale verte
- [x] Mod Claude Code `etat-inkwell` (retiré le 2026-12-25)

## Étape 2 — Onglets et fichiers
- [x] EditorTab : un QsciScintilla par fichier, chargement, enregistrement (QSaveFile)
- [x] EditorTabs : ouverture sans doublon, indicateur `●` de modification
- [x] Enregistrer, enregistrer sous, fermer l'onglet (ctrl-w)
- [x] Confirmation avant de fermer un fichier modifié, et à la fermeture de la fenêtre
- [x] Tests EditorTab (chargement, enregistrement, état modifié)

## Étape 3 — Config, thème, lexers
- [x] Config : ~/.config/inkwell/config.json, valeurs par défaut, JSON invalide toléré
- [x] Theme sombre par défaut
- [x] LexerFactory : Python, Java, C/C++, Bash, JSON, YAML, Markdown, SQL, HTML/CSS, TOML/INI
- [x] Numéros de ligne, ligne courante, accolades appariées, pliage, police, tabulations
- [x] Tests Config et LexerFactory
- [x] config.json et snippets.json relus quand ils changent hors d'Inkwell (FileWatcher)

## Étape 4 — Commandes et raccourcis
- [x] CommandRegistry : actions nommées (`core:save`, `editor:delete-line`…)
- [x] KeymapManager : raccourcis par défaut + surcharges `keymap` de la config
- [x] Menus construits depuis le registre
- [x] docs/CONFIG.md : liste des identifiants de commande
- [x] Tests KeymapManager

## Étape 5 — Multi-curseur et opérations de ligne
- [x] ctrl-clic, ctrl-d, ctrl-shift-l, ctrl-alt-haut/bas, ctrl-u, échap
- [x] Saisie sur toutes les sélections, collage multiple
- [x] ctrl-/ commenter, ctrl-shift-k supprimer la ligne, alt-haut/bas déplacer
- [x] Tests MultiCursor et LineOps

## Étape 6 — Rechercher / remplacer
- [x] FindBar (ctrl-f) : suivant/précédent, casse, mot entier, regex
- [x] Remplacer, tout remplacer
- [x] Tests FindBar

## Étape 7 — Recherche dans les fichiers
- [x] SearchPattern : motif (casse, mot entier, regex) et remplacement `$1` sans éditeur
- [x] FileSearch : parcours récursif en tâche de fond (ignore .git, build, node_modules, binaires)
- [x] Page de résultats à droite des éditeurs : par fichier, clic = aller à l'occurrence
- [x] Aperçu des remplacements (ancien barré, nouveau en vert), tout remplacer
- [x] ctrl-f : la page s'ouvre dès la saisie d'un remplacement (fichier courant)
- [x] Clic droit sur un dossier de l'arborescence, ctrl-shift-f : recherche dans le dossier
- [x] Tests SearchPattern, FileSearch, page de résultats

## Étape 8 — Recherche floue et palette
- [x] FuzzyPopup + algorithme de score
- [x] ProjectIndex paresseux (ignore .git, build, node_modules…)
- [x] FileFinder (ctrl-p)
- [x] CommandPalette (ctrl-shift-p)
- [x] Tests du score flou et de ProjectIndex

## Étape 9 — Surveillance des fichiers
- [x] FileWatcher : rechargement si non modifié dans l'éditeur
- [x] Bandeau de conflit si modifié des deux côtés, fichier supprimé
- [x] Ignorer ses propres enregistrements, réarmer après QSaveFile
- [x] Tests FileWatcher

## Étape 10 — Finitions
- [x] README complet (apt, compilation, installation, raccourcis, config)
- [x] Mesure RAM (< 50 Mo avec 5 fichiers) et temps de démarrage
- [x] `cmake --install` vérifié (binaire, .desktop, icône)

## Étape 11 — Choix du langage
- [x] ctrl-shift-l (grammar-selector de Pulsar) : langage forcé sur l'onglet, détection automatique
- [x] Tests du langage forcé et de la popup

## Étape 12 — Snippets et autocomplétion
- [x] Snippet : syntaxe TextMate de Pulsar (champs, défauts imbriqués, miroirs, $0)
- [x] SnippetLibrary : snippets de Pulsar modernisés (JSON par langage) + snippets.json perso
- [x] SnippetSession : préfixe + tab, tab / shift-tab entre les champs, échap, une annulation
- [x] Autocomplete : liste pendant la frappe (snippets, mots des onglets), ctrl-space, alt-shift-s
- [x] Config : autocomplete, autocompleteMinLength ; commande « Mes snippets »
- [x] Tests Snippet, SnippetLibrary, SnippetSession, Autocomplete
- [x] Langage Ansible (YAML reconnu au chemin) et ses snippets

## Étape 13 — Terminal intégré
- [x] QTermWidget (`libqtermwidget-dev`), lien CMake (chemin utf8proc absent écarté)
- [x] TerminalPanel sous les éditeurs, créé au premier ctrl-shift-t (ou ctrl-`, ctrl-²), un seul shell
- [x] Touches : frappes sans ctrl+shift au shell, ctrl-shift-c/v, alt-` éditeur ↔ terminal
- [x] Le shell suit le dossier ouvert (`cd` s'il est à l'invite)
- [x] Config : section `terminal` (shell, police, taille, couleurs selon le thème)
- [x] Tests TerminalPanel et Config

## Étape 14 — Barre d'état
- [x] Chemin du fichier (relatif au projet), position du curseur et sélections
- [x] Fins de ligne LF / CRLF : affichage, conversion annulable (clic, commandes `line-ending-selector:*`)
- [x] Encodage : UTF-8, BOM gardé à l'enregistrement, alerte si UTF-8 invalide
- [x] Langage cliquable (choix du langage, ctrl-shift-l)
- [x] `GitRepository` (`git status --porcelain=v2` via QProcess) et branche ↑↓ dans la barre
- [x] Tests EditorStatus, GitRepository, EditorTab

## Étape 15 — Graphe Git
- [x] `GitLog` : historique via `git log --all --topo-order --decorate=full -z`, lu à la demande
- [x] `GitGraphLayout` : voies, fusions, couleurs par voie
- [x] `GitGraphView` + `GitGraphDelegate` : page à droite des éditeurs, badges des références
- [x] Commande `git:graph` (ctrl-shift-g), une seule page à droite (graphe ou résultats)
- [x] Tests GitLog, GitGraphLayout, GitGraphView

## Étape 16 — Statut Git dans l'arborescence
- [x] `GitStatusProxy` : noms colorés (modifié, nouveau, conflit, ignoré), dossiers parents
- [x] Dossiers non suivis ou ignorés colorés avec leur contenu ; `git status --ignored=matching`
- [x] Projet dans un sous-dossier du dépôt ou ouvert par un lien symbolique
- [x] Couleurs Git dans les thèmes sombre et clair
- [x] Tests GitStatusProxy (codes, vrai dépôt, couleurs dans l'arbre, dataChanged limité)

## Étape 17 — Modifications dans le graphe Git
- [x] `GitShow` : `git show` d'un commit, `git diff HEAD` des modifications en cours, à la demande
- [x] Page du graphe coupée en deux : commits en haut, diff en lecture seule (QsciLexerDiff) en bas
- [x] Ligne « Modifications en cours » en tête du graphe, présente seulement s'il y en a
- [x] Clic ou flèches : diff du commit ; ctrl-c copie le commit
- [x] Tests GitShow, GitGraphView

## Étape 18 — Changer de branche
- [x] `GitBranches` : branches locales et distantes (`git for-each-ref`), `git switch`, `--track`, `-c`
- [x] `BranchSelector` : popup au clic sur la branche de la barre d'état, création d'une branche
- [x] Commande `git:switch-branch`, erreur de git dans la barre d'état
- [x] Tests GitBranches, BranchSelector

## Étape 19 — Thèmes
- [x] `ThemeCatalog` : One Dark, One Light, Dracula, Monokai, Nord, Gruvbox (sombre, clair), Solarized (sombre, clair), Tokyo Night, GitHub Light
- [x] Dracula par défaut ; choix par la clé `theme` de config.json, liste commentée avec un lien d'exemple par thème
- [x] Palette de la fenêtre du thème pour tous les thèmes, clairs compris
- [x] Terminal assorti : schéma `.colorscheme` généré (fond, texte, 16 couleurs ANSI)
- [x] Tests Theme, TerminalColorScheme, Config, TerminalPanel, AppStyle

## Étape 20 — IA (compatible OpenAI)
- [x] Section `ai` de config.json : `url`, `model`, `apiKey` (`AiSettings`) ; modèle vide = désactivée
- [x] `AiClient` (Qt Network) : `/chat/completions`, `/models`, erreurs, délai, sans redirection
- [x] `AiCommenter` : « IA : commenter » au clic droit, syntaxe de commentaire du langage, une action annulable
- [x] Menu du clic droit de l'éditeur : commandes IA seulement (couper, copier… au clavier)
- [x] `AiIndicator` : état de l'IA dans la barre d'état, test de connexion au clic
- [x] `AiReviewer` + `AiResultView` : « IA : expliquer », « IA : vérifier » (bugs et risques), réponse dans une page à droite
- [x] Tests AiClient (faux serveur), AiCommenter, AiReviewer, AiResultView, AiIndicator, Config, EditorTab

## Étape 21 — Mails (essai, abandonné)
- [x] Section `mail` de config.json : `host`, `port`, `user`, `password`, `security` (`MailSettings`) ; serveur vide = désactivés
- [x] `ImapParser`, `ImapClient` (Qt Network) : TLS, LIST, EXAMINE, FETCH par BODY.PEEK, rien de modifié sur le serveur
- [x] `MimeMessage` : en-têtes encodés, multipart, HTML converti en texte, noms des pièces jointes
- [x] `MailView` + `MailListModel` : page à droite (dossier, 100 derniers messages, message choisi)
- [x] Commande `mail:toggle` (ctrl-shift-m), connexion seulement page ouverte
- [x] Tests ImapParser, MimeMessage, ImapClient (faux serveur), MailView, Config
- [x] Abandonné le 2026-12-15 : module retiré (hors du rôle d'un éditeur)

## Étape 22 — Réindenter
- [x] `Reindenter` : calcul des blancs de début de ligne, sans outil externe
- [x] Blocs : C, C++, Java, JavaScript, JSON, CSS, Bash, CMake, HTML, XML
- [x] Python, YAML, Ansible : niveaux régularisés, refus si la structure pouvait changer
- [x] Commande `editor:auto-indent` (ctrl-alt-i) : lignes sélectionnées, sinon tout le fichier
- [x] Tests Reindenter, LineOps

## Étape 23 — Nouveau look : la fenêtre
- [x] Arbre et éditeur en panneaux flottants aux coins arrondis, fond de fenêtre plus sombre, pour les 11 thèmes
- [x] Onglets en pastilles, croix sur l'onglet actif ou au survol
- [x] Arbre aéré : lignes plus hautes, sélection arrondie, icônes au trait grises, noms estompés sauf le fichier courant, état Git en point à droite
- [x] Barres de défilement fines, sans flèches
- [x] Barre d'état en texte simple, fond au survol ; « Prêt » ne s'affiche plus par-dessus le chemin du fichier
- [x] `MailIndicator` : connexion mail dans la barre d'état, comme l'IA (○ non connecté, … connexion, ● connecté, ✕ échec) ; clic : ouvre la page des mails
- [x] Éditeur : interligne, chevrons de pliage, barre horizontale seulement si une ligne dépasse
- [x] Tests AppStyle, FileTree, RoundedPanel, Theme, MailIndicator, EditorStatus

## Étape 24 — Nouveau look : menu et fenêtres de recherche
- [x] Barre de menus remplacée par un bouton ☰ en haut de l'arbre, à gauche des onglets si l'arbre est caché
- [x] Menu au clavier (Alt pressé seul), raccourcis inchangés
- [x] Palette de commandes, recherche de fichiers, choix de la branche et du langage : coins arrondis, champ plus grand, une ligne par élément
- [x] Barre de recherche en panneau flottant ; champs, boutons et menus plats
- [x] Tests du menu ☰ et des raccourcis
- [x] Tests des fenêtres de recherche
- [x] Police du code : JetBrains Mono si elle est installée, même interligne avec toutes les polices (tests CodeFont)

## Étape 25 — Nouveau look : panneaux de droite et terminal
- [x] Résultats de recherche : panneau flottant, compteur par fichier
- [x] Graphe Git : sujet et date courte par ligne ; auteur, commit et date complète au-dessus des modifications
- [x] Mails : deux lignes par message, point de couleur pour les non lus
- [x] Terminal : fond de la couleur de l'arbre, marges, sans ligatures
- [x] Réponse de l'IA dans le même style
- [x] Tests GitGraphView, GitShow, TerminalPanel
- [x] Tests SearchResultsView, MailView, AiResultView

## Étape 26 — Ne rien perdre
- [x] Fichier qui n'est pas en UTF-8 : jamais écrasé, enregistrement refusé avec un message
- [x] Latin-1 (et Windows-1252) : lu et enregistré dans son encodage
- [x] Copies de secours du texte non enregistré, proposées après un plantage ou une session coupée
- [x] Session : onglets et projet rouverts au lancement
- [x] Tests

## Étape 27 — Erreurs soulignées (Python, Bash)
- [x] `shellcheck` et `ruff` en arrière-plan, s'ils sont installés (ouverture, enregistrement, pause de frappe)
- [x] Problèmes soulignés, message au survol, total dans la barre d'état, commande « problème suivant »
- [x] Sécurité : effet d'une configuration de linter venue du projet
- [x] Tests

## Étape 28 — Se déplacer et gérer ses fichiers
- [x] Liste des fonctions et classes du fichier (Python, Bash)
- [x] Aller à la ligne dans le fichier courant, `ik fichier:42`
- [x] Arborescence : créer, renommer, mettre à la corbeille
- [x] Tests

## Étape 29 — Relire les changements (les siens ou ceux d'un agent)
- [x] État Git à jour quand les fichiers changent depuis le terminal intégré
- [x] Lignes ajoutées, modifiées, supprimées dans la marge ; changement suivant / précédent
- [x] Page des fichiers modifiés, nouveaux compris ; clic : ouvre à la bonne ligne
- [x] Annuler un bloc ; indexer et commiter
- [x] Tests

## Étape 30 — État de santé
- [x] `ik --doctor` : outils manquants et commande d'installation, configuration, dossier d'état
- [x] `.deb` : `shellcheck` recommandé, `ruff` suggéré (absent de Debian 13)
- [x] Tests

## Étape 31 — Aperçu Markdown
- [x] Page à droite des éditeurs (ctrl-shift-m), suit l'onglet et la frappe ; changements Git sur alt-shift-g
- [x] Liens : fichiers du projet, titres, adresses web
- [x] Sécurité : pas de HTML ni de réseau, images du projet seulement
- [x] Tests
- [x] Rendu propre d'un vrai support : commentaires HTML, `:::` et `{width=…}` de Pandoc, titres invisibles, images
- [x] Blocs de code colorés comme dans l'éditeur, sessions `>>>` comprises

## Étape 32 — Terminal à droite, exécuter le script
- [x] Terminal à droite des éditeurs, comme les autres pages (une seule visible, le shell continue caché)
- [x] ctrl-shift-r : enregistre puis exécute le script Python ou Bash, dans son dossier, au terminal
- [x] Interpréteur : ligne `#!`, environnement virtuel, sinon `python3` ou `bash`
- [x] Sécurité : caractères de contrôle refusés dans ce qui est tapé au terminal
- [x] Tests

## Étape 33 — Thèmes d'Inkwell et menu des thèmes
- [x] Quatre thèmes maison : Encre, Papier, Braise, Vice
- [x] Nom du thème dans la barre d'état : clic, menu, choix écrit dans config.json (commentaires gardés)
- [x] Tests

## Étape 34 — Mode cahier : deux espaces étanches
- [x] ctrl-shift-n et la commande `notebook:toggle` basculent la fenêtre entre code et cahier ; `ik` s'ouvre toujours en mode code
- [x] Dossier du cahier dans config.json (`notebook.path`), sans lien avec le projet ; vide : choix proposé à la première bascule
- [x] Cahier à part, fait des briques existantes (onglets, arborescence, recherche, ctrl-p, aperçu) ; rien de chargé avant la première bascule
- [x] Commandes dirigées vers l'espace affiché ; terminal, Git, IA et analyse du code absents du cahier
- [x] Enregistrement automatique dans le cahier ; session et copies de secours dans son dossier, jamais dans l'état d'Inkwell
- [x] Dossier du cahier ouvert comme projet (`ik ~/cahier`) : bascule proposée
- [x] Thème propre au cahier (bleu), pour ne pas se tromper de mode
- [x] Tests

## Étape 35 — Le cahier suit l'utilisateur
- [x] Basculer dans une fenêtre y amène le cahier : l'ancienne enregistre, le ferme et repasse en mode code
- [x] Mêmes onglets et mêmes curseurs à l'arrivée ; lancer un nouvel `ik` ne prend pas le cahier
- [x] Fenêtre plantée ou qui ne répond pas : reprise du cahier sans perte ni double ouverture
- [x] Tests

## Étape 36 — Dessins
- [x] Module de dessin du prototype `../ib` repris dans `src/draw`, avec ses tests, sa police et ses licences
- [x] Fichier `.excalidraw` ouvert dans un onglet du cahier, chargé à la demande
- [x] Tests

## Étape 37 — Modèles de notes
- [x] Modèles : notes du dossier `Modèles` du cahier, Contact et Projet fournis une fois
- [x] `ctrl-n` propose un modèle ; titre, date, place du curseur et dossier de rangement remplis
- [x] Tests

## Étape 38 — Notes liées
- [x] `[[note]]` : couleur, complétion, ctrl-clic ; note créée si elle n'existe pas
- [x] Index du cahier (liens, tags, propriétés) construit en tâche de fond, gardé dans le cahier
- [x] Renommer une note met à jour les liens ; rétroliens à la demande
- [x] `![[croquis.excalidraw]]` : insertion d'un nouveau dessin, affichage dans l'aperçu
- [x] Essai sur un faux cahier de plusieurs milliers de notes
- [x] Tests

## Étape 39 — Coffre chiffré
- [x] gocryptfs, au choix à la création du cahier ; clé de secours montrée une fois
- [x] Mot de passe à la première bascule seulement, gardé quand le cahier change de fenêtre
- [x] Verrouillage au clavier et après inactivité (`notebook.lockAfterMinutes`, 15) ; fermeture avec le dernier `ik`
- [x] Coffre resté ouvert après un plantage : détecté et refermé
- [x] Mot de passe dans le trousseau, en option, désactivé par défaut
- [x] Export et import en un seul fichier ; avertit avant d'écraser plus récent
- [x] `ik --doctor` et `.deb` : gocryptfs suggéré
- [x] Tests, puis audit de sécurité

## Étape 40 — Tableaux de fiches
- [x] Notes d'un même `type:` en tableau (contacts…) : propriétés en colonnes, tri, filtre ; sans panneau d'aperçu
- [x] Modifier une case met à jour la note, sans toucher au reste du fichier
- [x] Tests

## Étape 41 — Endurance
- [x] Banc de torture : `scripts/torture.sh`, skill `/torture`
- [x] Lignes géantes : cache de mesures de Scintilla agrandi
- [x] Gros fichiers : complétion sans copie du document, accessibilité en veille sans lecteur d'écran
- [x] Mémoire des onglets fermés rendue au système
- [x] Tests

## Étape 42 — Cahier sous LUKS, export chiffré
- [x] Coffre gocryptfs, trousseau et verrouillage retirés : le disque chiffré (LUKS) protège le cahier
- [x] Anciens réglages `lockAfterMinutes` et `keyring` ignorés sans erreur
- [x] Export et import en un seul fichier `.tar.gpg` (gpg symétrique, AES-256), phrase de passe jamais gardée
- [x] `.deb` et `ik --doctor` : gnupg suggéré, gocryptfs et libsecret-tools retirés
- [x] Tests
- Audit et essai réel : reportés à l'étape 54

## Étape 43 — IA dans le cahier : réécrire la note
- [x] ctrl-alt-r (`notebook:ai-rewrite`) : note entière réécrite par l'IA du code (orthographe, clarté, mise en forme)
- [x] D'après le modèle de la note s'il y en a un (`type:`), sinon librement, dans des règles fixes
- [x] Garde-fou : valeurs de l'en-tête, liens, tags, adresses et cases gardés, note pas résumée
- [x] Proposition à droite, changements surlignés des deux côtés ; ctrl-entrée accepte (une annulation), échap refuse
- [x] Tests

## Étape 44 — IA dans le cahier : rédiger une fiche
- [x] ctrl-alt-d (`notebook:ai-draft`) : texte en vrac collé (mail, signature, notes) rédigé en fiche par l'IA
- [x] Modèle d'après `type:`, sinon d'après le dossier de la note (`dossier:` du modèle) ; en-tête rempli, sections rédigées
- [x] Garde-fou : celui de l'étape 43 sans la règle de longueur ; aucun mail ni téléphone du texte perdu
- [x] Même validation que la réécriture (proposition à droite, ctrl-entrée / échap)
- [x] Tests
- Essai avec le vrai modèle : reporté à l'étape 54

## Étape 45 — Listes de tâches
- [x] Une liste par cahier : `Tâches.todo` à la racine (JSON, champs inconnus gardés), créée si elle manque, montrée comme une page ; texte en mode code
- [x] Ajouter, cocher, modifier, supprimer, réordonner (glisser, ctrl-haut/bas), annuler ; faites repliées en bas
- [x] Page soignée : titre, lignes hautes à rond, date de création ou de fin, crayon et corbeille au survol
- [x] Recherche sur le texte des tâches seulement (ctrl-f), sans casse ni accents
- [x] Petit tag facultatif (6 caractères) saisi devant le texte, montré en pastille de couleur ; modifié avec le texte

## Étape 46 — Filtres de la liste de tâches
- [x] Pastilles des tags présents (et « sans tag ») : un seul tag à la fois
- [x] Période « du … au … » (calendrier, raccourcis) : tâches en cours pendant la période
- [x] Recherche, tag et période cumulés ; « Effacer les filtres »
- [x] Tests
- [x] ctrl-alt-k (`notebook:todo`) ouvre la liste, refaite si elle a été supprimée
- [x] Tests

## Étape 47 — Barre des applis
- [x] `AppBar` à gauche : code, cahier, transferts, mail, une icône dessinée chacun ; pastille ; masquable (`appBar`, `app-bar:toggle`)
- [x] `AppSpace` : base des applis, créées au premier affichage ; commandes de l'éditeur désactivées tant qu'une appli est affichée
- [x] Sections `servers` et `mail` de config.json (mots de passe en clair, fichier en 600), ajoutées à un ancien fichier par `Config::ensureSection`
- [x] Une couleur par appli, comme le cahier : thèmes `transferts` (vert sapin) et `mail` (bordeaux), réglables
- [x] Tests AppBar, Config

## Étape 48 — Transferts de fichiers
- [x] SFTP, FTP et FTPS par `curl` (`CurlCommand`, `RemoteSite`, `RemoteListing`) ; réglages passés par l'entrée standard
- [x] Deux volets et file de transferts, dossiers compris ; renommer, supprimer, créer un dossier
- [x] Fichier distant ouvert dans l'éditeur, renvoyé à chaque enregistrement
- [x] Tests avec un vrai curl et un petit serveur FTP ; essai contre OpenSSH et pyftpdlib
- Essai avec les vrais serveurs : sans objet, retiré à l'étape 51

## Étape 49 — Mail
- [x] `ImapClient`, `ImapParser`, `MimeMessage`, écrits à neuf : TLS vérifié, texte brut, contenu borné
- [x] Dossiers, liste, filtre, lecture, pièces jointes, lu / non lu, corbeille
- [x] Écrire, répondre, répondre à tous, joindre (`MailBuilder`, `MailSender` par curl), copie dans les envoyés
- [x] Tests avec faux serveurs IMAP et SMTP ; essai contre Dovecot (ssl et starttls)
- Essai avec la vraie boîte et audit : sans objet, retiré à l'étape 51

## Étape 50 — Couleur des applis
- [x] Nom de la couleur dans la barre d'état du cahier, des transferts et du mail, menu au clic (ou `app:color`), comme le thème du code : couleurs proposées, couleur libre, origine
- [x] `AppColor` : nuances tirées d'une seule couleur, claire ou sombre, texte toujours lisible ; thèmes de code intacts
- [x] Choix écrit dans config.json (`"#rrggbb"` accepté par `notebook.theme`, `transferTheme`, `mail.theme`)
- [x] Tests

## Étape 51 — Retrait du mail et des transferts
- [x] `src/mail`, `src/transfer`, `src/net` retirés avec leurs réglages, commandes, thèmes et tests (hors du rôle d'un éditeur) ; anciennes sections de config.json ignorées
- [x] Barre de gauche gardée (code, cahier, puis agents) ; couleur du cahier toujours réglable
- [x] Doc, présentation, paquet et `ik --doctor` sans `curl`

## Étape 52 — Agents opencode
- [x] Appli « Agents » dans la barre : fichiers, texte, exécution ; colonne de droite vide hors d'un agent
- [x] Groupes « Partout » (`~/.config/opencode`), « Seulement dans <projet> » (`.opencode`), « Réglages » ; chefs (règle `subagent` autorisée) d'abord, avec leur icône ; `auth.json` jamais lu
- [x] Éditeur ordinaire, sans enregistrement automatique ; nouvel agent (partout ou dans le projet), renommer, supprimer
- [x] Règles écrites dans le fichier montrées avant de lancer : modèle, permissions, agents appelés, accès hors du dossier
- [x] Dossiers de chaque agent global gardés dans config.json (`opencode.folders`) ; agent de projet : son projet seulement ; `~` et `/` refusés
- [x] Lancer, arrêter, tout lancer : `opencode run --agent` dans un terminal par dossier, consigne facultative, fichier enregistré avant ; un agent par dossier, quatre en tout ; sous-agent non lancé seul
- [x] « Ouvrir » : le dossier dans le code, page des changements s'il y en a
- [x] Fermeture de la fenêtre : prévenir si un agent tourne ; aucun agent ne survit à son arrêt
- [x] Tests

## Étape 53 — Plusieurs langues
- [x] `Language` : langue du système ou `"language"`, installée avant la première fenêtre ; dates et dialogues de Qt suivis
- [x] Textes restés en dur rendus traduisibles : config.json commenté, `ik --doctor`, aide de la ligne de commande, snippets, modèles
- [x] Cahier commencé dans une langue, ouvert dans une autre
- [x] Page de présentation, exemples d'agents et captures par langue ; site en ligne dans chacune
- [x] Anglais
- [x] Espagnol
- [x] Allemand
- [x] Italien
- [x] Tests

## Étape 55 — Deux colonnes
Spec : `docs/specs/55-deux-colonnes.md`. Agacement noté à l'usage, passé avant la fin de l'étape 54.
- [x] Deux colonnes d'onglets au plus, colonne active, fermeture de la colonne vide
- [x] Arborescence : « Ouvrir à droite » / « Ouvrir à gauche », déplacement sans perte
- [x] `ctrl-k ctrl-left` / `ctrl-k ctrl-right`
- [x] Recherche, Git, linter, sauvegardes, disque et fichiers renommés : les deux colonnes
- [x] Session : colonnes gardées, ancien format relu
- [x] Tests, `docs/CONFIG.md`, traductions, captures

## Étape 56 — Trois thèmes reposants, par défaut
Spec : `docs/specs/56-trois-themes.md`. Demandée par l'utilisateur, passée avant la fin de l'étape 54.
- [x] Minuit, Chocolat et Sous-bois au catalogue
- [x] Couleurs d'origine : Minuit pour le code, Chocolat pour le cahier, Sous-bois pour les agents
- [x] Tests, `docs/CONFIG.md`, `docs/ARCHITECTURE.md`, README dans les cinq langues
- [x] Présentation et captures dans les cinq langues

## Étape 57 — Lancer un agent depuis le code
Spec : `docs/specs/57-panneau-agent.md`. Agacement noté à l'usage, passé avant la fin de l'étape 54.
- [x] Page « Agent » à droite des éditeurs : choix de l'agent, règles, consigne, lancer, arrêter, terminal
- [x] Agents proposés selon le projet ouvert, dernier lancé présélectionné
- [x] Même exécution dans la page et dans l'appli Agents, sortie conservée ; message à la fin
- [x] `alt-shift-a` pour la page, terminal en `ctrl-shift-t` seul, `alt-shift-c` retiré ; raccourcis des pages utilisables depuis les terminaux
- [x] Tests, `docs/CONFIG.md`, `docs/ARCHITECTURE.md`, traductions

## Étape 58 — Agents pour coder, relire, chercher et traduire
Spec : `docs/specs/58-agents.md`. Outillage seulement (`.claude/`, `scripts/`, `docs/`), pour mener l'étape 54.
- [x] Agents `codeur`, `relecteur`, `chasseur`, `auditeur`, `traducteur`, avec leur modèle et leurs outils
- [x] `/methode coder` enchaîne codeur et relecteur, sans `/clear`
- [x] `/chasse-bugs`, `/audit-securite` et `/release` lancent leurs agents en parallèle
- [x] `scripts/regles.sh` vérifie les agents
- [x] Essai réel d'un chasseur et d'un traducteur, journal

## Étape 54 — Vers la 1.0
Aucune fonction nouvelle tant que cette étape est ouverte : on se sert d'Inkwell, on corrige ce qui gêne.
- [ ] Deux semaines avec Inkwell comme éditeur principal, agacements notés dans `docs/IDEES.md`
- [ ] Agacements notés : corrigés ou écartés
- [ ] Essai réel : sortir le cahier gocryptfs actuel en clair sur le disque LUKS, puis export et import
- [ ] Essai de la rédaction de fiche avec le vrai modèle (mail réel dans une fiche Contact, puis Projet)
- [ ] Essai d'un chef et de ses sous-agents avec opencode et un vrai modèle
- [ ] `/audit-securite` : export et import du cahier, IA, agents opencode
- [ ] `/chasse-bugs` et `/torture complet`

## Plus tard (hors MVP, architecture prévue)
- Dessins : retouches de l'utilisateur après usage, flèches accrochées aux formes (reste de l'étape 36)
- [ ] Client LSP maison (JSON-RPC via QProcess), Python seulement, si l'étape 27 ne suffit pas
- [ ] Autres encodages (UTF-16…) : choix au clic dans la barre d'état
- [ ] Autres actions IA (corriger, compléter…) sur le modèle d'`AiCommenter` ou d'`AiReviewer`
- [ ] Cahier : orthographe seule, proposition modifiable, acceptation changement par changement
