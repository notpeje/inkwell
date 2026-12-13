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
