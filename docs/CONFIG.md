# Configuration d'Inkwell

Fichier : `~/.config/inkwell/config.json` (ou `$XDG_CONFIG_HOME/inkwell/config.json`).

Inkwell n'a **aucun écran de configuration** : tout se règle dans ce fichier (plus léger).

- Au premier lancement, le fichier est créé avec **toutes les options**, chacune précédée
  d'un commentaire qui donne ses valeurs possibles et son défaut.
- Pour l'éditer : `ik ~/.config/inkwell/config.json`. Chaque enregistrement dans Inkwell
  recharge la configuration aussitôt.
- JSON avec commentaires `//` et `/* */` (hors chaînes). Pas de virgule finale.
- JSON invalide : le fichier est ignoré, les réglages en place sont gardés (les défauts au
  démarrage) et l'erreur s'affiche dans la barre d'état.
- Clé de mauvais type ou hors bornes : valeur par défaut pour cette clé, avertissement dans
  la barre d'état. Les clés inconnues sont ignorées.
- Un fichier déjà créé n'est jamais réécrit : une option ajoutée par une version ultérieure
  n'y apparaît pas d'elle-même (la supprimer pour la régénérer).
- Ajouter une option = `EditorSettings`, `Config::apply`, `Config::defaultJson` (avec son
  commentaire), ce tableau, et la liste du test `fichierParDefautCompletEtCommente`.

## Format (sans les commentaires du fichier généré)

```json
{
  "theme": "dark",
  "editor": {
    "fontFamily": "",
    "fontSize": 11,
    "tabWidth": 4,
    "softTabs": true,
    "showLineNumbers": true,
    "highlightCurrentLine": true,
    "matchBraces": true,
    "folding": true,
    "indentGuides": true,
    "showWhitespace": false,
    "wordWrap": false
  },
  "keymap": {}
}
```

| Clé | Type | Défaut | Effet |
|---|---|---|---|
| `theme` | `"dark"` \| `"light"` | `"dark"` | thème de l'éditeur et de la fenêtre |
| `editor.fontFamily` | texte | `""` | police ; vide = police à chasse fixe du système |
| `editor.fontSize` | entier 6–72 | `11` | taille en points |
| `editor.tabWidth` | entier 1–16 | `4` | largeur d'une tabulation et d'un niveau d'indentation |
| `editor.softTabs` | booléen | `true` | la touche Tab insère des espaces |
| `editor.showLineNumbers` | booléen | `true` | marge des numéros de ligne |
| `editor.highlightCurrentLine` | booléen | `true` | fond de la ligne du curseur |
| `editor.matchBraces` | booléen | `true` | surligne l'accolade/parenthèse appariée |
| `editor.folding` | booléen | `true` | marge de pliage (fichiers avec coloration) |
| `editor.indentGuides` | booléen | `true` | guides verticaux d'indentation |
| `editor.showWhitespace` | booléen | `false` | affiche espaces et tabulations |
| `editor.wordWrap` | booléen | `false` | retour à la ligne automatique |
| `keymap` | objet | `{}` | surcharges de raccourcis (voir plus bas) |

## Langages reconnus

| Langage | Fichiers |
|---|---|
| Python | `.py .pyw .pyi`, `#!…python` |
| Java | `.java` |
| C / C++ | `.c` / `.cpp .cc .cxx .h .hh .hpp .hxx .ino` |
| Bash | `.sh .bash .zsh .ksh`, `.bashrc .profile .zshrc…`, `#!…sh/bash/zsh` |
| JavaScript | `.js .mjs .cjs`, `#!…node` |
| JSON | `.json .jsonc .geojson` |
| YAML | `.yml .yaml` |
| Markdown | `.md .markdown .mkd` |
| SQL | `.sql` |
| HTML / CSS / XML | `.html .htm .xhtml` / `.css` / `.xml .svg .xsd .xsl .ui .qrc` |
| TOML / INI | `.toml` / `.ini .cfg .conf .desktop .properties .service`, `.editorconfig .gitconfig` |
| CMake / Makefile | `CMakeLists.txt .cmake` / `Makefile makefile GNUmakefile` |

Autres fichiers : texte brut, sans coloration.

## Raccourcis (`keymap`)

Chaque commande a un identifiant stable et les raccourcis par défaut de Pulsar (keymap
Linux). La section `keymap` change ses raccourcis :

```json
"keymap": {
  "core:save": "f2",                          // remplace ctrl-s
  "core:redo": ["ctrl-shift-z", "alt-r"],     // plusieurs raccourcis
  "tree-view:toggle": "",                     // "" ou [] : aucun raccourci
  "pane:show-next-item": "ctrl-k ctrl-n"      // enchaînement de deux frappes
}
```

