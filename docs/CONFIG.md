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
| `keymap` | objet | `{}` | surcharges de raccourcis (étape 4) |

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

Liste des identifiants de commande : à compléter à l'étape 4.
