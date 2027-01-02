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

## 2026-12-13 — Étape 3, config, thème, lexers
**Fait**
- `Config` + `EditorSettings` : config.json lu au démarrage, défauts, JSON invalide toléré
  (valeurs en place gardées), clés invalides remplacées par le défaut avec avertissement,
  `ensureFileExists` écrit le fichier par défaut. Section `keymap` lue, pour l'étape 4.
- `Theme` : sombre (par défaut, tons One Dark) et clair (One Light) ; couleurs des lexers par
  rôle déduit de la description des styles ; palette de l'application ; style Qt Fusion.
- `LexerFactory` : 17 langages (les 10 demandés + JavaScript, XML, CMake, Makefile, C/TOML/INI
  séparés pour leurs commentaires), détection par nom, extension, puis `#!` ; syntaxe de
  commentaire de ligne et de bloc par langage (pour ctrl-/ à l'étape 5).
- `EditorTab` : numéros de ligne (largeur selon le nombre de lignes, 3 chiffres minimum),
  ligne courante, accolades appariées, pliage, guides, police, tabulations, retour à la ligne ;
  lexer recalculé au chargement et après « enregistrer sous » ; signal `saved`.
- `MainWindow` : config.json créé au premier lancement, rechargé quand on l'enregistre dans
  Inkwell, erreurs de config dans la barre d'état.
- Tests : `tst_config` (12), `tst_lexerfactory` (classement des styles, langages, shebang),
  7 tests ajoutés à `tst_editortab`. Validation verte. Captures hors écran des deux thèmes
  vérifiées.

**Décisions**
- Pas d'écran ni d'entrée de menu de configuration (demande de l'utilisateur : plus léger).
  Le fichier généré contient toutes les options, chacune commentée avec ses valeurs
  possibles ; d'où des commentaires `//` et `/* */` acceptés dans config.json.
- Commande renommée `iw` → `ik` (`iw` est déjà la commande Linux de configuration Wi-Fi) :
  cible CMake, installation, `.desktop`, `valider.sh`, panneau `etat-inkwell` (`build/ik`),
  documentation. Le dossier du dépôt reste `iw`.

**Problèmes trouvés**
- `setLexer` réinitialise les styles prédéfinis (numéros de ligne, accolades) et `setFolding`
  les couleurs des marqueurs de pliage : le thème de l'éditeur s'applique après les deux.
- `setFoldMarkersColors` n'existe pas dans cette version de QScintilla : marqueurs 25–31
  colorés par `SCI_MARKERSETFORE/BACK`.

**Reste à faire**
- Étape 4 : CommandRegistry, KeymapManager (la section `keymap` est déjà lue), menus.
- Étape 4 : la liste des commandes devra aussi apparaître, commentée, dans la section
  `keymap` du fichier généré.

## 2026-12-13 — Dépôt GitHub
**Fait**
- Dépôt distant créé par l'utilisateur : `git@github.com:notpeje/inkwell.git` (privé pour
  l'instant, public plus tard). `origin` en SSH, `main` poussée et suivie (`origin/main`).
- Audit de tout l'historique avant le premier push : aucun secret, jeton, mot de passe,
  chemin personnel ni fichier local de Claude suivi par git.
- Identité git propre à ce dépôt (`git config` local, le `~/.gitconfig` global inchangé) :
  `notpeje <3115145+notpeje@users.noreply.github.com>`. Les 2 commits, pas encore poussés,
  ont été réécrits avec cette identité : ni nom réel ni adresse personnelle dans l'historique.

**Décisions**
- Le dépôt deviendra public : rien de personnel ni de secret dans les fichiers suivis ni dans
  les métadonnées des commits (voir ARCHITECTURE, « Dépôt et publication »).

**Reste à faire**
- Côté GitHub (utilisateur) : Settings → Emails, « Keep my email addresses private » et
  « Block command line pushes that expose my email ».
- Avant de passer le dépôt en public : refaire l'audit de l'historique (étape 9).
- Étape 4 : commandes et raccourcis.

## 2026-12-13 — Étape 4, commandes et raccourcis
**Fait**
- `CommandRegistry` : commandes nommées (identifiants d'Atom/Pulsar : `core:save`,
  `application:new-file`, `tree-view:toggle`…), une QAction par commande, `run(id)`,
  `fillMenu(menu, ids)`.
- `KeymapManager` : notation Atom (`ctrl-shift-k`, `ctrl--`, `ctrl-k ctrl-u`) → QKeySequence ;
  table des raccourcis par défaut ; surcharges de `keymap` (texte, liste, `""` pour retirer),
  touche surchargée retirée des défauts des autres, avertissements pour commande inconnue,
  touche illisible, conflit entre surcharges.
- `MainWindow` : plus aucun raccourci en dur ; 16 commandes enregistrées, menus Fichier,
  Édition (nouveau : annuler, rétablir, couper, copier, coller, tout sélectionner) et
  Affichage (nouveau : onglet suivant/précédent) construits depuis le registre.
- config.json généré : notation et liste des commandes en commentaires au-dessus de `keymap`.
  `docs/CONFIG.md` : section Raccourcis et tableau des commandes.
- Tests : `tst_commandregistry` (dont une vraie frappe ctrl-… dans l'éditeur, et une
  surcharge appliquée à la frappe), `tst_keymapmanager` (notation, défauts sans conflit,
  surcharges). Validation verte.

**Décisions**
- Identifiants repris d'Atom/Pulsar, pour qui vient de là.
- Surcharge fautive = ignorée entière (la commande garde ses défauts), jamais à moitié.
- Pas de réécriture d'un config.json existant : celui créé avant cette étape n'a pas la liste
  des commandes en commentaire (la supprimer pour la régénérer, ou voir CONFIG.md).

**Reste à faire**
- Étape 5 : multi-curseur et opérations de ligne. Les touches sans ctrl (`escape`,
  `alt-up/down`) sont réclamées par QScintilla : à vérifier, et retirer les raccourcis
  Scintilla en conflit (`SCI_CLEARCMDKEY`, ctrl-d = dupliquer la ligne chez Scintilla).

## 2026-12-13 — Raccourcis alignés sur Pulsar
**Fait**
- Défauts comparés à la keymap Linux de Pulsar : ajout de `ctrl-f4` (fermer l'onglet) et
  `ctrl-k ctrl-b` (arborescence).
- ctrl-tab / ctrl-shift-tab suivent maintenant, comme dans Pulsar, l'ordre d'utilisation des
  onglets (`pane:show-next-recently-used-item`, `pane:show-previous-recently-used-item`) ;
  ctrl-pagedown / ctrl-pageup gardent l'ordre des onglets.
- Tests : ordre d'utilisation et fin du parcours au relâchement de ctrl (`tst_editortabs`),
  vraies frappes ctrl-tab tenu, ctrl-shift-tab et ctrl-f4 (`tst_commandregistry`).

**Reste à faire**
- Raccourcis de Pulsar à ajouter avec leur fonction : alt-1…9 (onglet N), ctrl-shift-t
  (rouvrir l'onglet fermé), et ceux des étapes 5 à 7.

## 2026-12-13 — Étape 5, multi-curseur et opérations de ligne
**Fait**
- `MultiCursor` (un par `EditorTab`, `std::unique_ptr`) : `find-and-replace:select-next`
  (ctrl-d, mot entier quand on part d'un curseur), `select-all` (alt-f3, ctrl-shift-l),
  `select-skip` (ctrl-k ctrl-d), `select-undo` (ctrl-u), `editor:add-selection-above/below`
  (alt-shift-↑/↓ de Pulsar + ctrl-alt-↑/↓), `editor:consolidate-selections` (échap), ctrl-clic.
  Saisie sur toutes les sélections ; copier/couper/coller : une ligne par sélection.
- `LineOps` (toutes les sélections, une annulation) : `editor:toggle-line-comments` (ctrl-/,
  commentaire de ligne du langage, sinon de bloc), `delete-line` (ctrl-shift-k),
  `move-line-up/down` (ctrl-↑/↓ de Pulsar + alt-↑/↓), et en plus, de Pulsar :
  `duplicate-lines` (ctrl-shift-d), `join-lines` (ctrl-j), `select-line` (ctrl-l).
- Raccourcis Linux de Pulsar relevés dans ses keymaps (`linux.cson`, `base.cson`,
  `find-and-replace.cson`). Nouveau menu Sélection ; lignes dans le menu Édition.
- Touches de la keymap retirées des commandes internes de QScintilla (sinon il les garde :
  ctrl-d dupliquait, échap, alt-shift-↑ en rectangle…) : `KeymapManager::shortcutsApplied`
  → `EditorTabs::setReservedKeys` → `EditorTab::setReservedKeys`, réversible.
- Couleurs des curseurs et sélections supplémentaires reprises du thème.
- Tests : `tst_multicursor` (16, dont ctrl-clic à la souris et vraies frappes ctrl-d, ctrl-u,
  ctrl-shift-l, échap, alt-shift-bas dans la fenêtre), `tst_lineops` (16). Validation verte.

**Décisions**
- Raccourcis de Pulsar d'abord ; ceux de la feuille de route (ctrl-shift-l, ctrl-alt-↑/↓,
  alt-↑/↓) en plus, puisqu'ils sont libres dans Inkwell (chez Pulsar, alt-↑/↓ = nœud
  syntaxique, ctrl-shift-l = choix de la grammaire, absents ici).
- ctrl-clic géré par `EditorTab` : le Scintilla de QScintilla 2.14 ne réagit pas à ctrl au
  clic (vérifié avec un QsciScintilla nu).
- Pile de ctrl-u en positions brutes : après une saisie, les anciennes entrées sont
  introuvables et sautées (Pulsar suit les sélections avec des marqueurs ; pas utile ici).

**Reste à faire**
- Essai à la main sous Xfce : ctrl-alt-↑/↓ peut être pris par le gestionnaire de fenêtres
  (changement d'espace de travail) ; alt-shift-↑/↓ reste disponible.
- Raccourcis de Pulsar encore absents : alt-1…9, ctrl-shift-t, ctrl-enter / ctrl-shift-enter,
  ctrl-] / ctrl-[, pliage (ctrl-alt-[…), ctrl-k ctrl-u / ctrl-k ctrl-l (casse).
- Étape 6 : rechercher / remplacer (FindBar). Échap devra fermer la barre avant de réduire
  les sélections.

## 2026-12-13 — Croix de fermeture des onglets plus discrète
**Fait**
- La croix rouge vif (icône « window-close » du thème du bureau, reprise par Fusion) est
  remplacée par une croix fine dessinée par `AppStyle` (nouveau, `src/ui`) : couleur du
  texte estompée, plus pâle sur les onglets d'arrière-plan, fond léger au survol.
- Test `tst_appstyle` : pas de rouge, discrète au repos, plus nette au survol (thèmes sombre
  et clair). Validation verte.

## 2026-12-13 — Empreinte mémoire dans la barre d'état
**Fait**
- `MemoryIndicator` (`src/ui`) : mémoire résidente (`/proc/self/statm`) affichée à droite de
  la barre d'état (« 46 Mo »), texte réduit, couleur à mi-chemin entre texte et fond, recalculée
  quand le thème change. Mesure toutes les 2 s, minuteur arrêté quand la fenêtre est cachée ;
  masqué si la mesure est impossible (hors Linux). Infobulle d'explication.
- Poignée de redimensionnement de la barre d'état retirée (inutile, et plus sobre).
- Test `tst_memoryindicator` : mesure qui suit une allocation, format Mo/Go, couleur estompée,
  présence dans la fenêtre. Validation verte.

**Reste à faire**
- Étape 9 : la mesure « < 50 Mo avec 5 fichiers » pourra s'appuyer sur `residentBytes()`.

## 2026-12-13 — Icônes des types de fichiers dans l'arborescence
**Fait**
- `FileIconProvider` (`src/project`) : icônes dessinées à la volée, sans fichier ni thème du
  bureau. Dossier : silhouette grise ; langage connu : étiquette colorée (`py`, `C`, `JS`,
  `{}`, `$`, `md`, `cm`, `<>`…) ; image : page avec montagne ; autre : page grise.
- `FileTree` : modèle et fournisseur en `unique_ptr`, modèle détruit le premier (son fil de
  collecte appelle le fournisseur).
- Test `tst_fileiconprovider` : clés par type, icônes non vides et de la bonne teinte, cache,
  branchement sur l'arbre. Validation verte.

## 2026-12-13 — Étape 6 : rechercher / remplacer
**Fait**
- `TextSearch` (`src/editor`) : recherche vers l'avant / l'arrière avec reprise, toutes les
  occurrences, remplacer une / tout (une annulation) ; casse, mot entier, regex ECMAScript ;
  remplacement à la Pulsar (`$1`…`$9`, `$&`, `$$`, `\n`, `\t`). Casse des lettres accentuées
  gérée (Scintilla ne la replie que pour l'ASCII) ; recherche arrière des occurrences vides
  (`^`, `$`) émulée.
- `FindBar` (`src/ui`) sous les onglets : champs rechercher / remplacer, options Aa, ‹ab›,
  `.*`, compteur « 3 sur 12 » (« Aucun résultat », « Regex invalide » en couleur d'erreur),
  occurrences surlignées (`Theme::findMatch`), précédent / suivant, tout sélectionner,
  remplacer, tout remplacer. Recherche à la frappe ; messages de reprise et de nombre de
  remplacements dans la barre d'état.
- Commandes `find-and-replace:*` de Pulsar et nouveau menu Rechercher : ctrl-f, ctrl-alt-f
  (+ ctrl-h), f3 / shift-f3, ctrl-f3 / ctrl-shift-f3 (mot sous le curseur), ctrl-e /
  ctrl-shift-e, ctrl-alt-c / w / `/` ; dans les champs entrée, maj-, alt-, ctrl-entrée.
- Échap ferme la barre d'abord, puis réduit les sélections.
- Tests : `tst_textsearch` (9), `tst_findbar` (11, dont vraies frappes dans la fenêtre).
  Validation verte.

**Décisions**
- Champ de remplacement toujours visible, comme le panneau de Pulsar ; ctrl-alt-f / ctrl-h
  y mettent le curseur.
- Recherche à la frappe depuis le début de la sélection (la sélection suit le motif) ;
  Pulsar ne fait que surligner. Plus pratique, et entrée passe à la suivante.
- Options non enregistrées dans config.json (gardées pendant la session).

**Reste à faire**
- Option « dans la sélection » de Pulsar (ctrl-alt-s), historique des motifs (haut/bas).
- Étape 7 : recherche floue (ctrl-p) et palette (ctrl-shift-p).

## 2026-12-13 — Étape 7 : recherche dans les fichiers
Demande : clic droit sur un dossier → recherche récursive ; avec ctrl-f, une page qui montre
les remplacements dès qu'on en saisit un. Nouvelle étape 7 (les suivantes décalées).

**Fait**
- `SearchPattern` (`src/editor`) : motif sur du texte brut (QRegularExpression), mêmes options
  et même remplacement `$1` que `TextSearch` (expansion partagée : `TextSearch::expand`).
- `FileSearch` (`src/project`) : parcours récursif trié, dans un fil de fond, résultats
  fichier par fichier ; ignore .git, build, node_modules…, binaires, > 2 Mo, non UTF-8 ;
  texte des onglets ouverts ; remplacement sur le disque (QSaveFile, BOM gardé).
- `SearchResultsView` + `SearchResultDelegate` (`src/ui`) : page à droite des éditeurs,
  occurrences par fichier, aperçu ancien barré / nouveau en vert, « Tout remplacer », ×.
- `SearchController` (`src/app`) : ctrl-f + saisie d'un remplacement → la page s'ouvre
  et suit le texte ; clic droit dans l'arborescence (« Rechercher dans le dossier… ») et
  ctrl-shift-f → barre en portée dossier (champ dossier, entrée = chercher) ; clic sur
  une occurrence = ouverte et sélectionnée ; tout remplacer (onglets ouverts : annulable).
- Tests : `tst_searchpattern` (5), `tst_filesearch` (6), `tst_searchresults` (4),
  `tst_searchcontroller` (5). Validation verte.

**Décisions**
- Page à droite des éditeurs (comme Pulsar) plutôt qu'en onglet : le code reste visible
  pendant la saisie du remplacement.
- Aperçu du fichier courant calculé par `TextSearch` (Scintilla) : il montre exactement ce
  que fera « Tout remplacer ». Dossiers : `SearchPattern` (pas d'éditeur dans un fil de fond).
- La page d'aperçu se ferme avec la barre ; les résultats d'un dossier restent.

**Reste à faire**
- Essai à la main : gros dossier, clic droit, confirmation du remplacement.
- Filtre de fichiers (`*.cpp`) et option « dans la sélection » de Pulsar.
- Étape 8 : recherche floue (ctrl-p) et palette (ctrl-shift-p).

## 2026-12-13 — Gel de la page de résultats et « Tout remplacer » d'un dossier
Signalé : après une recherche dans un dossier, saisir un remplacement figeait l'éditeur.

**Cause** (mesurée sur les en-têtes de Qt) : chaque frappe dans « Remplacer » réécrivait le
remplacement dans chaque ligne de la page ; la colonne ajustée au contenu remesurait alors
toutes les lignes à chaque écriture : 1 s par frappe à 363 occurrences, ~60 s à 10000.

**Fait**
- Remplacement calculé par le délégué au dessin ; hauteurs uniformes ; plus d'ajustement de
  colonne. Frappe : 60 s → 2 ms (10000 lignes). Aperçu ctrl-f sur 5000 occurrences : < 25 ms.
- « Tout remplacer » d'un dossier sans recherche préalable (entrée) ne faisait rien : la
  recherche est maintenant lancée (ou relancée si motif, options ou dossier ont changé),
  puis le remplacement suit. Aucun cas silencieux (« Rien à remplacer », « Remplacement
  annulé », « Motif vide »…).
- Correction : avec l'aperçu ctrl-f ouvert, « Tout remplacer » en portée dossier remplaçait
  dans le fichier courant. Le bouton de la barre suit sa portée, celui de la page ce qu'elle
  montre ; la commande `find-and-replace:replace-all` aussi.
- `FindBar.h` et `SearchController.h` incluent `qsciscintilla.h` (QPointer exige le type complet).
- Tests : vitesse de l'aperçu sur 10000 lignes, tout remplacer sans recherche préalable,
  après un aperçu. Validation verte.

**Reste à faire**
- Essai à la main sur un gros dossier.

## 2026-12-13 — Étape 8 : recherche floue et palette
**Fait**
- `FuzzyMatcher` (`src/ui`) : score à la fzy (sous-suite, bonus début de mot / CamelCase /
  consécutif, pénalité des trous), casse et accents ignorés (« selection » → « Sélection »),
  mode chemin avec bonus quand tout est dans le nom du fichier ; positions pour le surlignage.
- `ProjectIndex` (`src/project`) : liste des fichiers en fil de fond, rien avant le premier
  ctrl-p, reparcourue à chaque ouverture (ancienne liste affichée en attendant) ; mêmes
  exclusions que FileSearch (`collectFiles` reçoit une limite : 100 000 fichiers).
- `FuzzyPopup` + `FuzzyItemDelegate` (`src/ui`) : champ en haut de la fenêtre, 100 meilleures
  lignes, lettres trouvées en gras, raccourci à droite, détail estompé dessous ; flèches,
  pages, entrée, échap ; fermée quand le focus part, focus rendu à l'éditeur.
- `FileFinder` : ctrl-p / ctrl-t (projet, ou dossier du fichier courant sans projet),
  ctrl-b (onglets ouverts, le précédent en tête), « nom:ligne ».
- `CommandPalette` : ctrl-shift-p, commandes actives triées par titre, recherche dans le
  titre et l'identifiant, raccourcis affichés.
- Commandes `fuzzy-finder:toggle-file-finder`, `fuzzy-finder:toggle-buffer-finder`,
  `command-palette:toggle` (menus Fichier et Affichage, docs/CONFIG.md).
- Tests : `tst_fuzzymatcher` (6), `tst_projectindex` (3), `tst_fuzzyfinder` (6). Validation verte.

**Décisions**
- Popup = widget enfant de la fenêtre plutôt qu'une fenêtre `Qt::Popup` : fiable en xrdp,
  hors écran et en test ; les touches du champ sont réclamées en `ShortcutOverride`.
- Pas de surveillance du disque pour l'index : un parcours en fond à chaque ctrl-p suffit
  (l'étape 9 pourra l'invalider plus finement).

**Reste à faire**
- Essai à la main sur un gros projet (temps d'indexation, frappe dans ctrl-p).
- Étape 9 : surveillance des fichiers.

## 2026-12-13 — Étape 9 : surveillance des fichiers
**Fait**
- `FileWatcher` (`src/project`) : QFileSystemWatcher créé au premier fichier, dossiers parents
  surveillés aussi (réarmement après QSaveFile / renommage, recréation vue) ; référence =
  empreinte SHA-1 du contenu connu ; signaux `fileChanged`, `fileRemoved`, `fileRestored` ;
  événements regroupés (100 ms).
- `EditorTab::reload` (une action annulable, curseur et défilement gardés) et `DiskState`
  (`Synced`, `Changed`, `Removed`) ; onglet marqué « (supprimé) ».
- `FileSyncController` (`src/app`) : suit les onglets (`EditorTabs::editorOpened`, chemin,
  enregistrements, fermeture) ; rechargement automatique d'un fichier non modifié (message
  dans la barre d'état), conflit sinon ; disque identique à l'éditeur → « non modifié ».
- `DiskChangeBar` (`src/ui`) : bandeau orangé au-dessus des éditeurs, pour l'onglet courant :
  « Recharger » / « Garder la mienne », ou « Enregistrer » / « Fermer » si supprimé.
- Tests : `tst_filewatcher` (14 : écriture directe et par renommage, contenu identique,
  suppression / restauration / renommage, rechargement annulable, conflit et boutons du
  bandeau, enregistrements d'Inkwell ignorés, enregistrer sous, onglet fermé). Validation verte.
- Le dossier `build/` venait de l'ancien chemin du dépôt (`iw`) : régénéré.

**Décisions**
- Empreinte du contenu plutôt que dates : nos enregistrements sont ignorés sans drapeau ni
  minuterie, et un fichier touché sans changement ne recharge rien.
- Un seul bandeau (onglet courant) plutôt qu'un par onglet : les onglets restent des
  `EditorTab` directs du QTabWidget.
- Fichier supprimé : l'onglet reste ouvert (Pulsar le fermerait s'il n'est pas modifié).

**Reste à faire**
- Essai à la main : `git checkout` / `git stash` sur des fichiers ouverts, édition dans vim.
- config.json modifié hors d'Inkwell et rechargé dans l'onglet : la config n'est pas relue
  (seul l'enregistrement dans Inkwell la relit).
- Étape 10 : finitions (README, mesures, installation, passage en public).


## 2026-12-13 — Étape 10 : finitions (sauf passage en public)
**Fait**
- README complet : fonctions, paquets, options CMake, installation (`~/.local` ou système,
  `--strip`, désinstallation par `install_manifest.txt`), raccourcis principaux par thème,
  configuration, mesures.
- `scripts/mesurer.sh` : démarrage (médiane de 10 lancements, 5 fichiers) et mémoire (RSS,
  PSS). Relevé sur Xfce / Qt 6.8 : 240 ms ; RSS 76 Mo, PSS 46 Mo. Hors écran : 77 ms ;
  RSS 55 Mo, PSS 41 Mo. Une fenêtre Qt minimale (QPlainTextEdit) fait déjà 64 Mo de RSS
  (PSS 36) : Inkwell ajoute ~8 Mo à vide, ~12 Mo avec 5 fichiers.
- `cmake --install` vérifié : binaire, `.desktop`, icône. `.desktop` complété (types MIME de
  tous les langages reconnus, mots-clés, `StartupWMClass=inkwell` = classe réelle de la
  fenêtre), validé par `desktop-file-validate`.
- Test `tst_install` (6) : installation `--strip` dans un préfixe temporaire, binaire installé
  qui répond à `--version`, `.desktop` cohérent (Exec, icône installée, classe, catégories),
  validation `desktop-file-validate` (sautée s'il manque), SVG bien formé.
- Plus aucune référence à l'ancien nom : `IW_*` → `IK_*` (options CMake, `IK_VERSION`),
  `iw_add_test` → `ik_add_test`. Anciennes entrées `IW_*` retirées du cache de `build/`.
  Validation verte (23 tests).

**Décisions**
- Objectif mémoire lu en PSS : la RSS dépasse 50 Mo avant même la première ligne d'Inkwell.
  Le GTK chargé par Qt (thème `gtk3`) ne peut pas être évité proprement : Qt 6.8 essaie les
  greffons de thème avant « generic », quel que soit `QT_QPA_PLATFORMTHEME`.
- Une seule catégorie principale (Development) dans le `.desktop`, pour ne pas apparaître
  deux fois dans le menu (l'indication « ajouter Utility » de desktop-file-validate est ignorée).

**Reste à faire**
- Passage du dépôt en public (audit de l'historique, adresses masquées) : plus tard, après
  usage réel, à la demande de l'utilisateur.
- Essais à la main de l'étape 9 (`git checkout`/`stash`, vim) et config.json modifié hors
  d'Inkwell non relu.

## 2026-12-13 — Étape 11 : choix du langage (ctrl-shift-l)
**Fait**
- `EditorTab::forceLanguage` / `clearForcedLanguage` / `isLanguageForced`, signal
  `languageChanged` : le langage forcé passe avant le nom, l'extension et la ligne `#!`, et
  reste après rechargement et « enregistrer sous ». Texte brut forcé possible, identifiant
  inconnu ignoré, onglet sans titre accepté. La syntaxe de commentaire suit.
- `LanguageSelector` (`src/ui`, FuzzyPopup) : « Détection automatique » (avec le langage
  qu'elle donne), « Texte brut », puis les langages par nom ; « actuel » à droite.
- Commande `grammar-selector:show` (menu Affichage, palette), ctrl-shift-l par défaut.
  `MainWindow::dismissPopupsExcept` : une seule popup ouverte parmi les trois.
- Test `tst_languageselector` (5) ; `tst_multicursor` passe à alt-f3.

**Décisions**
- ctrl-shift-l quitte « toutes les occurrences » (qui garde alt-f3) pour le choix du langage,
  comme dans Pulsar. Pas de détection par le contenu ni d'affichage du langage dans la barre
  d'état (demandé : juste le raccourci).
- Le choix n'est pas mémorisé d'une session à l'autre (Pulsar non plus, par défaut).

**Reste à faire**
- Passage du dépôt en public (étape 10), à la demande.

## 2026-12-13 — Étape 12 : snippets et autocomplétion
**Fait**
- Snippets de Pulsar : les `.cson` des paquets `language-*` (dans `/opt/Pulsar/resources/app.asar`)
  convertis une fois en JSON, un fichier par langage d'Inkwell (`resources/snippets/`,
  python, bash, c, cpp, java, javascript, html, css, markdown, xml, text), mention MIT dans
  `resources/snippets/LICENSE-pulsar.md`. Sections propres à un contexte écartées (balise
  HTML, classe JS, liste de propriétés CSS).
- Modernisation : Python `env` → python3 (`env3`, `enc`, `as`/`assert_`, `rpdb` retirés),
  `class` sans `(object)` et avec miroir `self.arg = arg` correct, `property` en `@property`,
  `bp` → `breakpoint()` ; C : `#pragma mark` retiré, `sp` en `using … = std::shared_ptr` (C++
  seulement) ; Java : JUnit 5 (`imt`, `t`, `tc`), `serialVersionUID` en `42L`. Noms des
  snippets décodés (échappements CSON).
- `Snippet` (analyse + texte), `SnippetLibrary` (fournis à la demande + `snippets.json`),
  `SnippetSession` (champs, tab / shift-tab, miroirs, fin), `Autocomplete` (liste native de
  Scintilla, snippets puis mots des onglets ouverts, score flou).
- `EditorTab` : tab / shift-tab / échap, complétion après chaque frappe ; `EditorTabs`
  transmet la bibliothèque et la liste des onglets. Commandes `autocomplete-plus:activate`
  (ctrl-space), `snippets:available` (alt-shift-s), `application:open-your-snippets`
  (menu Édition). Options `editor.autocomplete`, `editor.autocompleteMinLength`.
- Tests `tst_snippet` (11), `tst_snippetlibrary` (9), `tst_snippetsession` (12),
  `tst_autocomplete` (14) ; `tst_config` étendu. Validation verte (28 tests).

**Décisions**
- Les deux mécanismes de Pulsar (demandé) : préfixe + tab, et liste pendant la frappe dès
  3 lettres, comme autocomplete-plus. Dans la liste, tab et entrée choisissent (défaut de
  Pulsar) : une liste ouverte dans un champ de snippet prend donc le tab.
- Positions des champs suivies à la main (pas d'indicateur Scintilla, inutilisable pour un
  champ vide) ; parenté des champs gardée pour les défauts imbriqués.
- Pas de transformations regex ni de variables `$TM_*` (absentes des snippets repris).
- Rien en multi-curseur (ni liste, ni déploiement), pour rester simple.

**Ajout : Ansible (même jour, demandé)**
- Pulsar n'a pas de snippets Ansible : 37 snippets écrits pour Inkwell d'après les rôles de
  l'utilisateur (`ansible.builtin.*`, noms de tâches en français, `mode: "0644"`,
  `become: true`), indentation de 2 espaces en clair.
- Langage `ansible` (lexer YAML, icône « A ») reconnu au chemin : rôles, group_vars,
  host_vars, dossiers `ansible/` / `playbooks/`, `playbook*.yml`, `site.yml` ; choix de
  l'utilisateur, pour ne pas proposer ces snippets dans les autres YAML.
- Tests : 12 chemins dans `tst_lexerfactory`, `tacheAnsible` dans `tst_snippetsession`.

**Reste à faire**
- Essai à la main : `env` / `class` en Python, `apt` / `handler` dans un rôle Ansible, tab
  entre les champs, liste de complétion, « Mes snippets ».
- Passage du dépôt en public (étape 10), à la demande.

## 2026-12-13 — Étape 13 : terminal intégré
**Fait**
- `TerminalPanel` (`src/terminal/`) : un QTermWidget sous les éditeurs (QSplitter vertical),
  créé au premier ctrl-`, shell lancé dans le projet (sinon dossier du fichier, sinon `$HOME`).
  `exit` / ctrl-d : panneau caché, terminal jeté, ctrl-` suivant en relance un.
- Commandes `terminal:toggle` (ctrl-shift-t, demandé ; aussi ctrl-`, ctrl-²) : ferme le
  terminal dès qu'il est visible, même si le focus est dans l'éditeur (demandé) et `terminal:focus` (alt-`, alt-²), menu
  Affichage et palette ; `core:copy` / `core:paste` agissent sur le terminal s'il a le focus.
- Le shell suit le dossier ouvert (demandé) : ouvrir un autre dossier lui envoie
  ` cd -- '<dossier>'` s'il est à l'invite ; occupé (vim, commande en cours), rien n'est
  envoyé et la barre d'état le dit.
- Touches : frappes sans ctrl+shift au shell (ctrl-c, ctrl-w, ctrl-p, échap…), ctrl-shift-*
  à Inkwell, ctrl-shift-c / ctrl-shift-v copier / coller.
- Config : section `terminal` (`shell`, `fontFamily`, `fontSize`, `colorScheme`), couleurs
  `DarkPastels` / `BlackOnWhite` selon le thème.
- Test `tst_terminalpanel` (11 : dossier suivi, apostrophes, paresse, raccourcis, shell dans le projet puis exit et
  relance, vraies frappes ctrl-` / alt-` / ctrl-w, règle des touches, réglages, config) ;
  `tst_config` étendu. Validation verte (29 tests).
- Mesure : +0,3 Mo de PSS au démarrage (46,2 contre 45,9), temps inchangé (~240 ms).
- README : options `IK_BUILD_TESTS` / `IK_LTO` (restaient en `IW_`).

**Décisions**
- QTermWidget (paquet `libqtermwidget-dev`) plutôt qu'un émulateur maison : exception
  assumée à la règle des dépendances (demandé), notée dans CLAUDE.md.
- Un seul terminal, en panneau bas (demandé).
- ctrl-² en plus de ctrl-` : clavier AZERTY, où ` est une touche morte (AltGr-7).
- Paquet Debian incomplet (la cible CMake cite `libutf8proc.so` sans tirer `libutf8proc-dev`) :
  chemin absent écarté dans le CMakeLists plutôt qu'un paquet de plus à installer.

**Reste à faire**
- Essai à la main : ctrl-² dans le vrai bureau, `vim`, `htop`, ctrl-c, ctrl-shift-c/v,
  ctrl-shift-p depuis le terminal, `exit`, changement de thème dans config.json.
- Passage du dépôt en public (étape 10), à la demande.

## 2026-12-13 — Arborescence : dossiers au simple clic
**Fait**
- `FileTree` : un simple clic sur un dossier l'ouvre ou le ferme (demandé) ; le double-clic
  ne bascule plus les dossiers (il les aurait rebasculés). Les fichiers s'ouvrent toujours
  au double-clic ou à Entrée.
- Test `tst_filetree` (clic sur le nom : ouvert puis refermé). Validation verte (30 tests).

## 2026-12-13 — Étape 14 : barre d'état
**Fait**
- `EditorStatus` (`src/ui/`) : chemin relatif au projet (`*` si modifié), `ligne:colonne`
  avec la sélection « (lignes, caractères) » ou « (n sélections) », `LF` / `CRLF` (clic : menu
  de conversion), encodage, langage (clic : choix du langage, ctrl-shift-l).
- `StatusItem` : style discret commun (texte réduit, couleur estompée suivant le thème),
  cliquable au besoin ; `MemoryIndicator` en hérite.
- `EditorTab` : `setLineEndings` (une action annulable), signaux `eolModeChanged` et
  `encodingChanged`, `hasInvalidUtf8`, `hasBom`. Commandes
  `line-ending-selector:convert-to-LF` / `-CRLF` (menu Édition, palette).
- Git (demandé, pensé pour la suite) : `GitRepository` (`src/git/`, nouveau domaine) lit
  branche, amont, avance / retard et état de chaque fichier ; `GitBranchIndicator` montre
  « ⎇ main ↑1 ↓2 ». Suivi des changements de `.git` (branche changée dans le terminal),
  relu à l'enregistrement et au retour dans la fenêtre.
- Tests `tst_editorstatus` (9) et `tst_gitrepository` (7, dont un vrai dépôt temporaire) ;
  `tst_editortab` étendu (fins de ligne, UTF-8 invalide, BOM).

**Décisions**
- Encodage en affichage seul (demandé) ; autres encodages notés dans « Plus tard ».
- Git via la commande `git` plutôt que la lecture directe de `.git/HEAD` : une seule commande
  donne aussi l'état des fichiers, réutilisable pour l'arborescence.

**Problèmes**
- Le BOM était perdu à l'enregistrement depuis le début (`QString::fromUtf8` et `text()`
  l'écartent) : il est maintenant hors du texte et remis à l'écriture.
- `QStringDecoder::decode` est paresseux : sans conversion en QString, rien n'est décodé
  (ni erreur détectée).
- Un `hide()` / `show()` explicite du chemin le faisait passer par-dessus les messages
  temporaires : sa visibilité est laissée à QStatusBar.

**Reste à faire**
- Essai à la main : clic LF/CRLF, changement de branche, dossier hors dépôt, thème clair.
- Passage du dépôt en public (étape 10), à la demande.

## 2026-12-13 — Étape 15 : graphe Git
**Fait**
- `GitLog` (`src/git/`) : `git --no-optional-locks log --all --topo-order --decorate=full -z`
  (2000 commits au plus), lu à la demande ; relectures rapprochées fusionnées en une seule fin.
- `GitGraphLayout` : voies (commit, parents, fusions, branches qui se rejoignent), couleur
  par voie ; `GitLogModel` : description, auteur, date, commit court.
- `GitGraphView` + `GitGraphDelegate` (`src/ui/`) : page à droite des éditeurs, voies
  dessinées au QPainter, badges branche / distante / étiquette, pastille creuse pour HEAD ;
  Entrée ou double-clic copie le commit, échap ferme, ⟳ relit.
- Commande `git:graph` (ctrl-shift-g, menu Affichage, palette). Une seule page à droite
  (demandé) : le graphe remplace les résultats de recherche, et inversement. Relu sur
  `GitRepository::changed` tant qu'il est visible ; rien au démarrage.
- Tests `tst_gitlog` (8), `tst_gitgraphlayout` (9, dont la continuité des voies d'une ligne à
  l'autre), `tst_gitgraphview` (7 : badges, modèle, page sur un vrai dépôt, fenêtre).
  Validation verte (35 tests).

**Décisions**
- Page à droite comme la recherche (demandé), plutôt qu'un onglet d'éditeur.
- Voies fixes sans compactage : dessin simple et stable, au prix de quelques voies vides
  sur les historiques très ramifiés.
- `--decorate=full` : seul moyen de distinguer une branche locale `feature/x` d'une
  branche distante `origin/x`.
- Raccourci ctrl-shift-g (demandé, à la place de ctrl-alt-g) : dans la lignée de
  ctrl-shift-p / f / l / t, et laissé à Inkwell même quand le focus est dans le terminal.

**Reste à faire**
- Essai à la main : ctrl-shift-g dans le vrai bureau, thème clair, gros dépôt.
- Détails d'un commit au clic (noté dans « Plus tard »).
- Passage du dépôt en public (étape 10), à la demande.

## 2026-12-13 — Étape 16 : statut Git dans l'arborescence
**Fait**
- Intégration Git discutée : statut dans l'arbre, modifications d'un commit au clic dans le
  graphe, modifications en cours en tête du graphe (étape 17). Pas de marge git-diff ni de
  commit depuis l'éditeur (demandé : rester simple).
- `GitStatusProxy` (`src/project/`, QIdentityProxyModel) entre le QFileSystemModel et
  FileTree : modifié (orange), nouveau ou non suivi (vert), conflit (rouge), ignoré
  (grisé) ; les dossiers prennent la couleur la plus forte de leur contenu.
- `GitRepository` : `--ignored=matching` ajouté à `git status`.
- `Theme` : `gitAdded`, `gitModified`, `gitConflict`, `gitIgnored` (sombre et clair).
- FileTree : `indexOf`, `filePath`, `setGitRepository`, `setTheme` ; les tests passent par
  `indexOf` (index du proxy).
- Tests `tst_gitstatusproxy` (4). Validation verte (36 tests).

**Décisions**
- Aucune commande git de plus : l'état vient de `GitRepository`.
- `dataChanged` seulement pour les lignes déjà chargées dont la couleur change.
- Un fichier ignoré ne colore pas ses dossiers parents (comme Pulsar).

**Reste à faire**
- Étape 17 : modifications dans le graphe.

## 2026-12-13 — Étape 17 : modifications dans le graphe Git
**Fait**
- `GitShow` (`src/git/`) : `git show --stat --patch` d'un commit (une fusion par rapport à
  son premier parent), `git diff HEAD` (`--cached` avant le premier commit), puis les
  fichiers non suivis. Une lecture à la fois, coupée au-delà de 2 Mo.
- `GitGraphView` : page coupée en deux. Le diff de la ligne choisie (clic, flèches) s'affiche
  en bas, en lecture seule, avec QsciLexerDiff aux couleurs du thème.
- `GitLogModel` : ligne « Modifications en cours » en tête (faux commit relié à HEAD), en
  italique. `MainWindow::updateWorkingChanges` la tient à jour sur `GitRepository::changed`.
- ctrl-c copie le commit (avant : Entrée / double-clic). Dans le diff, ctrl-c et ctrl-a
  agissent sur le texte, pas sur l'éditeur.
- Tests `tst_gitshow` (3) ; `tst_gitgraphview` étendu (ligne en cours dans le modèle, diff
  au clic et aux flèches, ctrl-c, fenêtre). Validation verte (37 tests).
- Capture hors écran sur le dépôt ik : arbre coloré, ligne en cours, diff d'un commit.

**Décisions**
- Une ligne en tête du graphe (comme gitk), plutôt qu'une marge git-diff dans l'éditeur
  (demandé).
- Diff dans la page plutôt que dans un onglet : rien d'autre à ouvrir ni à fermer.

**Reste à faire**
- Essai à la main dans le vrai bureau : arbre (thème clair), clic sur les commits, ligne en
  cours qui apparaît et disparaît.
- Avertissement « QProcess: Destroyed while process is still running » à la fermeture,
  quand une commande git tourne encore (déjà là avant ces étapes, sans conséquence).
- Passage du dépôt en public (étape 10), à la demande.

## 2026-12-13 — `ik` sans argument ouvre le répertoire courant
**Fait**
- `parseOpenRequest(args, currentDir)` : sans argument, le répertoire courant devient le
  projet ; `main.cpp` passe `QDir::currentPath()`. README mis à jour.
- Tests `tst_commandline` étendus (répertoire courant, ~ et / ignorés, arguments
  prioritaires). Validation verte (37 tests).

**Décisions**
- Ni le dossier personnel ni la racine : lancé depuis le menu du bureau (`Exec=ik %F`),
  le répertoire courant est ~, et l'ouvrir comme projet indexerait tout le dossier personnel.

## 2026-12-13 — Étape 18 : changer de branche depuis la barre d'état
**Fait**
- `GitBranches` (`src/git/`) : `git for-each-ref` (actuelle, amont ; `origin/HEAD` et
  distantes déjà suivies écartées), `git switch`, `git switch --track` pour une distante,
  `git switch -c` pour une nouvelle branche. Une commande à la fois.
- `BranchSelector` (`src/ui/`, FuzzyPopup) : clic sur « ⎇ main » ; branche actuelle en tête
  marquée « actuelle », amont en détail, distantes ; un nom tapé inconnu propose
  « Créer la branche « nom » » en dernière ligne. Résultat ou erreur de git dans la barre.
- `GitBranchIndicator` cliquable ; commande `git:switch-branch` (menu Affichage, palette).
- Tests `tst_gitbranches` (4) et `tst_branchselector` (2).

**Décisions**
- Pas de raccourci clavier : la palette et le clic suffisent.
- Modifications locales : on laisse `git switch` décider (il les emporte s'il peut, refuse
  sinon) ; pas de remisage automatique.

**Reste à faire**
- Essai à la main dans le vrai bureau.
- Passage du dépôt en public (étape 10), à la demande.

## 2026-12-13 — Snippets courts dans la liste de complétion
**Fait**
- La liste s'ouvre aussi sous `autocompleteMinLength` quand le mot tapé est exactement le
  préfixe d'un snippet du langage : `if` en Python montre `if` et `ifmain` (avant, il
  fallait 3 lettres, et seul Tab marchait). Test `tst_autocomplete::prefixeCourtDeSnippet`.

## 2026-12-13 — Audit de sécurité : dossier ou dépôt piégé
**Fait**
- Skills `/chasse-bugs` et `/audit-securite` (`.claude/skills/`).
- Audit (dossier piégé ouvert dans ik), failles confirmées par des pièges puis corrigées :
  - critique : `core.fsmonitor` d'un `.git/config` exécuté par `git status` dès
    l'ouverture ; haute : filtres `clean` / `smudge` / `process` et `textconv` (graphe),
    hook `post-checkout` (changer de branche) ;
  - haute : « Remplacer » réécrivait un fichier hors du projet à travers un lien
    symbolique (transmissible par un simple `git clone`) ;
  - moyenne : un lien vers `/dev/zero` faisait planter ik (`bad_alloc`), un tube nommé le
    gelait ;
  - basse : nom de branche lu comme une option (`--detach`), infobulles interprétées en HTML.
- `GitSafety` (`src/git/`) pour toutes les commandes git, `ToolTip` (`src/ui/`),
  `EditorTab::MaxFileSize`. Tests `tst_gitsafety` (3), `tst_tooltip` (1),
  `tst_filesearch::liensSymboliques`, `tst_editortab::fichierSpecialRefuse`.

**Décisions**
- Filtres : seuls ceux définis par le dépôt (portées `local`, `worktree`) sont neutralisés,
  pour garder git-lfs de l'utilisateur. Les hooks sont tous coupés (aussi ceux de
  l'utilisateur) : ik ne lance que des commandes de lecture et `switch`.
- Fichier trop gros ou spécial : refusé avec un message, sans demander confirmation.
- Lien symbolique interne au projet : listé par `collectFiles` (ouverture rapide), sauté
  par la recherche, qui trouve sa cible pour elle-même ; « Remplacer » ne passe que par
  la cible.

**Reste à faire**
- Terminal : séquences d'échappement piégées (OSC 52, titre) non testées.
- Trouvé par `/chasse-bugs` sur ces correctifs, pas encore corrigé :
  - ~~filtre dont le nom contient « = »~~, ~~filtres d'un sous-module~~ (corrigés, voir
    l'entrée suivante) ;
  - ~~« Remplacer » avec un lien interne au projet : fausse alerte~~ (corrigé, voir
    l'entrée suivante).

## 2026-12-13 — Correctifs trouvés par `/chasse-bugs` sur l'audit de sécurité

- Correctif : un lien interne au projet comptait en double dans la recherche (confirmation
  « 2 occurrences dans 2 fichiers » pour une seule) et « Tout remplacer » affichait
  « Remplacement incomplet » alors que la cible était remplacée. `FileSearch::run` saute
  les liens. Test `tst_searchcontroller::toutRemplacerAvecUnLien`, et
  `tst_filesearch::liensSymboliques` complété.
- Correctif : l'infobulle d'un onglet (chemin du fichier) était lue comme du HTML ; elle
  passe par `ToolTip::plain`. Test `tst_editortabs::infobulleEnTexteBrut`.
- Correctif : projet ouvert à la racine `/` : tous les liens étaient écartés (préfixe `//`).

- Correctif (sécurité) : un filtre du dépôt nommé avec « = » échappait à la neutralisation
  (`-c filter.x=y.clean=` se lit `filter.x` = `y.clean=`) : réglages passés par
  `GIT_CONFIG_COUNT` / `GIT_CONFIG_KEY_n` / `GIT_CONFIG_VALUE_n`. `GitSafety::start()`
  remplace `options()` (répertoire, environnement, options fixes).
- Correctif (sécurité) : les filtres de la config d'un sous-module s'exécutaient pendant
  `status`, `diff` et `switch` (git relance `status` dans un sous-module modifié) :
  `--ignore-submodules=dirty` pour `status` / `diff`, `switch -q`, `-c submodule.recurse=false`.
  Vérifié aussi avec `submodule.<nom>.ignore=none` dans `.gitmodules`.
  Tests `tst_gitsafety::sousModuleEtNomAvecEgal`, `tst_gitsafety::environnement`.

**Décision** : un sous-module modifié sans nouveau commit n'est plus signalé (arborescence,
graphe) ; un sous-module sur un autre commit l'est toujours.

## 2026-12-13 — Publication : `.deb`, workflow GitHub sur tag, skill `/release`

- `CMakeLists.txt` : `cpack` produit `inkwell_X.Y.Z_amd64.deb` (`/usr/bin/ik`, `.desktop`,
  icône ; `Depends` calculées, `Recommends: qt6-svg-plugins`, dossiers en 755).
- `.github/workflows/release.yml` : sur push d'un tag `v*` (ou à la main avec un tag),
  conteneur `debian:trixie`, vérifie tag = version CMake, compile, teste hors écran,
  construit le `.deb` et crée la Release GitHub (texte = section du tag dans
  `docs/CHANGELOG.md`).
- `docs/CHANGELOG.md` créé (vide de versions), skill `.claude/skills/release`.

**Reste à faire** : première publication (`/release 0.1.0`) pour éprouver le workflow,
non testé localement (ni docker ni `act` sur la machine).

## 2026-12-13 — Publication de la version 0.1.0

- Première version publiée (`/release`) : section `v0.1.0` dans `docs/CHANGELOG.md`, tag
  `v0.1.0`, premier passage du workflow `.github/workflows/release.yml`.

## 2026-12-13 — Santé du code : commandes git sans blocage, factorisations

- `GitCommand` (nouveau, `src/git`) : lance git sans jamais attendre dans le fil de
  l'interface. Avant, `GitSafety::start` lisait la config des filtres de façon synchrone
  (`waitForFinished(2000)`) avant chaque commande : à chaque rafraîchissement du statut,
  l'éditeur pouvait geler sur un disque lent. Désormais `git config … ^filter\.` puis la
  commande s'enchaînent par signaux. La config reste relue à chaque commande (pas de cache :
  une inclusion peut pointer vers un fichier suivi qu'un `switch` modifie).
  `GitSafety::start` disparaît au profit de `GitSafety::configArguments`.
- `GitRepository`, `GitLog`, `GitShow`, `GitBranches` : leurs quatre copies de la gestion
  du QProcess (deux styles différents) remplacées par un membre `GitCommand` ; la coupe de
  sortie de `GitShow` (2 Mo) passe dans `GitCommand` (`maxOutput`), appliquée aussi à la fin.
  Un processus abandonné est détruit une fois mort (plus de « QProcess: Destroyed while
  process is still running », y compris en quittant pendant un `git status` : le
  destructeur tue et attend ses processus). Un dossier vide n'est jamais lancé dans le
  dossier courant.
- `MainWindow` : `registerCommands` découpée par menu (`registerFileCommands`,
  `registerEditCommands`, `registerSelectionCommands`, `registerFindCommands`,
  `registerViewCommands`) avec `addEditorCommand` ; `currentFolder()` remplace trois copies
  du choix « projet, sinon dossier du fichier courant » ; `flash(text, MessageTime)` pour
  les messages de la barre d'état (durées nommées : 3, 5, 10 s ; « Prêt » passe de 2 à 3 s).
- `PaintedItemDelegate` (nouveau, `src/ui`) : fond de ligne par le style, commun à
  `FuzzyItemDelegate`, `SearchResultDelegate` et `GitGraphDelegate`.
- Test `tst_gitcommand` : sans blocage, échec avec message, dossier vide, abandon sans
  signal, sortie coupée, config relue (filtre ajouté entre deux commandes neutralisé ; le
  même piège crée bien son témoin avec un git sans garde-fou).

**Vérifié, rien à faire** : identifiants de commande des menus et des raccourcis déjà
contrôlés par `tst_commandregistry::commandesDeLaFenetre` ; `GitLogModel`,
`FileSyncController` et `DiskChangeBar` déjà testés (`tst_gitgraphview::modele`,
`tst_filewatcher`).

## 2026-12-13 — Étape 19 : thèmes

- `ThemeCatalog` (nouveau, `src/editor`) : 11 thèmes intégrés dans une table (`specs`) —
  One Dark (`dark`) et One Light (`light`) déplacés depuis `Theme`, plus `dracula`, `monokai`,
  `nord`, `gruvbox-dark`, `solarized-dark`, `tokyo-night`, `github-light`, `gruvbox-light`,
  `solarized-light`. Chacun a un nom, un lien d'exemple et 16 couleurs ANSI.
  `Theme::dark()` / `light()` / `byName()` passent par le catalogue (inconnu → thème par défaut).
- Choix de l'utilisateur : pas de popup ni de raccourci (on choisit une fois). Le thème se
  règle par `"theme"` dans config.json ; le fichier généré liste les thèmes en commentaire,
  avec leur lien (`ThemeCatalog::configHelp`). Thème inconnu : avertissement qui le nomme.
- Palette de l'application : celle du thème pour tous (avant : palette standard de Fusion pour
  `light`), pour que Solarized Light et Gruvbox Light teintent aussi la fenêtre. One Light
  vérifié à l'œil, sans changement visible notable.
- Terminal : `TerminalColorScheme` (nouveau, `src/terminal`) écrit
  `~/.cache/inkwell/terminal/<thème>.colorscheme` (format Konsole) à l'ouverture du terminal
  ou au changement de thème, seulement si le contenu change ; `setColorScheme` reçoit le chemin.
  `terminal.colorScheme` reste prioritaire ; repli sur `DarkPastels` / `BlackOnWhite` si le
  cache n'est pas inscriptible. `TerminalPanel::applySettings` prend le `Theme`.
- Tests : `tst_theme` (catalogue, contrastes WCAG, sombre/clair d'après le fond, application à
  tous les lexers, fichier du terminal, liste de config), `tst_config` (tous les ids, inconnu,
  liste dans le fichier par défaut), `tst_terminalpanel` (fond du terminal = fond du thème,
  suit le changement), `tst_appstyle` (croix des onglets sur les 11 thèmes),
  `tst_lexerfactory` (repli d'un nom inconnu sur le thème par défaut).
- Thème par défaut : Dracula (choix de l'utilisateur), `ThemeCatalog::defaultId()` ; il sert
  aussi de repli pour une clé absente ou un nom inconnu, et figure dans le fichier généré.

**Reste à faire** : rien pour l'étape. Les config.json existants n'ont pas la liste des
thèmes (fichier jamais réécrit) : elle est dans `docs/CONFIG.md`.

## 2026-12-13 — Publication de la version 0.1.1

- Version 0.1.1 (`/release`) : thèmes intégrés (étape 19) et commandes git sans blocage ;
  section `v0.1.1` dans `docs/CHANGELOG.md`, tag `v0.1.1`.

## 2026-12-13 — Sécurité côté GitHub : CodeQL et OpenSSF Scorecard

- `.github/workflows/codeql.yml` : analyse CodeQL du C/C++ (requêtes `security-extended`,
  compilation manuelle dans `debian:trixie`), à chaque push/PR sur `main` et chaque lundi.
- `.github/workflows/scorecard.yml` : OpenSSF Scorecard, résultats publiés (badge) et
  envoyés dans l'onglet Security.
- Badges CodeQL et Scorecard en tête du `README.md`. Actions fixées par empreinte de commit.
- Les deux jobs sont sautés tant que le dépôt est privé ; ils s'activeront au passage en public.

**Reste à faire** : au passage en public, activer dans *Settings → Code security* le secret
scanning (avec push protection) et le signalement privé des failles ; ajouter `SECURITY.md`.

## 2026-12-13 — Correctif : config.json modifié hors d'Inkwell

- Bug : changer `"theme"` dans `~/.config/inkwell/config.json` avec un autre éditeur ne
  faisait rien ; seul l'enregistrement dans Inkwell relisait le fichier.
- `MainWindow` suit `config.json` et `snippets.json` avec un `FileWatcher`
  (`m_settingsWatcher`, `onSettingsFileChanged`) : écriture sur place, remplacement par
  renommage et création (snippets) sont vus. Un enregistrement dans Inkwell refait la
  référence du watcher : une seule relecture.
- Tests : `tst_settingsreload` (thème appliqué après écriture et renommage externes,
  enregistrement interne relu une seule fois, snippets.json créé au dehors).
- En-tête du config.json généré (`Config::defaultJson`) : « Enregistrer ce fichier (dans
  Inkwell ou ailleurs) applique les changements aussitôt ». Les fichiers déjà créés gardent
  l'ancienne phrase (jamais réécrits).
- Vérifié à l'écran (capture de `./build/ik`) : Nord appliqué comme défini dans `ThemeCatalog`.
- Poussé sur `main` (commit `aeb0681`), pas encore dans un paquet publié.

**Reste à faire** : sortir le correctif dans une 0.1.2 (`/release patch`). Bug vu pendant la
vérification : dans la barre d'état, le message « Prêt » s'écrit par-dessus le nom du fichier
(EditorStatus, à gauche) au démarrage.

## 2026-12-13 — Publication de la version 0.1.2

- Version 0.1.2 (`/release patch`) : relecture de config.json et snippets.json modifiés hors
  d'Inkwell ; section `v0.1.2` dans `docs/CHANGELOG.md`, tag `v0.1.2`.

## 2026-12-14 — Retrait de CodeQL et d'OpenSSF Scorecard

- `.github/workflows/codeql.yml` et `.github/workflows/scorecard.yml` supprimés, avec leurs
  badges en tête du `README.md` et leur paragraphe dans `docs/ARCHITECTURE.md` : le dépôt est
  privé, les deux jobs étaient toujours sautés. La section `v0.1.2` du CHANGELOG (déjà
  publiée) n'est pas réécrite.
- La sécurité reste couverte en local par le skill `/audit-securite`.

## 2026-12-14 — Étape 20 : IA compatible OpenAI, « IA : commenter »

- Section `ai` de config.json (`url`, `model`, `apiKey`, struct `AiSettings`) ; `model` vide =
  IA désactivée, rien n'est envoyé sans action. Nouvelle dépendance : Qt6::Network.
- `src/ai/AiClient` : `POST {url}/chat/completions` et `GET {url}/models`, asynchrone, une
  requête à la fois, délai 2 min, redirections refusées, message d'erreur du serveur repris
  (`error.message`), clé jamais affichée.
- `src/ai/AiCommenter` : commande `ai:comment-selection` « IA : commenter » (clic droit,
  palette). Envoie la sélection, le langage et la syntaxe de commentaire de ctrl-/
  (`EditorTab::commentSyntax`) ; remplace la sélection en une action annulable. Réponse
  écartée si le code a changé ou si l'onglet est fermé.
- Menu du clic droit de l'éditeur : `EditorTab::contextMenu` (menu de QScintilla + actions
  posées par `EditorTabs::setContextActions`).
- `src/ui/AiIndicator` dans la barre d'état : ○ non configurée, ● prête, … en cours, ✕ erreur
  (infobulle) ; clic = test de connexion (modèle présent dans `/models`).
- Tests : `tst_aiclient` (faux serveur HTTP local `tests/FakeAiServer.h`), `tst_aicommenter`,
  `tst_aiindicator`, `tst_config` (section ai), `tst_editortab` (menu du clic droit).

- `src/ai/AiReviewer` + `src/ui/AiResultView` : « IA : expliquer » (`ai:explain-selection`)
  et « IA : vérifier » (`ai:check-selection`, bugs et risques, pas le style ; lignes envoyées
  numérotées comme dans l'éditeur). Réponse Markdown (HTML brut ignoré, liens non suivis)
  dans une page à droite, à la place des résultats et du graphe ; échap ferme. Code jamais
  modifié. Commandes IA grisées pendant une requête.
- Tests : `tst_aireviewer`, `tst_airesultview`.

**Reste à faire** : essai avec une vraie API (OpenAI, Mistral ou Ollama). Plus tard : autres
actions IA (corriger, compléter…). Un config.json déjà créé n'a pas la section `ai` : la
copier depuis `docs/CONFIG.md`.

## 2026-12-14 — Publication de la version 0.1.3

- Avant publication : le clic droit de l'éditeur ne montre plus que les commandes IA (le
  menu de QScintilla, couper, copier…, est retiré : tout passe par le clavier).
- Version 0.1.3 (`/release`) : IA compatible OpenAI (commenter, expliquer, vérifier,
  indicateur dans la barre d'état) ; section `v0.1.3` dans `docs/CHANGELOG.md`, tag `v0.1.3`.

## 2026-12-15 — Étape 21 : mails en lecture seule (essai, branche `test-mails`)

- Choix de l'utilisateur : lecture seule, une boîte IMAP classique, mot de passe dans
  config.json, page à droite comme le graphe Git.
- Section `mail` de config.json (`MailSettings`). config.json est maintenant créé en 600 ;
  avertissement si un fichier existant avec un mot de passe mail est lisible par d'autres.
- `src/mail` : `ImapParser`, `ImapClient`, `MimeMessage`, `MailListModel` ; `src/ui/MailView`.
  Commande `mail:toggle` (ctrl-shift-m, menu Affichage). Pas de nouvelle dépendance.
- `MainWindow::hideSidePages` remplace le masquage répété des pages de droite.
- Tests : `tst_imapparser`, `tst_mimemessage`, `tst_imapclient` (faux serveur
  `tests/FakeImapServer.h`, certificat autosigné créé par `openssl`), `tst_mailview`,
  `tst_config` (section mail).
- Problème trouvé par les tests : `QStringDecoder` garde en attente une suite UTF-8
  incomplète en fin de texte (dernier « é » Latin-1 perdu) ; décodage sans état (`Stateless`).
- Mesures hors écran (5 fichiers), avant / après : démarrage 93 / 79 ms (bruit de mesure),
  PSS 43,0 / 43,4 Mo. Rien n'est chargé tant que la page n'a pas servi.
- Rendu vérifié en thème Dracula avec le faux serveur. Page gardée sobre : pas de couleurs
  du thème pour les non lus ni les en-têtes (choix de l'utilisateur).
- Validation verte (53 tests). Branche `test-mails` fusionnée dans `main` (commit `1e7c909`),
  poussée, puis supprimée. Pas de version publiée.

**Reste à faire** : essai avec une vraie boîte, puis décider de la suite (marquer lu,
archiver, envoyer… ou abandon). Un config.json déjà créé n'a pas la section `mail` : la copier
depuis `docs/CONFIG.md`.

## 2026-12-15 — Étape 22 : réindenter

- Choix de l'utilisateur : intégré (pas de formateur externe), Python et YAML seulement
  régularisés, sur la sélection ou tout le fichier, à la demande.
- `Reindenter` et ses règles par famille, `LineOps::reindent`, commande `editor:auto-indent`
  (ctrl-alt-i, menu Édition). Au passage, les gabarits `` `…` `` de JavaScript sont colorés
  comme des chaînes, aussi sur plusieurs lignes.
- Tests : `tst_reindenter`, `tst_lineops`.
- Essais sur des copies : sources du projet inchangées, sauf le long texte JSON de
  `Config.cpp` (suite d'une concaténation, indentée d'un niveau de plus) ; 93 fichiers YAML et
  60 modules Python relus identiques ; 700 modules CMake sans refus ; 296 scripts système,
  un seul refusé (`fcitx5-diagnose`).
- Problèmes trouvés par ces essais : tabulation au début du texte d'un bloc YAML `|`, lexer
  CMake perdu dans les commentaires entre crochets, temps quadratique sur un gros fichier
  (1,3 Mo : 0,3 s après correction).

**Limites** : JSX et TypeScript non gérés ; un fichier à 2 espaces passe à `tabWidth`.

## 2026-12-15 — Publication de la version 0.1.4

- Version 0.1.4 (`/release`) : réindentation (étape 22) et mails en lecture seule, annoncés
  comme un essai (étape 21) ; section `v0.1.4` dans `docs/CHANGELOG.md`, tag `v0.1.4`.
- Mesures hors écran (5 fichiers), avant / après la réindentation : démarrage 96 / 97 ms,
  PSS 43,3 / 43,4 Mo.

## 2026-12-15 — Vérification sur la future Debian

- Cap choisi : Debian 13 et suivantes ; ni Debian 12 ni Windows (terminal QTermWidget).
- `.github/workflows/debian-testing.yml` : compile, teste et installe le `.deb` dans
  `debian:testing` à chaque tag `v*`, en parallèle de la Release et sans la bloquer.
- Commandes essayées sur Debian 13 (aucun avertissement de dépréciation, 54 tests verts) ;
  premier passage sur GitHub en échec : `#include <QElapsedTimer>` manquant dans
  `tst_fuzzymatcher` (inclus par ricochet jusqu'à Qt 6.8). Corrigé, à relancer.

## 2026-12-15 — Nouveau look : la fenêtre (étape 23)

- Maquettes comparées avant de coder ; choix : panneaux flottants, sans barre de menus (celle-ci
  disparaît à l'étape 24). Étapes 23 à 25 ajoutées à la feuille de route.
- `RoundedPanel`, `AppStyle` étendu (onglets, barres de défilement, barre de menus, chevrons),
  arbre aéré, barre d'état en pastilles, `Theme::accent`. Qt 6.6 au minimum (`QPalette::Accent`).
- `MailIndicator`, à côté de l'IA : il montre la connexion sans jamais l'ouvrir ; clic : page des
  mails. `ImapClient` signale `linkChanged`.
- Corrigé : « Prêt » s'écrivait par-dessus le chemin du fichier au démarrage (QStatusBar ne cache
  que les éléments déjà visibles).
- Mesures hors écran, avant / après, lancements alternés : démarrage (5 fichiers, 80 lancements)
  110 / 114 ms pour un écart-type de 20 ms, minimum 87 / 84 ms ; PSS 43,1 / 43,1 Mo ;
  défilement (médiane par image) environ 3,0 / 2,3 ms.

Premier essai sur un vrai écran, avis de l'utilisateur : aspect « cheap », barre de menus encore
là. Repris le jour même : menu ☰ (avancé de l'étape 24), interligne, chevrons de pliage à la place
des carrés, icônes redessinées, onglets teintés par le thème, barre horizontale à la demande,
menus, champs et boutons plats.

Deuxième avis : encore « cheap ». Passe de soustraction : `FileTreeDelegate` (noms estompés sauf
le fichier courant, état Git en point et non plus en couleur du nom), icônes grises, barre d'état
sans pastilles, fond de fenêtre plus proche des panneaux. Police du code : DejaVu Sans Mono par
défaut du système ; JetBrains Mono proposée à l'essai (`editor.fontFamily`).

Troisième avis : mieux avec JetBrains Mono, sauf le terminal. `CodeFont` choisit la police du code
(JetBrains Mono si installée) et égalise l'interligne ; terminal en variante NL,
marges de 12 px, fond de la couleur de l'arbre (demande de l'utilisateur). Taille par défaut 10 au lieu de 11 (jugée trop grosse avec JetBrains Mono). Fenêtres de recherche : ombre et coins peints par `FuzzyPopup`, une ligne par
élément. Graphe Git : une colonne (voies, badges, sujet, date courte) ; commit, date et auteur
au-dessus du diff, `git show` ne les répète plus (`--format=%b`).

Icône de l'application redessinée : goutte d'encre violette avec un curseur de texte, sans
tuile (une tuile sombre se perdait dans une barre sombre) ; choisie par l'utilisateur.

Étape 25 : en-tête commun aux quatre pages de droite (`PanelHeader`, `PanelButton`) et détail
commun au graphe et aux mails (`DetailHeader`), au lieu de quatre copies. Mails sur deux lignes
(`MailDelegate`), résultats avec nom, dossier et compteur par fichier, code de la réponse de l'IA
dans la police et sur le fond de l'éditeur (`setMarkdown` ignore la feuille de style par défaut :
formats posés après coup). Les textes du serveur et du dépôt restent du texte brut, infobulles
comprises (`ToolTip::plain`).

**Reste** : avis sur écran pour les pages de droite, essai avec une vraie boîte mail (étape 21).

## 2026-12-15 — Publication de la version 0.2.0

- Version 0.2.0 (`/release`) : nouveau look (étapes 23 à 25), police du code, indicateur des
  mails, nouvelle icône ; section `v0.2.0` dans `docs/CHANGELOG.md`, tag `v0.2.0`.

## 2026-12-15 — Retrait des mails, fichiers non UTF-8 protégés, nouvelle feuille de route

- Mails (étape 21) retirés, choix de l'utilisateur : hors du rôle d'un éditeur, mot de passe en
  clair, contenu non fiable à analyser. `src/mail`, `MailView`, `MailDelegate`, `MailIndicator`,
  `MailSettings`, `mail:toggle` (ctrl-shift-m redevient libre) et leurs tests supprimés.
  `DetailHeader`, `PanelHeader` et `ShortDate` restent (graphe Git). Une section `mail` restée
  dans un config.json est ignorée sans avertissement.
- Correctif (perte de données) : un fichier Latin-1 ouvert, modifié puis enregistré perdait ses
  accents (U+FFFD écrits sur le disque) avec pour seul signe « UTF-8 ⚠ ». `EditorTab::save` et
  `saveAs` refusent maintenant d'écraser un fichier lu comme UTF-8 invalide ; copie sous un autre
  nom permise. Tests `tst_editortab::utf8InvalideJamaisEcrase`, `utf8InvalideSupprimeDuDisque`.
- Feuille de route : étapes 26 (ne rien perdre), 27 (`shellcheck`, `ruff`), 28 (navigation,
  arborescence), 29 (relire les changements).

**Décision** : pas de LSP pour l'instant ; l'utilisateur code surtout en Python et Bash, deux
linters donnent l'essentiel sans serveur en mémoire. LSP Python à revoir ensuite.

**Reste à faire** : suite de l'étape 26 (Latin-1 lu et écrit dans son encodage, copies de
secours, session).

## 2026-12-15 — Étapes 26 à 29 : ne rien perdre, erreurs soulignées, navigation, changements

**Fait**
- Étape 26 : `TextEncoding` (Latin-1, Windows-1252), `BackupStore`, `SessionStore`, bandeau de
  récupération (`NoticeBar`). Essai réel : processus tué (SIGKILL), texte retrouvé ensuite.
- Étape 27 : `LintTool`, `LintController`, `LintIndicator` ; f8. Essayés avec ruff 0.17.7 et
  shellcheck 0.11.0 ; `tst_lint::vraisLinters` est sauté s'ils ne sont pas installés.
- Étape 28 : ctrl-r, ctrl-g, `ik fichier:42`, `FileActions` (clic droit, f2, suppr).
- Étape 29 : marge (`GitGutter`, `LineDiff`), page ctrl-shift-m (`GitChanges`,
  `GitChangesView`), `DiffView` partagé avec le graphe ; cases à cocher redessinées (`AppStyle`).

**Sécurité**
- Faille corrigée, présente dans la 0.2.0 : `diff.submodule=diff` dans la config d'un dépôt et
  `diff.external` dans celle d'un sous-module faisaient exécuter une commande en affichant un
  commit ou les modifications en cours dans le graphe Git. `--submodule=short` partout ; test
  `tst_gitchanges::depotPiege`, qui échoue sans le correctif.
- Commit : programmes de signature et hooks du dépôt neutralisés.

**Décisions**
- Les hooks (pre-commit compris) ne sont pas lancés par un commit fait dans Inkwell.
- ruff garde la configuration du projet, shellcheck non (`--norc`).
- Supprimer = corbeille seulement ; sans corbeille, l'opération échoue.

**Reste à faire** : essai à l'écran par l'utilisateur ; `shellcheck` et `ruff` à installer ;
version à publier (correctif de sécurité).

## 2026-12-16 — État de santé (étape 30)

**Fait**
- `ik --doctor` (`HealthCheck`) : configuration, dossier d'état, git, shellcheck, ruff, icônes
  SVG ; commande à lancer pour chaque manque. Traité avant `QApplication` : marche sans écran.
  Code de sortie 1 s'il y a quelque chose à régler. Tests `tst_healthcheck`.
- `.deb` : `shellcheck` passe de Suggests à Recommends, `ruff` en Suggests (il n'est pas dans
  Debian 13).
- `ruff` 0.17.7 et `shellcheck` 0.10.0 installés : `tst_lint::vraisLinters` passe.

**Reste à faire** : essai à l'écran des étapes 26 à 29 par l'utilisateur ; version à publier
(correctif de sécurité).

## 2026-12-16 — Aperçu Markdown (étape 31)

**Fait**
- `markdown-preview:toggle` (ctrl-shift-m, comme Pulsar) : `MarkdownView`, suit l'onglet et la
  frappe. `git:changes` passe de ctrl-shift-m à alt-shift-g (choix de l'utilisateur).
- `MarkdownBrowser`, tiré d'`AiResultView` : les réponses de l'IA ont aussi les tableaux à
  filets et les citations estompées, et ne lisent plus aucune image locale.

**Décisions**
- Pas de moteur web : ni Mermaid, ni formules, ni HTML. Pas d'image SVG (elle peut faire lire
  d'autres fichiers) ni distante.

**Reste à faire** : essai à l'écran ; coloration des blocs de code et défilement synchronisé si
le besoin se confirme.

## 2026-12-16 — Correctif : flèches ↑ / ↓ dans l'éditeur

**Fait**
- Signalé par l'utilisateur : liste de complétion (« if » en Python) impossible à parcourir
  avec ↓. Cause : `alt-g down` / `alt-g up` faisaient retirer ↓ et ↑ seules à Scintilla.
  `EditorTab::setReservedKeys` ne retire plus que la première frappe d'une séquence.
- Tests dans la fenêtre : `flechesDansLaFenetre` (`tst_autocomplete`), `suiteDeSequence`
  (`tst_multicursor`).

## 2026-12-16 — Snippets Python revus (Python 3.13)

**Fait**
- `class` ne propose plus d'hériter de `Base` (nom inexistant, signalé par ruff) ; `classh`
  pour hériter. Ajouts : `adef`, `match`, `witho`.
- Corrigés : `im` / `fim` (`package/module` n'est pas du Python), `dc` (`.items()` manquait),
  `asr` (forme `with`), `tryef` (`e` inutilisée), `pdb` (`breakpoint()`), `ipdb` / `pudb` (une
  instruction par ligne).
- Texte par défaut de chaque snippet compilé avec Python 3.13 et passé à ruff : il ne reste
  que les noms d'exemple à remplacer (`condition`, `variable`, `Parent`…).
- Alignés ensuite sur les PEP 8 et 257 (demandé) : docstring dans `def`, `defs`, `adef` et
  `__init__` (le curseur finit dans le corps, sans `pass`) ; famille `try` avec une exception
  précise (`ValueError`) et `raise` seul ; guillemets doubles ; noms d'exemple parlants
  (`item`, `iterable`, `mapping`). Contrôlés avec les règles E, W, F, D (pep257), N, UP, B,
  SIM, PIE, RUF, C4 et `ruff format`.

## 2026-12-16 — Aperçu Markdown : rendu à corriger (diagnostic, rien de corrigé)

Signalé par l'utilisateur sur `~/git/python_init/sources/tp-python-initiation.md` (Markdown
pour Pandoc). Reproduit hors écran avec `MarkdownBrowser` (thème dracula, 760 px) et `grab()`.

**Constaté**
- Commentaire `<!-- … -->` affiché en texte ; celui du début contient ` ```python `, qui ouvre
  un faux bloc de code : le début du document est avalé, et les blocs suivants décalés.
- `::: {.corrige #…}` et `:::` affichés tels quels.
- Images `![](x.png){width=13cm}` : l'image n'apparaît pas, `{width=13cm}` reste en texte. Qt
  supprime une image sans texte alternatif ; avec `![alt](x.png)`, elle est bien dans le document.
- Plus bas dans la page, des titres (« 3. Opérations arithmétiques ») et des lignes
  `::: {.corrige …}` ne sont pas dessinés (une place vide), alors que `setMarkdown` seul les met
  bien dans le document. Cause non trouvée ; à chercher dans `render()` (`styleCode`,
  `styleTables`, `styleQuotes`) ou dans la mise en page.
- Liens en bleu foncé, presque illisibles sur le fond sombre (couleur `Link` non réglée dans
  `setTheme`).
- Mise en forme serrée : pas d'espace avant les titres, blocs de code sans marge intérieure,
  citations sans filet à gauche.

**Pistes (non décidées)** : préparer le texte avant `setMarkdown`, hors des blocs de code :
retirer les commentaires, traiter `:::` et les attributs `{…}`, donner un texte aux images sans
`alt`. Puis espacements et couleur des liens.

**Reste à faire** : tout ce qui précède, avec des tests dans `tst_markdownview`.

## 2026-12-16 — Aperçu Markdown : rendu corrigé

**Fait**
- `MarkdownSource` (nouveau) : prépare le texte hors du code. Commentaires HTML retirés, `:::`
  montrés par un filet et leur nom (« corrige · c03-2 »), attributs `{…}` retirés, largeur des
  images respectée, images sans texte alternatif affichées.
- Titres invisibles : Qt laissait des blocs de hauteur nulle après les retouches faites une par
  une ; tout passe dans un seul `beginEditBlock`.
- Mise en forme : espace avant les titres, blocs de code arrondis avec marge, filet des
  citations (sans italique), listes resserrées. Vaut aussi pour les réponses de l'IA.
- Liens bleu foncé du diagnostic : défaut de l'essai seulement (palette de l'application non
  posée) ; rien à corriger.

**Reste à faire** : avis de l'utilisateur à l'écran ; coloration du code si besoin.

## 2026-12-16 — Aperçu Markdown : code coloré

**Fait**
- `CodeHighlighter` (nouveau) : lexers et thème des onglets. Sessions `>>>` reconnues sans
  langage, résultats non colorés. Vaut aussi pour les réponses de l'IA. Tests
  `tst_codehighlighter`.
- Deux blocs de code qui se suivent (script, puis résultat) ont chacun leur fond.

**Mesures** (hors écran, support de 1 600 lignes) : rendu après une frappe 85 ms au lieu de 40,
premier rendu 200 ms au lieu de 135 ; environ 13 Mo de plus, seulement si l'aperçu sert.

## 2026-12-16 — Longue session : mémoire mesurée, deux défauts corrigés

**Mesures** (fenêtre réelle hors écran, usage accéléré) : onglets, frappe, analyse, pages Git,
recherche, popups, aperçu Markdown et terminal répétés des dizaines à des centaines de fois :
mémoire stable après le premier passage, temps par action constant.

**Corrigé**
- Fichier ouvert réécrit sans cesse : chaque rechargement gardait l'ancien et le nouveau texte
  entiers dans l'historique d'annulation. `EditorTab::replaceAllText` ne remplace plus que les
  lignes entre le début et la fin communs ; ctrl-z rend toujours la version d'avant.
- Plantage de QScintilla quand la liste de complétion s'ouvre avec le curseur hors de tout écran
  (fenêtre qui déborde) : `Autocomplete` n'ouvre pas la liste dans ce cas.

**Limite** : un fichier entièrement différent à chaque réécriture fait encore grossir
l'historique, rendu à la fermeture de l'onglet.

## 2026-12-16 — Étape 32 : terminal à droite, exécuter le script

**Fait**
- Terminal déplacé du bas vers la droite, avec les autres pages : une seule visible à la fois, le
  shell continue caché. `m_vSplitter` supprimé.
- `script:run` (ctrl-shift-r) et `ScriptRunner` (nouveau) : enregistre, puis tape la commande dans
  le terminal. Tests `tst_scriptrunner`, `tst_terminalpanel` complété.

**Corrigé**
- `TerminalPanel::changeDir` : un dossier dont le nom contient un caractère de contrôle (retour à
  la ligne, ctrl-c) pouvait taper une commande à l'ouverture du projet. Refusé.

- Lignes du terminal coupées en passant d'une page de droite à l'autre (signalé par
  l'utilisateur) : il n'est plus retaillé pendant la bascule ni caché, et garde sa largeur.

**Limite** : réduire le terminal à la souris coupe toujours les lignes trop longues (QTermWidget).

**Décisions** (utilisateur)
- Terminal toujours à droite, sans réglage ; script lancé dans son dossier, enregistré d'office,
  focus au terminal.
- Passage du dépôt en public retiré de la feuille de route : à revoir après plusieurs semaines
  d'utilisation.

**Reste à faire** : avis de l'utilisateur à l'usage.

## 2026-12-16 — Publication de la version 0.3.0

**Fait**
- Étapes 26 à 32, retrait des mails, deux correctifs de sécurité. Notes dans
  `docs/CHANGELOG.md`, validation et `.deb` vérifiés avant le tag.

## 2026-12-16 — Correctif : coins du terminal

- Coins carrés depuis la 0.3.0 : le QTermWidget, créé une fois le panneau affiché, passait
  au-dessus des masques de `RoundedPanel`. Placé dessous (`lower`) ; test dans `tst_terminalpanel`.

## 2026-12-16 — Étape 33 : thèmes d'Inkwell et menu des thèmes

**Fait**
- Encre, Papier (clair), Braise et Vice dans `ThemeCatalog`.
- `ThemeIndicator` dans la barre d'état et `theme-selector:show` ; `Config::writeTheme` ne change
  que la valeur de `theme` dans le texte du fichier. JSON invalide : rien n'est écrit.
- Tests dans `tst_config`, `tst_settingsreload`, `tst_theme`.

**Reste à faire** : avis de l'utilisateur à l'usage.

## 2026-12-16 — Publication de la version 0.4.0

**Fait**
- Étape 33 (thèmes d'Inkwell, menu des thèmes) et coins du terminal. Notes dans
  `docs/CHANGELOG.md`, validation et `.deb` vérifiés avant le tag.

## 2026-12-17 — Étape 34 : mode cahier (branche `cahier`)

**Fait**
- `notebook:toggle` (ctrl-shift-n, f4 étant peu accessible sur le portable) : `NotebookSpace`, second espace de la fenêtre, assemble les briques
  existantes sur le dossier `notebook.path`. Créé à la première bascule.
- `NoteSaver` : enregistrement automatique, jamais par-dessus un changement extérieur.
- `NotebookLocator` : dossier demandé une fois, écrit dans config.json (`Config::writeNotebookPath`).
- Thème « Cahier ». Bandeau si le cahier est ouvert comme projet. Tests `tst_notebook`.
- Prototype du dessin dans le dépôt `../ib`, non commité : à reprendre à l'étape 36.

**Décisions** (utilisateur)
- Un seul cahier, une seule fenêtre, pas de commande `ib` ; `ik` démarre toujours en mode code.
- Les `.md` du projet restent au mode code : c'est le dossier qui décide, pas le type de fichier.
- `../ib` à effacer une fois son code repris.

**Limites**
- Deux `ik` peuvent encore ouvrir le cahier en même temps (étape 35) ; une note changée dans l'un
  est rechargée ou signalée dans l'autre.
- Cahier en clair sur le disque jusqu'à l'étape 38.
- Vu en passant, déjà là avant : un fichier ouvert place le curseur à la fin du texte.

**Reste à faire** : essai de l'utilisateur, puis étape 35.

## 2026-12-17 — Étape 35 : le cahier suit l'utilisateur

**Fait**
- `NotebookClaim` : verrou `flock` et demande par socket locale (nom dans le fichier du verrou,
  socket dans le dossier d'exécution de l'utilisateur). Asynchrone : la fenêtre ne se fige pas.
- Tenant mort : verrou rendu par le noyau, textes retrouvés par `BackupStore`. Tenant figé
  (3 s sans réponse) : reprise après accord ; à son réveil il n'écrit plus rien dans les notes et
  laisse son texte dans les copies de secours.
- Corrigé : la palette de fichiers du cahier survivait à celui-ci (pointeurs morts).
- Tests : `tst_notebookclaim` (vrais processus, SIGKILL et SIGSTOP), `tst_notebook`.

**Décisions**
- `flock` plutôt que `QLockFile`, dont la libération efface le fichier même s'il a été repris.

**Limites**
- Verrou propre à une machine : un cahier synchronisé peut être ouvert sur deux postes.
- L'historique d'annulation ne suit pas le cahier d'une fenêtre à l'autre.

**Reste à faire** : essai de l'utilisateur ; étape 36, ses retouches au prototype de dessin d'abord.

## 2026-12-17 — Étape 36 : dessins dans le cahier

**Fait**
- Prototype `../ib` repris tel quel dans `src/draw` (tests, police, licences). `DrawPage` remplace sa
  fenêtre ; feuille à la couleur du thème, bouton clair / sombre gardé.
- `DrawingTab` : page posée sur l'`EditorTab`, dont le texte reste le contenu du fichier.
- `notebook:new-drawing` (ctrl-alt-n). Recherche et remplacement laissent les dessins de côté.

**Décisions** (utilisateur)
- Prototype intégré sans changement ; ses retouches viendront après essai.

**Limites**
- Le choix clair / sombre de la feuille n'est pas retenu d'une ouverture à l'autre.
- Tracé jamais comparé chiffre à chiffre avec rough.js.

**Reste à faire** : étape 37. Retouches et flèches accrochées remises à plus tard, à l'usage
(utilisateur) ; `../ib` supprimé.

## 2026-12-17 — Étape 37 : modèles de notes

**Fait**
- `NoteTemplates`, `NewNoteDialog` : `ctrl-n` propose les modèles du dossier `Modèles` du cahier.
- Contact et Projet fournis une fois (retenu par `.inkwell/templates`).
- Corrigé : une note nommée « Dr. Martin » ne recevait pas « .md ».

**Décisions** (utilisateur)
- Étape ajoutée avant les notes liées, renumérotées : liens 38, coffre 39, tableaux 40 (les entrées
  précédentes de ce journal parlent des anciens numéros).
- Deux modèles fournis, Contact et Projet ; `type:` servira aux tableaux de l'étape 40, qui devront
  laisser de côté le dossier `Modèles`.

**Reste à faire** : avis de l'utilisateur sur les champs ; étape 38.

## 2026-12-17 — Étape 38 : notes liées

**Fait**
- `WikiLinks`, `NoteIndex`, `NoteLinks`, `BacklinkFinder`, `DrawImage` ; `ctrl-alt-e`, `alt-enter`,
  `ctrl-alt-b`. `Autocomplete::setSource`, `MarkdownView::setFilter`, `MarkdownBrowser::setImageLoader` :
  sans effet en mode code.
- Essai sur 5000 notes (`tst_notelinks`) : premier index 0,24 s, depuis le cache 0,07 s, en tâche de
  fond ; rétroliens 3 ms, renommage 25 ms.

**Décisions** (utilisateur)
- Liens courts ; une note créée par un lien va dans le dossier de la note où l'on écrit.

**Limites**
- Seuls les renommages faits dans Inkwell mettent à jour les liens ; les liens Markdown ordinaires
  `[x](a.md)` ne suivent pas.
- Une note qui n'est pas en UTF-8 n'est pas indexée.

**Reste à faire** : essai de l'utilisateur ; étape 39.

## 2026-12-17 — Étape 39 : coffre chiffré

**Fait**
- `Vault`, `VaultPresence`, `VaultController`, `VaultPrompts`, `VaultArchive`, `Keyring` ; `ctrl-alt-v` ;
  `notebook.lockAfterMinutes`, `notebook.keyring`. `notebook.path` désigne le dossier chiffré, reconnu à
  son `gocryptfs.conf` : rien d'autre à régler.
- `tst_vault` avec le vrai gocryptfs : mots de passe, clé de secours, inactivité, plantage, processus tué
  pendant la frappe, deux fenêtres, corbeille, export et import, trousseau (faux `secret-tool`).

**Constaté dans gocryptfs 2.5.1**
- `-passwd -masterkey` accepte une clé fausse et rend le coffre illisible : Inkwell vérifie d'abord la clé
  en lecture seule, sur un fichier témoin (`.inkwell/coffre`).
- `-passwd` laisse `gocryptfs.conf.bak`, que l'ancien mot de passe ouvre encore : effacé.

**Audit de sécurité**
- Corrigé : un lien symbolique dans `.inkwell` (cahier reçu d'ailleurs) faisait écraser un fichier extérieur
  (`tst_notebook`, `etatPiege`). Messages d'erreur en texte brut.
- Demandé par l'utilisateur : en mode cahier, l'aperçu est toujours ouvert à droite des notes Markdown, pas des
  dessins ni des tableaux de l'étape 40 (la recherche prend sa place le temps des résultats).
- Coffre fermé, son point de montage est en lecture seule : aucune note ne s'y écrit en clair.

**Limites**
- Trousseau non essayé avec le vrai `secret-tool` (absent ici). `tst_vault` est sauté sans gocryptfs ou
  `/dev/fuse` (CI).
- Dernier `ik` planté : le coffre se referme au prochain démarrage, ou seul après `lockAfterMinutes`.

**Reste à faire** : essai de l'utilisateur ; étape 40.

## 2026-12-17 — Étape 40 : tableaux de fiches

**Fait**
- `FrontMatter` (lecture sortie de `WikiLinks`), `NoteTableView`, `NoteTableModel`, `NoteTableFilter` ; `ctrl-alt-g`.
  Présentation par type dans `.inkwell/tables.json`. `NoteIndex::noteChanged`, `EditorTabs::fileShown`.
- 5000 fiches (`tst_notetable`) : ouverture 31 ms, filtre 4 ms, une case 9 ms, tri 14 ms.

**Décisions**
- Un tableau par `type:`, où que soient les notes ; pas de fichier de tableau, rien à créer.
- Une propriété trop compliquée est refusée plutôt que réécrite : le résultat est relu avant d'être gardé.
- Le tableau prend toute la place, sans panneau d'aperçu (demande de l'utilisateur).

**Limites**
- Le nom se change dans l'arborescence, pas dans le tableau. Dates triées comme du texte : `2026-12-17` se
  trie bien, `17/12/2026` non.

**Reste à faire** : essai de l'utilisateur ; branche `cahier` à fusionner.

## 2026-12-17 — Étape 41 : endurance

**Fait**
- `scripts/torture.sh` et le skill `/torture` : un robot (`tests/torture`) pilote de vraies fenêtres sur 3 projets de
  30 000 fichiers et un cahier de 10 000 notes ; verdict selon des seuils. Hors de ctest.
- Ligne géante (JSON minifié) : cache de mesures de Scintilla agrandi. À 1 Mo, une touche passe de 550 à 50 ms.
- Journal de 90 Mo : page de 140 à 5 ms, touche de 260 à 127 ms. L'accessibilité de QScintilla recomptait les
  caractères depuis le début à chaque mouvement du curseur : en veille sans lecteur d'écran
  (`EditorAccessibility`) ; la complétion ne copie plus que les 2 premiers Mo.
- `MemoryTrimmer` : mémoire des onglets fermés rendue au système.

**Corrigé, trouvé par la torture**
- Note fermée puis rouverte aussitôt : l'ancien onglet, détruit après, arrêtait la surveillance du nouveau, et la
  note ne s'enregistrait plus toute seule (`FileSyncController::leave`).
- Cahier cédé puis redemandé aussitôt : la libération en retard emportait le nouveau verrou (`NotebookClaim`).

**Limites**
- Frappe dans un journal de 90 Mo : 127 ms, dans QScintilla, cause non trouvée. Une ligne géante sans coloration
  (`.txt`) ne profite pas du cache.
- Réveil avec un lecteur d'écran : testé sans vrai lecteur (Orca).
- Non couverts par la torture : 8 h d'horloge, écran réel et xrdp, coffre chiffré, IA.

**Reste à faire** : essai de l'utilisateur ; branche `cahier` à fusionner.

## 2026-12-17 — Audit de sécurité : six failles corrigées

**Corrigé**, chaque piège prouvé avant, puis gardé en test
- Critique, à la simple ouverture d'un dossier (version publiée comprise) : commande lancée par un clone partiel
  dont un objet manque, par un filtre au nom vide, par un filtre au nom non UTF-8 (`GitSafety`, `GitCommand`).
- Haute : « Restaurer » dans un cahier reçu d'ailleurs pouvait écrire n'importe quel fichier (`BackupStore`).
- Moyenne : regex dans l'onglet, plantage sur une longue ligne et gel (`TextSearch` passe à PCRE) ; tube nommé
  dans `.inkwell`, gel (`NotebookSpace::intruderInState`).

**Vérifié sain** : terminal (titre, OSC 52), `core.worktree` hors du dossier, recherche dans les fichiers.

**Limites**
- Vrai clone partiel : afficher un ancien commit ou changer de branche échoue si des objets manquent ; faire un
  `git fetch` ou le `switch` au terminal.
- Une ligne trop coûteuse pour une regex est sautée sans le dire.
- Non testés : coffre (gocryptfs absent), très gros dépôts, JSON géant, liens OSC 8.

**Reste à faire** : publier une version corrective.

## 2026-12-17 — Page de présentation, fusion du cahier

**Fait**
- `docs/presentation.html` : présentation et guide par usage, en un seul fichier sans réseau. Captures du vrai
  `ik` sur un projet et un cahier de démonstration ; rendu vérifié dans Firefox seulement.
- README : cahier, IA, `gocryptfs`. CONFIG : quatre commandes absentes de la liste (`git:switch-branch`, `ai:*`).
- Branche `cahier` fusionnée dans `main` et poussée (étapes 34 à 41, audit de sécurité).

- `scripts/presentation.py` assemble la page (modèle et captures dans `docs/presentation/`) ; `/release` le lance et
  fait relire le guide.
- `scripts/captures.sh` refait les captures et nomme celles dont l'écran a changé (`tests/captures`).

**À savoir** : `docs/presentation.html` ne se modifie pas à la main. Les images dépendent des polices et
de la version de Qt de la machine.

**Reste à faire** : essayer le coffre avec `gocryptfs`, puis publier une version.

## 2026-12-17 — Publication de la version 0.5.0

**Fait**
- Cahier (étapes 34 à 40), endurance (41), correctifs de l'audit de sécurité. Notes dans
  `docs/CHANGELOG.md`, page de présentation relue, validation et `.deb` vérifiés avant le tag.

**À savoir**
- `tst_vault` est sauté sans `gocryptfs` : le coffre n'a pas été retesté depuis l'étape 39. Avertissement dans les
  notes de version et sur la page, à retirer après l'essai de l'utilisateur.

## 2026-12-17 — Version 0.5.1, après l'échec de la 0.5.0

**Problème** : `tst_notetable` échouait sur GitHub (conteneur sans `LANG`). En langue « C », le mode numérique de
`QCollator` ne fait rien : « 10 » se triait avant « 9 ». Le tag `v0.5.0` reste, sans Release.

**Corrigé** : `NoteTableFilter::compare` compare lui-même les suites de chiffres, et laisse le reste à QCollator.
Test `triSansLangue` ; tous les tests passent sans `LANG`.

**À savoir** : sur la machine de développement, `tst_filewatcher` échouait parce que plus de 130 `dbus-daemon`
lancés automatiquement par des programmes Qt sans bus de session occupaient toutes les instances inotify (128).
Lancer les tests avec un bus de session, ou nettoyer ces processus.

## 2026-12-18 — Étape 42 : cahier sous LUKS, export chiffré

**Décision** (de l'utilisateur) : le disque entier est chiffré par LUKS ; Inkwell ne chiffre plus le cahier. Il garde
seulement un export et un import en un seul fichier compressé et chiffré, pour sauvegarder ou transférer le cahier.
Perdu en connaissance de cause : le verrouillage du cahier au clavier et après inactivité (verrouiller l'écran).

**Fait**
- Retirés : `Vault`, `VaultController`, `VaultPresence`, `VaultPrompts`, `VaultArchive`, `Keyring`, `tst_vault`,
  les commandes `notebook:lock` (`ctrl-alt-v` libéré), `notebook:change-password`, `notebook:encrypt`, la case
  « Protéger par un mot de passe » de la première bascule, les réglages `lockAfterMinutes` et `keyring` (une
  ancienne config se charge toujours : clés inconnues ignorées).
- `NotebookArchive` : tar du cahier sans `.inkwell`, chiffré par `gpg --symmetric --cipher-algo AES256`. Phrase de
  passe sur l'entrée standard (`--passphrase-fd 0`, `--pinentry-mode loopback`), jamais en argument ni dans
  l'environnement, jamais gardée par gpg-agent (`--no-symkey-cache`). Le tar en clair est un fichier temporaire
  0600 à côté de la sortie, effacé quoi qu'il arrive. Import : déchiffré et extrait à côté du cahier, liens et
  fichiers spéciaux refusés, puis échange des dossiers (l'ancien gardé en `….ancien-DATE`).
- `NotebookTransfer` + `ArchivePrompts` : questions (phrase de passe demandée deux fois à l'export, redemandée si
  fausse à l'import), comparaison des dates reprise de l'ancien coffre.
- `ik --doctor` et `.deb` : `gnupg` à la place de `gocryptfs` et `libsecret-tools`.
- `tst_notebookarchive` (avec le vrai gpg, dans un `GNUPGHOME` temporaire) ; 71 tests verts, `valider.sh` réussi.
  Compilé et testé dans un chroot Ubuntu 26.04 (Qt 6.10), pas sur Debian 13.

**Choix** : gpg plutôt qu'age, car `age -p` ne lit la phrase de passe que sur un terminal, pas depuis une fenêtre.

**Reste à faire**
- Sortir le cahier gocryptfs actuel : `gocryptfs <coffre> <dossier vide>`, `cp -a` vers le disque LUKS, régler
  `notebook.path`, puis supprimer l'ancien coffre une fois les notes vérifiées.
- `/audit-securite` sur l'export et l'import ; essai réel sur Debian 13 ; notes de version (migration) au `/release`.

## 2026-12-18 — Publication de la version 0.6.0

**Fait**
- Version 0.6.0 : étape 42 (cahier sous LUKS, export chiffré par gpg), avec une note de migration pour les cahiers
  gocryptfs dans `docs/CHANGELOG.md`.
- `scripts/valider.sh` réussi sur Debian 13 ; page de présentation déjà à jour depuis l'étape 42.

**Reste à faire**
- `/audit-securite` sur l'export et l'import du cahier.

## 2026-12-18 — Audit de sécurité de l'export et de l'import du cahier

**Trouvé** (`/audit-securite`, pièges rejoués en bac à sable)
- Moyenne : le tar en clair de l'export était créé à côté du fichier exporté, donc souvent sur une clé USB ; effacé,
  il y restait récupérable, et entier si ik était tué pendant l'export.
- Basse : bombe de compression à l'import (gpg compresse : 2,8 Mo chiffrés donnaient 2 Gio).
- Basse (bug) : un cahier avec un lien symbolique s'exportait, mais son import était refusé.
- Sain : tar résiste aux liens, liens durs, `..` et chemins absolus (vérifié avec la commande exacte) ; `.inkwell`
  d'une archive confiné (session et copies de secours) ; erreurs en texte brut ; arguments sans shell.

**Fait**
- `NotebookArchive` : tar en clair dans `workDir` (`<cahier>/.inkwell`, déjà exclu du tar ; refusé si c'est un lien),
  export refusé tant que `firstOddEntry` trouve un lien ou un fichier spécial, import plafonné par
  `gpg --max-output` à `importLimit` (moitié de la place libre moins une marge).
- `tst_notebookarchive` : `tarEnClairDansLeCahier`, `lienRefuseALExport`, `bombeDeCompression`.

## 2026-12-18 — Publication de la version 0.6.1

**Fait**
- Version 0.6.1 : correctifs de l'audit de sécurité de l'export et de l'import du cahier. Remplace la 0.6.0, dont la
  compilation sur GitHub a été annulée en cours de route (pas une erreur du code) ; le tag `v0.6.0` reste, sans Release.

## 2026-12-18 — Étape 43 : IA dans le cahier, réécrire la note

**Fait**
- `notebook:ai-rewrite` (`ctrl-alt-r`, menu Affichage, clic droit dans le cahier) : la note entière est réécrite par
  l'IA de la section `ai` (orthographe, grammaire, clarté, mise en forme), d'après son modèle si elle a un `type:`.
- `src/ai/AiNoteWriter` : consigne (règles communes, puis modèle ou mise en forme libre), réponse extraite d'un
  éventuel bloc ```markdown, garde-fou `check` (valeurs de l'en-tête, liens, tags, adresses, cases, longueur),
  proposition, `accept()` en une action si la note n'a pas changé, `reject()` qui annule aussi une requête en cours.
- `src/ui/AiProposalView` : page de validation à droite, à la place de l'aperçu ; lignes et mots changés surlignés
  des deux côtés (`LineDiff` sur les lignes, puis sur les mots), défilement lié, ctrl-entrée / échap / n / p.
- `NoteTemplates::templateText` : modèle brut sans sa ligne `dossier:`.
- Tests : `tst_ainotewriter`, `tst_aiproposalview`, `tst_notebook::reecritureParLIa`.

**Choix**
- Même IA que le code (modèle interne pour l'utilisateur) : pas de réglage propre au cahier.
- Tout ou rien, et rien sans validation : un LLM peut perdre une ligne ou changer une nuance sans qu'on le voie.

**Reste à faire**
- Essai à la main avec le vrai modèle (qualité de la consigne, temps de réponse sur une longue note).
- Plus tard : orthographe seule, proposition modifiable, acceptation changement par changement.

## 2026-12-18 — Étape 44 : IA dans le cahier, rédiger une fiche

**Fait**
- `notebook:ai-draft` (`ctrl-alt-d`, menu Affichage, clic droit dans le cahier) : un texte en vrac collé dans une
  fiche (mail, signature, notes) est rédigé par l'IA en fiche suivant son modèle : en-tête rempli, sections rédigées.
- `AiNoteWriter::Mode::Draft` : consigne propre (date du jour pour les dates relatives, rien d'inventé, valeurs
  remplies gardées, politesse et signature retirables) ; `check` sans règle de longueur, mais chaque adresse mail et
  chaque numéro de téléphone (comparé sur ses 9 derniers chiffres) du texte doit rester.
- `NoteTemplates::forFolder` : modèle d'une note faite à la main dans `Contacts`, `Projets`…
- `AiProposalView::showPending(title, origin)` : page titrée « Rédaction » ou « Réécriture ».
- Tests : `tst_ainotewriter` (consigne, garde-fou, acceptation, `forFolder`), `tst_aiproposalview`,
  `tst_notebook::redactionParLIa`.

**Choix**
- Même chemin que la réécriture (pas de nouvelle classe) : seuls la consigne, le garde-fou et les libellés changent.
- Sans modèle, rien n'est envoyé : une fiche sans modèle n'a pas de propriétés à remplir (ctrl-alt-r reste là).

**Reste à faire**
- Essai à la main avec le vrai modèle : mail réel dans une fiche Contact puis Projet, puis le tableau `ctrl-alt-g`.

## 2026-12-18 — Publication de la version 0.6.2

**Fait**
- Version 0.6.2 : IA dans le cahier, réécrire la note (étape 43) et rédiger une fiche d'après un texte collé
  (étape 44), avec validation.

## 2026-12-19 — Correctif : garde-fou de la rédaction de fiche

- Correctif : le garde-fou du mode Rédaction (`AiNoteWriter::check`) prenait pour un numéro de
  téléphone deux dates à la suite (« 2026-12-05 2026-12-12 ») ou une date et une heure à points
  (« 05.12.2026 14.30 »), et lisait deux numéros à la suite comme un seul : fiche correcte refusée
  (« numéro perdu »). Le motif borne désormais les chiffres (« 0 » et 8 à 10 chiffres, « + » et 9 à 15 en tout),
  ne commence pas au milieu d'une date et ne déborde pas sur un nombre collé par un point ou un tiret.
  Une adresse mail perdue n'est plus retrouvée dans une autre qui la contient (« jo@ » dans « bijo@ ») :
  comparaison d'adresses entières. Tests : `tst_ainotewriter::gardeFouRedaction` (5 nouveaux cas).

## 2026-12-19 — Étape 45 : listes de tâches

**Fait**
- Une seule liste par cahier, `Tâches.todo` à sa racine (JSON `{"type": "inkwell-todo", "version": 1,
  "tasks": [...]}`, tâche : `id`, `text`, `done`, `created`, `doneAt`), créée à l'ouverture du cahier si elle
  manque (`NotebookSpace::ensureTodo`), montrée comme une page sur le modèle des dessins.
- `TodoList` (modèle pur, annulation par instantanés), `TodoPage` (champ, listes à faire et faites),
  `TodoTab` (page posée sur l'`EditorTab`, même mécanique que `DrawingTab` : enregistrement auto, conflits,
  copies de secours, session, renommage passent par l'éditeur caché).
- Commande `notebook:todo` (`ctrl-alt-k`) : ouvre la liste, la refait si elle a été supprimée ; recherche sans
  les `.todo`.
- Commandes de la fenêtre routées vers la page (`runDrawingCommand`) : annuler/rétablir, copier/couper/coller
  (une tâche par ligne), tout sélectionner, déplacer, supprimer la ligne, échap ; dans un champ, celles du champ.
- Page refaite après un premier essai jugé pas beau : titre « Tâches » et décompte, champ détaché du fond,
  une seule zone qui défile (listes à hauteur de leur contenu, faites juste dessous), lignes de 40 px dessinées
  par `TodoDelegate` (rond, filet, date « créée hier, 17:40 » / « faite 12 déc. », dates complètes en
  bulle) ; crayon et corbeille au survol, demandés pour rendre modifier et supprimer visibles.
- `TodoList::created`, `TodoList::doneAt`.
- Recherche demandée « par le texte uniquement » : champ « Rechercher » dans l'en-tête, `ctrl-f` y va
  (`NotebookSpace::focusTableFilter`) ; `TodoList::matches` (tous les mots, sans casse ni accents) ; lignes
  cachées, décompte « n tâche(s) trouvée(s) », faites trouvées montrées même repliées ; échap efface.
- Champ de recherche refait (jugé pas beau) : loupe dessinée, même hauteur et même fond que le champ d'ajout,
  à droite du titre ; décompte sous le titre. Pas de filet sous la dernière ligne affichée.
- Tag demandé « juste avant le texte, 6 caractères max » : champ `tag` (6 au plus, sans espaces) devant le
  champ d'ajout, vidé avec lui ; clé `"tag"` de la tâche, absente plutôt que vide ; `TodoList::tag`,
  `setTag`, `cleanTag` (coupe un tag trop long écrit à la main). Pastille colorée devant le texte (couleurs
  vives du terminal du thème, choisies par le tag) ; textes alignés sur la plus large pastille de la liste.
  Changement par clic sur la pastille ou clic droit (dialogue). La recherche ne regarde pas le tag.
- Tab ne passait pas du tag au texte : la page est enfant de l'éditeur, et `QsciScintillaBase::focusNextPrevChild`
  refuse (tab sert au texte). `TodoPage::focusNextPrevChild` fait le tour elle-même : tag, texte, listes
  affichées, recherche (shift-tab à l'envers).
- Tests : `tst_todolist`, `tst_todotab` (dont dates et clics sur le rond, le crayon, la corbeille).

**Choix**
- `ctrl-alt-k` et pas `ctrl-alt-t` (terminal de Xfce) ni `ctrl-alt-l` (verrouillage).
- Une seule liste, voulue par l'utilisateur : pas de « nouvelle liste », nom fixe non traduit. Un autre `.todo`
  posé à la main s'affiche quand même comme une liste.
- Tâches faites rangées après les tâches à faire dans le fichier même : l'ordre du JSON est celui de la page.
- La page accepte toute touche qu'un enfant laisse passer : `QLineEdit` laisse remonter Entrée, qui
  s'écrivait dans le JSON caché (trouvé par le test).

**Reste à faire**
- Essai à la main (créer, glisser, fermer et rouvrir).
- Plus tard si besoin : échéances et priorités, sous-tâches, liens `[[note]]` dans une tâche.
- Modifier une tâche modifie aussi son tag (demande) : `TodoEditor`, tag et texte côte à côte sur la ligne,
  à leur place ; tab de l'un à l'autre (`focusNextPrevChild`), entrée valide, échap annule (y compris par la
  commande `editor:consolidate-selections`), focus parti ailleurs valide. `TodoDelegate` laisse de côté son
  filtre habituel pour cet éditeur (il fermait au premier tab) et n'écrit pas dans le modèle : `taskEdited`
  → `TodoList::update`, texte et tag en une seule annulation.
- Dates simplifiées (demande) : jour seul, sans heure ni « créée » / « faite » devant, pour laisser la place au
  texte, au format JJ/MM/AAAA (« 12/12/2026 », demandé) ; tâche faite : début et fin (« 02/12/2026 → 12/12/2026 ») ; détail dans la bulle. Écrites aussi sans l'heure dans le
  fichier (`2026-12-19`) ; `TodoList::created` / `doneAt` rendent un `QDate` et lisent encore les dates avec
  heure des premières listes.

## 2026-12-19 — Étape 46 : filtres de la liste de tâches

**Fait**
- `TodoList::Filter` (texte, tag, période), `accepts`, `overlaps`, `tags`, `hasUntagged`.
- `TodoFilterBar` sous le champ d'ajout : une pastille par tag présent (couleur du tag) et « sans tag »,
  bouton de période (panneau « Du … au … » à `QDateEdit` avec calendrier, valeur spéciale « — » pour une
  borne vide, raccourcis), « Effacer les filtres » quand un filtre ou la recherche est actif.
- Page : lignes cachées hors filtre, décompte « n tâche(s) trouvée(s) », faites trouvées montrées.
- Tests : `tst_todolist::periode`, `tst_todolist::filtres`, `tst_todotab::filtresTagEtDates`.

**Choix (avec l'utilisateur)**
- Un seul tag à la fois ; la recherche texte ne regarde toujours pas le tag.
- Période = tâches en cours pendant celle-ci (création → fin, ou → aujourd'hui), bornes comprises ; une
  borne vide ne limite pas ; bornes à l'envers remises dans l'ordre.
- Un tag allumé qui disparaît de la liste éteint son filtre.

**Reste à faire**
- Essai à la main du panneau de période (calendrier ouvert depuis le menu).
- Raccourcis de période revus (demande) : Cette semaine (lundi → dimanche), Ce mois, Cette année, Toutes ;
  « Aujourd'hui » et « 7 derniers jours » retirés. `TodoFilterBar::preset`.
- Avant publication : la page de tâches prenait la police de code et le rôle de fond de l'éditeur sur lequel
  elle est posée (fond plus clair autour des listes) ; vu sur la capture de la vraie fenêtre. Police et
  rôle de fond de l'interface posés explicitement ; test dans `tst_todotab::ouvreSansReecrire`.

## 2026-12-19 — Publication de la version 0.7.0

**Fait**
- Version 0.7.0 : liste de tâches du cahier (étape 45) et ses filtres (étape 46), correctif du garde-fou de la
  rédaction de fiche. Scène de capture `ntaches` (liste d'exemple `tests/captures/demo/cahier/Tâches.todo`),
  section « Suivre ses tâches » de la page de présentation.

## 2026-12-19 — Publication de la version 0.7.1

**Fait**
- Le workflow de la 0.7.0 a échoué sur `tst_notelinks::completion` : la complétion de `![[` proposait
  `Tâches.todo`, que le cahier crée désormais toujours. En locale UTF-8, `plan.excalidraw` restait premier,
  donc l'échec ne se voyait pas en local ; le conteneur de la CI tourne en locale C, où le tri met « T »
  avant « p ». La liste de tâches est exclue de la complétion des liens ; le test le vérifie. Toute la
  suite repasse aussi en `LANG=C`. Tag v0.7.0 laissé tel quel, correctif publié en 0.7.1.

**Reste à faire**
- Faire tourner `scripts/valider.sh` en locale C aussi, pour attraper ce genre d'écart avant la CI.

## 2026-12-23 — Étapes 47 à 49 : barre des applis, transferts, mail (branche `applis`)

**Fait**
- Barre d'icônes à gauche (code, cahier, transferts, mail) et base commune des applis (`AppSpace`).
- Transferts SFTP, FTP, FTPS : deux volets, file, édition d'un fichier distant.
- Mail : une boîte, IMAP pour lire, SMTP pour envoyer. Écrit à neuf, sans reprendre l'essai de l'étape 21.
- `curl` devient un outil recommandé (`.deb`, `ik --doctor`, CI), comme `git` et `gpg` ; aucune bibliothèque en plus.

**Choix (avec l'utilisateur)**
- Une seule fenêtre avec une barre, plutôt que des programmes séparés.
- Une couleur par appli (demande) : thèmes `transferts` et `mail`, clés `transferTheme` et `mail.theme`.
- Mots de passe en clair dans config.json pour commencer ; fichier remis en 600, avertissement s'il est lisible par d'autres.

**Trouvé en route**
- Une appli affichée désactive les commandes de l'éditeur : un raccourci Qt désactivé laisse sa touche au champ.
- `curl` ne lit pas l'accueil SFTP par `pwd` (il rend le chemin de l'URL) : c'est `%{ftp_entry_path}`.
- File IMAP : la suite d'une commande (FETCH après SELECT) passe avant celles qui attendent, mais jamais avant
  celle en cours. Le test de suppression sans MOVE l'a montré.

**Reste à faire**
- Essais à la main avec de vrais comptes ; `/audit-securite` sur `src/mail` et `src/transfer`.
- Captures de la page de présentation à refaire à la prochaine version : la barre change toutes les fenêtres.
- Limites : une connexion par fichier transféré ; brouillon perdu si ik plante ; Outlook.com exige OAuth, non géré.

## 2026-12-23 — Étape 50 : couleur des applis (branche `applis`)

**Fait**
- Dans la barre d'état du cahier, des transferts et du mail, à la place du thème du code (demande) : `AppColorIndicator`,
  nom de la couleur ; clic ou commande `app:color` : `AppColorMenu` (couleurs
  proposées, « Autre couleur… », couleur d'origine). Écrit dans config.json par `Config::writeAppColor`.
- `AppColor` tire toutes les nuances d'une couleur ; le test essaie 216 couleurs et vérifie les contrastes.

**Choix**
- Thèmes de code intacts (demande) : `ThemeCatalog` ne change pas, `theme` refuse une couleur, la barre d'état du code montre toujours son thème.
- Mêmes clés de config.json qu'avant : elles acceptent `"#rrggbb"` en plus d'un identifiant de thème.
- Mail : section entière ajoutée avant d'écrire la couleur, sinon « Mon compte… » ouvrirait une section sans ses champs.

**Reste à faire**
- Essai à la main des couleurs sur le vrai écran.

## 2026-12-23 — Audit du code : onze correctifs (branche `applis`)

**Fait**
- Correctif : disque plein, « Tout remplacer » dans un dossier tronquait les fichiers, et une copie de secours tronquée
  remplaçait la bonne. `QSaveFile::write` peut n'écrire qu'une partie sans erreur : la taille écrite est comparée partout.
- Correctif : « Effacer les terminés » pendant un transfert perdait celui en cours et pouvait vider un fichier d'ici.
- Correctif : renvoi d'un fichier distant raté sans message ni question en quittant ; enregistré en quittant, son envoi
  était coupé (les onglets sont maintenant demandés avant les applis).
- Correctif : changer de serveur pendant la connexion menait au premier ; fichier distant refermé puis rouvert : relu.
- Correctif : recherche dans un fichier minifié, une copie de la ligne par occurrence (572 Mo pour 1000 occurrences).
- Correctif : mail, pièces jointes d'Apple Mail invisibles, dates « (CET) » et adresses « a@b (Nom) » mal lues.
- Correctif : `FuzzyPopup` appelée pendant sa destruction (vu par UBSan dans `tst_branchselector`).
- `tests/DiskFull.h` simule un disque plein (RLIMIT_FSIZE).

**Reste à faire**

## 2026-12-23 — Trois lenteurs corrigées (branche `applis`)

**Fait**
- `EditorTab::setProblems` ne compte plus les caractères au-delà de la ligne : une étendue vide parcourait tout le document.
- `TransferQueue` : dossier ajouté d'un coup, un seul signal pour tout arrêter ou réessayer, nombres par état tenus à jour.
- `TodoList` : collage et réordonnancement par identifiant ; annuler partage les tâches au lieu d'en garder le JSON.

## 2026-12-23 — Base commune des pages du cahier (branche `applis`)

**Fait**
- `PageTab` : accord entre une page et le texte de son onglet, jusqu'ici en double dans `DrawingTab` et `TodoTab`, qui ne
  gardent que lire, écrire et commandes. `NotebookSpace::updatePage` remplace `updateDrawing` et `updateTodo`.
- Une liste de tâches illisible à l'ouverture est maintenant annoncée, comme un dessin.
- Transferts : message quand la file est pleine (100 000), au lieu d'ignorer le reste sans rien dire.

## 2026-12-23 — `MainWindow` allégée de ses pages de droite (branche `applis`)

**Fait**
- `SidePages` : une page visible à la fois, largeur, focus rendu ; commun à la fenêtre et au cahier.
- `GitPages`, `TerminalPage`, `MarkdownPreview`, `AiActions` (`src/app`) : chaque page de droite avec ses commandes, sorties
  de `MainWindow`. Celle-ci ne garde que le branchement. Comportement inchangé.
- Barre d'état : version d'Inkwell à droite, dans tous les espaces ; tirée de `CMakeLists.txt`, donc à jour à chaque release.

## 2026-12-23 — Cahier, `Config` et `curl` découpés (branche `applis`)

**Fait**
- `NotebookHost` : dossier, verrou, ouverture, export et import du cahier, sortis de `MainWindow`.
- `NoteRewriter` et `NoteAiPage` : liens et propriétés, réécriture par l'IA, sortis de `NotebookSpace`.
- `ConfigTemplate` et `JsonText` sortis de `Config` ; `CurlCommand` dans `src/net`, commun aux transferts et au mail.
- Correctif : plantage possible en fermant la fenêtre pendant une requête à l'IA (`~MainWindow` coupe les signaux de ses
  enfants).
- Correctif : l'aperçu se rouvrait à côté de la réécriture par l'IA lancée depuis les résultats de recherche.
- Tests sous ASan et UBSan pour le cahier : aucune alerte.
- Captures de la présentation refaites.

## 2026-12-23 — Publication de la version 0.8.0

**Fait**
- Branche `applis` fusionnée dans `main` : barre des applis, transferts, mail, couleurs, audit et découpage du code.
- Page de présentation : transferts, mail, barre des applis.

**Reste à faire**
- Essais à la main avec de vrais serveurs et une vraie boîte ; `/audit-securite` sur `src/mail` et `src/transfer`.

## 2026-12-23 — Audit de sécurité des transferts et du mail

**Fait**
- Audit : ni exécution de commande, ni écriture hors du dossier choisi. Sept points corrigés, avec un test par piège.
- Mail : `HtmlCleaner` borne l'imbrication du HTML (150 Ko figeaient la fenêtre 19 s) ; en-têtes, objet, noms et texte
  bornés, suite d'un message trop long annoncée ; caractères qui inversent le sens d'écriture retirés des noms et objets.
- IMAP : dossiers, messages et octets par commande bornés ; tampon de réception limité ; analyse en temps linéaire.
- Transferts : réception arrêtée si le serveur envoie bien plus qu'annoncé ; lignes de liste géantes ignorées ; noms qui
  s'afficheraient à l'envers refusés.

**Reste à faire**
- Non vérifié en vrai, faute de serveur SSH sur la machine : refus d'un serveur SFTP inconnu ou dont la clé a changé, et
  arrêt d'une réception sans fin en SFTP (vérifié en FTP).

## 2026-12-23 — Publication de la version 0.8.1

**Fait**
- Correctifs de l'audit de sécurité des transferts et du mail.

## 2026-12-24 — Mail et transferts retirés, agents opencode (étapes 51 et 52)

**Fait**
- `src/mail`, `src/transfer`, `src/net` retirés, avec leurs réglages, thèmes, commandes et tests ; `curl` n'est plus demandé.
- Appli « Agents » (`src/opencode`, ctrl-shift-a) : fichiers d'opencode, texte, exécution dans un ou plusieurs dossiers.
- `TerminalPanel` commun au code et aux agents : même panneau, mêmes réglages, couleur de l'appli.
- Correctif : un shell tué par un signal laissait son terminal affiché comme vivant (QTermWidget ne dit rien dans ce cas).

**Décisions**
- Mail et transferts sortaient du rôle d'un éditeur. Les anciennes sections de config.json sont ignorées, pas effacées.
- Pas d'aperçu, de formulaire ni de discussion maison : le fichier, et opencode dans un terminal.
- `--standalone` pour chaque agent : le serveur partagé d'opencode continue après la fermeture du terminal.

**Reste à faire**
- Essai à la main avec un vrai modèle, chef et sous-agents compris.

## 2026-12-24 — Chasse aux bugs dans l'appli « Agents »

**Fait**
- Correctif : annuler la fermeture à cause d'un agent en cours coupait les copies de secours du cahier.
- Correctif : renommer ou jeter un agent en lien symbolique touchait sa cible.
- Correctif : un agent valable partout n'est plus lancé dans un dossier qui a le sien du même nom, qu'opencode préfère.
- Correctif : règles relues avant chaque lancement et quand le fichier ouvert change sur le disque.
- Correctif : « Ouvrir » un dossier sans Git ne fait plus surgir la page des changements d'un projet ouvert ensuite.
- Correctif : renommer un agent sans taper « .md » le faisait disparaître de la liste.
- Correctif : description sur plusieurs lignes (« > », « | ») ; `ik --doctor` suit `opencode.program`.
- Vérifié avec le vrai opencode : arrêter un agent arrête aussi la commande shell qu'il a lancée.
- ASan et UBSan sur les tests des agents, du terminal et de la barre : aucune alerte.

## 2026-12-24 — Publication de la version 0.9.0

**Fait**
- Appli « Agents » à la place du mail et des transferts, et corrections de la chasse aux bugs.

**Reste à faire**
- Essai à la main avec opencode et un vrai modèle, chef et sous-agents compris.

## 2026-12-24 — Publication de la version 0.9.1

**Fait**
- La 0.9.0 n'a jamais été publiée : sur GitHub, un test mettait un fichier à la corbeille, absente du conteneur, et attendait
  la fermeture du message d'erreur. Le test ne touche plus à la corbeille. Même contenu que la 0.9.0.

**Décisions**
- Un test qui passe par `MainWindow` ne doit rien faire qui puisse échouer selon la machine : ses erreurs sont modales.

## 2026-12-24 — Compatibilité avec QTermWidget 2.5 (Debian testing)

**Fait**
- Correctif : la réponse d'un agent disparaissait dès qu'il avait fini (QTermWidget ferme son affichage à la fin du
  programme) ; elle reste maintenant à l'écran, qu'il réussisse, échoue ou soit arrêté.
- Correctif : avec QTermWidget 2.5 (Debian testing), arrêter un agent ou perdre brutalement un shell ouvrait une boîte de
  dialogue. `TerminalPanel` suit maintenant lui-même la fin des programmes (`setAutoClose(false)`).
- Vérifié contre la 2.1 (Debian 13) et la 2.5, compilée à part avec le Qt de Debian 13.
- Workflows : `actions/checkout@v7` et `softprops/action-gh-release@v3` (Node.js 24).

## 2026-12-24 — Publication de la version 0.9.2

**Fait**
- Réponse d'un agent gardée à l'écran, et compatibilité avec QTermWidget 2.5.

**Reste à faire**
- Consigne d'un agent : QTermWidget y remplace les variables connues (`$HOME`…) par leur valeur ; lu dans son code, à
  confirmer par un test.
- Essai à la main d'un chef et de ses sous-agents avec un vrai modèle.

## 2026-12-24 — Page de présentation refaite

**Fait**
- Une vraie présentation avant le mode d'emploi : ouverture avec la commande d'installation, puis une bande par appli
  (code, cahier, agents) à la couleur de son thème, puis installation, réglages et raccourcis.
- Captures recadrées sur le détail décrit, sans nouvelle image ; le choix du thème ne change plus que la capture du haut.
- `scripts/presentation.py` : version, nombre de thèmes et de commandes, police Virgil, espaces insécables.
- Référence des agents : réglages, règles et deux agents et deux chefs à copier avec leurs réglages, consignes, commande et skill (`docs/presentation/opencode/`), relus par
  `tst_agents` et montrés dans la capture (`scripts/captures.sh` les reprend). Format vérifié dans la documentation d'opencode 2.
- Raccourcis essentiels en tête de chaque appli.

**Reste à faire**
- Lancer les quatre exemples avec opencode et un vrai modèle : seule leur lecture par Inkwell est testée.

## 2026-12-24 — Encre, thème par défaut du code

**Fait**
- `ThemeCatalog::defaultId()` = `encre`, au lieu de `dracula` : config neuve, clé absente ou nom inconnu. Une config qui
  nomme déjà son thème ne change pas.

## 2026-12-24 — Dépôt public et site

**Fait**
- Historique relu avant l'ouverture : ni secret, ni donnée personnelle, auteurs et tags à l'adresse masquée.
- Dépôt public ; détection de secrets avec blocage au push, signalement privé des failles (`SECURITY.md`), `main`
  protégée contre le push forcé et la suppression. Branche `applis`, déjà dans `main`, supprimée de GitHub.
- Site <https://notpeje.github.io/inkwell/> : la page de présentation, mise en ligne par `.github/workflows/pages.yml`.
- Page : boutons « Télécharger » (dernière Release) et « Code source », description et image d'aperçu du lien partagé.

**Décisions**
- Seule la page est publiée, pas tout `docs/` : le journal et la feuille de route n'ont rien à faire sur le site.
- « Télécharger » mène à la dernière Release et non au fichier `.deb`, absent le temps que GitHub le construise.

## 2026-12-25 — Étape 53, plusieurs langues

**Fait**
- Anglais, espagnol, allemand et italien, en plus du français : interface, config.json commenté, modèles du cahier,
  `ik --doctor`, entrée du menu, page de présentation avec ses 13 captures et ses exemples d'agents, README.
- Langue du système, ou `"language"` dans `config.json`, prise au lancement.
- Un cahier commencé dans une langue s'ouvre dans une autre (`NotebookNames`).
- `tst_language` et `presentation.py --verifier` (dans `ctest`) refusent un texte sans traduction.

**Décisions**
- Le français reste la langue du code et la source des traductions ; le reste de `docs/` n'est pas traduit.
- Sans `qt6-l10n-tools`, la compilation réussit en français seulement ; la CI et le paquet l'exigent.

**Reste à faire**
- Faire relire chaque langue par une personne dont c'est la langue maternelle.
- `sudo apt install qt6-l10n-tools qt6-translations-l10n` sur la machine de développement.

## 2026-12-25 — Méthode de travail

**Fait**
- Skill `/methode` : cadrer (spec d'une page), coder, relire, une branche par étape ; agent `relecteur`.
- `docs/IDEES.md` et `docs/specs/`. Étape 54 : gel des fonctions jusqu'à la 1.0, essais réels regroupés.
- Hook `Stop` : une relance par tour si les sources ne sont pas validées.
- `scripts/empreinte.sh` : tri indépendant de la langue ; l'empreinte changeait hors de `fr_FR`. Elle couvre aussi `translations/`.
- `/audit-securite` : modèle de menace complété (IA, agents, import du cahier).
- CI à chaque push d'une branche (`verification.yml`), premier passage vert.
- Mod `etat-inkwell` (panneau d'état) retiré : plus utilisé, `/methode` fait le point.

**Reste à faire**
- Essayer un cycle complet de `/methode` (cadrer, coder, relire).

## 2026-12-25 — Publication de la version 0.10.0

**Fait**
- Cinq langues, thème Encre par défaut, dépôt public et site.
- Page de présentation : option `language` ajoutée aux réglages. Les 65 captures sont refaites : seul le numéro de version,
  plus large, change dans la barre d'état.

**Reste à faire**
- Faire relire chaque langue par une personne dont c'est la langue maternelle.
- Étape 54.

## 2026-12-26 — Étape 55, deux colonnes

**Fait**
- `EditorColumns` : une ou deux colonnes d'onglets, colonne active, « Ouvrir à droite » / « Ouvrir à gauche » dans
  l'arborescence, `ctrl-k ctrl-left` / `ctrl-k ctrl-right`. Un onglet déplacé garde modifications, curseur et historique.
- Recherche, linter, marge Git, sauvegardes, disque et renommages valent pour les deux colonnes ; session à deux colonnes,
  ancien `sessions.json` relu.
- `tst_editorcolumns` ; page de présentation et README à jour dans les cinq langues.

**Décisions**
- Les classes communes reçoivent un `EditorColumns` au lieu d'un `EditorTabs` ; cahier et agents gardent une seule colonne.
- Seconde colonne créée au premier usage. Celle de gauche vidée, l'autre prend sa place : il y a toujours une gauche.
- Terminal en bas, prévu par la spec : codé, puis retiré à la demande de l'utilisateur. Il reste une page de droite.

**Problème trouvé**
- Quitter un onglet pendant son analyse : le linter ne la refaisait pas au retour. Corrigé.

**Relecture**
- La molette sur l'autre colonne y déplaçait le curseur, donc la frappe et ctrl-s : les éditeurs ne prennent plus le
  curseur à la molette. Corrigé, testé.
- Fichier de l'aperçu Markdown fermé dans la colonne inactive : l'aperçu restait ouvert. Corrigé, testé.
- `tst_editorcolumns` : une assertion ne pouvait pas échouer, `colonneVide` dépendait d'un test voisin. Corrigés.

**Essais en main**
- Validés par l'utilisateur.
- La clé `effort` de l'en-tête d'un agent est bien reconnue (documentation de Claude Code) ; seule
  `CLAUDE_CODE_EFFORT_LEVEL`, absente ici, ou un effort donné au lancement passeraient devant.

**Reste à faire**
- Étape 54.

## 2026-12-26 — Étape 56, trois thèmes reposants

**Fait**
- Minuit, Chocolat et Sous-bois au catalogue (20 thèmes). Ils deviennent les couleurs d'origine du code, du cahier et
  des agents ; Encre, Cahier et Agents restent proposés.
- `tst_config` : couleurs d'origine sans réglage et dans le fichier généré, anciennes valeurs écrites gardées.
- Présentation, captures et README à jour dans les cinq langues.

**Décisions**
- Une valeur écrite dans `config.json` n'est pas convertie. Le fichier généré par une version antérieure contient déjà
  `encre`, `cahier` et `agents` : ces utilisateurs gardent leurs couleurs tant qu'ils n'en changent pas.
- `pages.yml` prenait `code-encre.png` pour l'aperçu du site : il prend `code-minuit.png`.
- À la relecture : la couleur « Chocolat » du menu des applis (`#40291b`) devient le thème `chocolat`, sinon deux bruns
  différents portaient le même nom. Un `#40291b` déjà écrit est gardé, affiché sous son code.

**Reste à faire**
- Changement de défaut à citer dans le CHANGELOG à la prochaine version.
- Étape 54.

## 2026-12-26 — Publication de la version 0.11.0

**Fait**
- Deux colonnes (étape 55) et trois thèmes reposants, couleurs de départ changées (étape 56).
- Les 65 captures sont refaites : numéro de version de la barre d'état et, dans les quatre traductions, nom de la
  couleur du cahier, traduit depuis que « Chocolat » est le thème.

**Reste à faire**
- Faire relire chaque langue par une personne dont c'est la langue maternelle.
- Étape 54.

## 2026-12-27 — Curseur perdu à la fermeture d'un onglet

- Correctif : fermer l'onglet où l'on tape (`ctrl-w` ou la croix) rend le curseur à celui qui s'affiche ; il fallait
  cliquer dedans pour écrire. Fermer un onglet de l'autre colonne ne prend toujours pas le curseur.

## 2026-12-27 — Publication de la version 0.11.1

**Fait**
- Un correctif : le curseur revient à l'onglet affiché quand on ferme celui où l'on tape.
- Les 65 captures sont refaites pour le numéro de version de la barre d'état.
- Page de présentation : le violet vif (`#b896fb`) devient une lavande plus douce (`#aa9fca`), au choix de l'utilisateur.

**Reste à faire**
- Faire relire chaque langue par une personne dont c'est la langue maternelle.
- Étape 54.

## 2026-12-27 — Étape 57, lancer un agent depuis le code

**Fait**
- Page « Agent » à droite des éditeurs (`alt-shift-a`) : agents du projet, règles, consigne, lancer, arrêter, terminal.
- Exécutions communes au code et à l'appli Agents (`AgentHost`, `AgentTerminals`) : même terminal, sortie comprise. La question
  à la fermeture, le message de fin et la pastille de l'appli valent aussi quand l'appli n'a jamais été ouverte.
- Terminal en `ctrl-shift-t` seul, `alt-shift-c` retiré ; raccourcis des pages de droite utilisables depuis les deux terminaux.
- `tst_agentpage` ; `tst_agents` et `tst_terminalpanel` étendus. README à jour dans les cinq langues.

**Décisions**
- Consigne vide : la consigne par défaut de l'appli, qu'opencode exige.
- Un agent choisi à la main reste choisi jusqu'au prochain lancement dans le projet, d'ici ou de l'appli.
- L'état Git est relu aussi pendant qu'un agent écrit, comme pour le terminal.

**Problème trouvé**
- Un raccourci retiré écrivait son caractère dans le fichier (`alt-shift-c` : « C »). `EditorTab` ignore maintenant une
  touche imprimable avec ctrl ou alt seul, sans commande derrière.

**Relecture**
- Relancer dans l'appli le même agent que la dernière fois ne le présélectionnait pas dans la page. Corrigé, testé.

**Essai en main**
- Validé par l'utilisateur. Retouche demandée : `ctrl-shift-a` bascule entre les agents et le code, comme `ctrl-shift-n`
  pour le cahier. Le bouton de la barre des applis ne bascule pas.

**Reste à faire**
- Page de présentation : elle ne parle pas encore de la page « Agent ».
- Étape 54.

## 2026-12-27 — Correctif : raccourcis dans le README et la page de présentation
**Fait**
- Deux tableaux en tête des raccourcis, dans les cinq langues : changer d'appli (`ctrl-shift-i`, `ctrl-shift-n`,
  `ctrl-shift-a`) et panneau de droite dans le code. Leurs lignes quittent « Affichage » et « Cahier ». Aucun code touché.
- Page de présentation : groupes « Panneau de droite » et « Changer d'appli » dans la feuille du code, traduits.

## 2026-12-27 — Correctif : page « Agent », trois bugs de l'étape 57
**Fait**
- Correctif : ouvrir la page pour la première fois rétrécissait un terminal venu de l'appli et coupait ses lignes.
- Correctif : un agent en cours dont le fichier a disparu (autre branche Git) reste visible et arrêtable dans la page, sans
  pouvoir être relancé.
- Correctif : un agent renommé puis relancé gardait son ancien nom dans les messages.
- Même correctif dans l'appli Agents, y compris pour un agent désactivé ou devenu sous-agent pendant qu'il travaille.
- `tst_agentpage` : un test par bug, et la largeur dans l'autre sens.

## 2026-12-27 — Publication de la version 0.12.0

**Fait**
- Page « Agent » du code (étape 57), ses correctifs, et les raccourcis revus.
- Page de présentation : section « Depuis le code » et sa capture (`agent-code`, nouvelle scène), dans les cinq langues.
- Les 70 captures sont refaites pour le numéro de version de la barre d'état.

**Reste à faire**
- Faire relire chaque langue par une personne dont c'est la langue maternelle.
- Étape 54.

## 2027-01-01 — Correctif : skills remis d'accord avec la façon de travailler

**Fait**
- `/methode` : `git fetch` et branche partie de `origin/main` avant chaque étape ou correctif ; Claude fusionne
  après le verdict de l'utilisateur, en rattrapant `origin/main` d'abord.
- Rapports de `/chasse-bugs`, `/audit-securite` et `/torture` en fiches courtes, lisibles sur téléphone.
- Machine modeste : une compilation à la fois, `build-asan` gardé ; la référence de `/torture` ne vaut que pour une
  machine comparable.
- `ARCHITECTURE.md` et `CONFIG.md` : y chercher, ne plus les lire en entier.
- `/chasse-bugs` : points de contrôle pour le terminal, les agents, le cahier, le dessin, le lint et l'IA.
- `scripts/regles.sh`, lancé par `valider.sh` : mots-clés Qt et sources absentes de `inkwell_core`.

**Reste à faire**
- Étape « agents » à cadrer : codeur et relecteur enchaînés, chasseurs, auditeurs et traducteurs.

## 2027-01-01 — Étape 58 : agents pour coder, relire, chercher et traduire

**Fait**
- `.claude/agents/` : `codeur` (Opus, seul à écrire du code et à compiler), `relecteur`, `chasseur` et
  `auditeur` (Opus, lecture seule, effort élevé pour l'auditeur), `traducteur` (Sonnet, écriture sans Bash).
- `/methode coder` enchaîne codeur puis relecteur, deux allers-retours au plus ; `/methode relire` ne garde
  que l'essai en main et la fusion. Un seul `/clear`, après le cadrage.
- `/chasse-bugs` et `/audit-securite` : un agent par domaine ou surface en parallèle, Claude prouve ensuite ;
  `/release` : un traducteur par langue, son travail refusé s'il touche un autre fichier que les siens.
- `scripts/regles.sh` vérifie l'en-tête des agents et leurs outils. Essai à la main sur des copies : un
  `codeur` sans `model`, un `chasseur` et un `relecteur` avec `Bash` ou `*`, un `traducteur` avec `Bash`
  sont refusés ; les vrais agents passent.
- Essai réel : trois traductions italiennes vidées exprès, le `traducteur` les a retrouvées mot pour mot
  et n'a touché que son fichier. Un `chasseur` sur `src/lint` a rendu quatre soupçons, tous confirmés à la
  lecture du code (ci-dessous). Le vrai `chasseur`, sur `src/config`, en a rendu un, confirmé lui aussi.
- Le `relecteur` a relu l'étape elle-même : trois écarts réels, corrigés. `/release` gardait le travail des
  traducteurs avec un `git restore` qui aurait effacé celui de la release (copie et empreintes avant,
  maintenant) ; il n'avertissait pas du quota ; `/chasse-bugs` sans cible ne lançait pas ses chasseurs.
- Un agent ajouté en cours de session n'est pas lançable tout de suite ; il est apparu un moment plus tard.
  Le hook `Stop` ne joue pas pour un agent : c'est `valider.sh`, relancé par Claude, qui fait foi.

**Reste à faire**
- Vérifier que la clé `effort` de l'en-tête d'un agent est bien prise en compte.
- Étape 54.

## 2027-01-02 — Correctif : lint et config, défauts trouvés par les chasseurs

**Fait**
- Correctif : une analyse abandonnée pour dépassement de durée efface les anciens soulignés, comme les autres
  échecs (`tst_lint`, délai raccourci par le minuteur enfant réglé sur `Timeout`).
- Correctif : `.ZSH`, `.ZSHRC` et `.KSH` reconnus quelle que soit la casse, comme le fait LexerFactory.
- Correctif : un problème sur une ligne vide souligne son saut de ligne, le précédent seulement en fin de
  fichier, et `goToProblem` amène sur sa ligne, dans les deux sens (`tst_editortab`) ; hors du texte, le dernier caractère.
  Rien seulement si le document est vide.
- Correctif : un fichier déplacé (`filePathChanged`) est ré-analysé, depuis son nouveau dossier.
- Correctif : un entier de config hors des bornes d'un `int` (`1e10`, `-1e10`) est refusé avant d'être
  converti, plus de comportement indéfini (`tst_config` ; montré puis vérifié avec `-fsanitize=undefined`
  sur `Config.cpp` seul, lié au reste de `build/`).
- Premier vrai passage du `codeur` et du `relecteur`, deux allers-retours : la ligne vide soulignait la
  ligne d'avant, puis « problème précédent » restait bloqué sur un problème en fin de fichier.
- Correctif : `/methode` crée ses branches avec `git switch --no-track -c … origin/main`. Une branche qui
  suivait `origin/main` refusait `git branch -d` après la fusion, et la suite (le push) ne partait pas.
- La clé `effort` de l'en-tête d'un agent est bien reconnue (documentation de Claude Code) ; seule
  `CLAUDE_CODE_EFFORT_LEVEL`, absente ici, ou un effort donné au lancement passeraient devant.

**Reste à faire**
- Étape 54.