- Notation : modificateurs `ctrl`, `shift`, `alt` (`super`/`meta`), reliés par `-` à la
  touche : lettre, chiffre, ponctuation (`ctrl-/`, `ctrl-\`, `ctrl-]`), `f1`…`f35`, `up`,
  `down`, `left`, `right`, `home`, `end`, `pageup`, `pagedown`, `enter`, `escape`, `tab`,
  `space`, `backspace`, `delete`, `insert`. Touche moins : `ctrl--`. Majuscules indifférentes.
  Jusqu'à 4 frappes séparées par une espace.
- Une touche donnée à une commande est retirée des commandes qui l'avaient **par défaut**.
  Deux surcharges sur la même touche : la première dans l'ordre alphabétique des
  identifiants la garde, avertissement pour l'autre.
- Commande inconnue, touche illisible, valeur qui n'est ni texte ni liste de textes :
  surcharge ignorée (la commande garde ses défauts), avertissement dans la barre d'état.
- Retirer une surcharge du fichier et l'enregistrer rend le raccourci par défaut.
- Le fichier généré au premier lancement contient cette notation et la liste ci-dessous,
  en commentaires au-dessus de `keymap`.

### Commandes

| Identifiant | Défaut | Menu | Effet |
|---|---|---|---|
| `application:new-file` | `ctrl-n` | Fichier | nouvel onglet sans titre |
| `application:open-file` | `ctrl-o` | Fichier | ouvrir des fichiers |
| `application:open-folder` | `ctrl-shift-o` | Fichier | ouvrir un dossier comme projet |
| `core:save` | `ctrl-s` | Fichier | enregistrer |
| `core:save-as` | `ctrl-shift-s` | Fichier | enregistrer sous |
| `core:close` | `ctrl-w`, `ctrl-f4` | Fichier | fermer l'onglet |
| `application:quit` | `ctrl-q` | Fichier | quitter |
| `core:undo` | `ctrl-z` | Édition | annuler |
| `core:redo` | `ctrl-y`, `ctrl-shift-z` | Édition | rétablir |
| `core:cut` | `ctrl-x` | Édition | couper |
| `core:copy` | `ctrl-c` | Édition | copier |
| `core:paste` | `ctrl-v` | Édition | coller |
| `core:select-all` | `ctrl-a` | Édition | tout sélectionner |
| `editor:toggle-line-comments` | `ctrl-/` | Édition | commenter / décommenter les lignes (commentaire de bloc pour HTML, CSS, Markdown, XML) |
| `editor:move-line-up` | `ctrl-up`, `alt-up` | Édition | monter les lignes |
| `editor:move-line-down` | `ctrl-down`, `alt-down` | Édition | descendre les lignes |
| `editor:duplicate-lines` | `ctrl-shift-d` | Édition | dupliquer les lignes en dessous |
| `editor:delete-line` | `ctrl-shift-k` | Édition | supprimer les lignes |
| `editor:join-lines` | `ctrl-j` | Édition | joindre à la ligne suivante |
| `find-and-replace:select-next` | `ctrl-d` | Sélection | mot sous le curseur, puis occurrence suivante en plus |
| `find-and-replace:select-all` | `alt-f3`, `ctrl-shift-l` | Sélection | toutes les occurrences |
| `find-and-replace:select-skip` | `ctrl-k ctrl-d` | Sélection | passer l'occurrence (remplacée par la suivante) |
| `find-and-replace:select-undo` | `ctrl-u` | Sélection | retirer la dernière sélection ajoutée |
| `editor:add-selection-above` | `alt-shift-up`, `ctrl-alt-up` | Sélection | curseur en plus sur la ligne au-dessus |
| `editor:add-selection-below` | `alt-shift-down`, `ctrl-alt-down` | Sélection | curseur en plus sur la ligne en dessous |
| `editor:select-line` | `ctrl-l` | Sélection | sélectionner la ligne ; répété, descend |
| `editor:consolidate-selections` | `escape` | Sélection | une seule sélection (la première) |
| `tree-view:toggle` | `ctrl-\`, `ctrl-k ctrl-b` | Affichage | afficher/masquer l'arborescence |
| `pane:show-next-item` | `ctrl-pagedown` | Affichage | onglet suivant (ordre des onglets) |
| `pane:show-previous-item` | `ctrl-pageup` | Affichage | onglet précédent (ordre des onglets) |
| `pane:show-next-recently-used-item` | `ctrl-tab` | Affichage | onglet utilisé juste avant ; ctrl tenu, chaque tab remonte plus loin |
| `pane:show-previous-recently-used-item` | `ctrl-shift-tab` | Affichage | même parcours, en partant du plus ancien |

Les touches de la colonne « Défaut » sont celles de Pulsar sous Linux ; s'y ajoutent
`ctrl-shift-l`, `ctrl-alt-up/down` (Sublime, VS Code) et `alt-up/down` (VS Code), libres dans
Inkwell. ctrl-clic (hors config) ajoute un curseur, ou retire celui qui est sous la souris.
Une touche donnée à une commande est retirée des raccourcis internes de l'éditeur
(QScintilla) : ctrl-d ne duplique plus la ligne, ctrl-u ne met plus en minuscules, etc.

Ajouter une commande = `MainWindow::registerCommands`, son raccourci dans
`KeymapManager::defaultBindings`, sa place dans `MainWindow::menuLayout`, et ce tableau.
