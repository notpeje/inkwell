# Étape 56 — Trois thèmes reposants, par défaut

État : validée le 2026-12-26

## But
Trois thèmes sombres peu fatigants : pas de blanc pur, couleurs peu saturées, commentaires quand même lisibles.
Ils deviennent les couleurs d'origine d'Inkwell, une par appli. Choisis par l'utilisateur sur captures.

## Ce qu'on fait
- Minuit (`minuit`), Chocolat (`chocolat`) et Sous-bois (`sous-bois`), avec les couleurs données plus bas,
  reprises telles quelles, dans `specs[]` de `src/editor/ThemeCatalog.cpp`, juste après `agents`, avant `dracula`.
- Couleurs d'origine :

  | Appli | Avant | Après | Où |
  |---|---|---|---|
  | Code | `encre` | `minuit` | `ThemeCatalog::defaultId()` |
  | Cahier | `cahier` | `chocolat` | `AppColor::original`, `NotebookSettings::theme`, thème initial de `NotebookSpace` |
  | Agents | `agents` | `sous-bois` | `AppColor::original` |

- Menu des couleurs d'une appli : « Chocolat » (`#40291b`) devient le thème `chocolat`, pour n'avoir qu'un seul
  Chocolat (décidé à la relecture).
- Tests et commentaires du code qui nomment les anciens défauts : à jour.
- `docs/CONFIG.md` (exemple, valeurs par défaut, tableau des thèmes), `docs/ARCHITECTURE.md`.
- « 17 thèmes » devient 20, et Minuit est cité, dans `README.md` et ses quatre traductions.
- Présentation, dans les cinq langues : bandes du code, du cahier et des agents aux nouvelles couleurs, Minuit en
  premier sous la capture du haut (à la place d'Encre), phrase « Au départ, le code est en… », captures refaites
  (`scripts/captures.sh`, scènes de `tests/captures/Scene.cpp`), puis `scripts/presentation.py`
  (jamais `docs/presentation.html` à la main).

## Ce qu'on ne fait pas
- Retirer ou modifier un thème existant : Encre, Cahier et Agents restent au catalogue.
- Convertir les `config.json` existants : une valeur écrite est un choix, on n'y touche pas.
- Changer la base des couleurs libres (`#rrggbb`) dans `AppColor::theme`, ni les couleurs proposées du menu
  (sauf « Chocolat », ci-dessus).
- Versions claires de ces trois thèmes.
- `docs/CHANGELOG.md` : rédigé par `/release`. Le changement de défaut devra y figurer.

## Cas limites
- `config.json` avec `"theme": "encre"` → reste en Encre.
- Clé absente, ou thème inconnu → Minuit, Chocolat ou Sous-bois selon l'appli.
- « Couleur d'origine » du menu d'une appli → Chocolat (cahier), Sous-bois (agents).

## C'est fini quand
- `tst_theme` : `ids.size()` vaut 20, `defaultId()` vaut `minuit`, les tests de lisibilité (tout le catalogue) passent.
- `tst_config` : sans réglage, `minuit`, `chocolat` et `sous-bois` ; `"theme": "encre"` écrit est gardé.
- `tst_appbar` : chaque appli prend sa couleur d'origine.
- Les trois thèmes sont dans le menu de la barre d'état et dans l'aide de `config.json`.
- `scripts/valider.sh` est vert.

## À essayer en main
- Démarrer avec un `config.json` neuf : code bleu, cahier brun, agents verts.
- Avec sa propre configuration : choisir Minuit dans la barre d'état, puis « Couleur d'origine » pour le cahier et
  les agents.
- Script Python avec un décorateur, fichier modifié sous Git, terminal ouvert.
- Sélection, recherche et parenthèses correspondantes : visibles sans agresser.
- Une heure de vrai travail le soir.

## Couleurs
Contraste du texte sur le fond : Minuit 11,4, Chocolat 10,2, Sous-bois 10,7. Commentaires : 4,4, 4,3 et 4,6.

```cpp
    {
        // Bleu nuit adouci, texte gris clair : pas de blanc pur.
        .id = "minuit", .name = "Minuit", .url = "",
        .dark = true,
        .background = 0x1b2130, .foreground = 0xd3dae3, .caret = 0x6a9fdc,
        .selection = 0x33415e, .currentLine = 0x222939, .marginForeground = 0x68728a,
        .braceMatch = 0x455578, .braceBad = 0xe06c75, .guides = 0x2c3448,
        .whitespace = 0x3c465c, .findMatch = 0xe5c07b,
        .windowBackground = 0x161b27, .panelBackground = 0x202738, .highlight = 0x35507a,
        .gitAdded = 0x98c379, .gitModified = 0xe5c07b, .gitConflict = 0xe06c75, .gitIgnored = 0x68728a,
        .comment = 0x7d8799, .keyword = 0xbd8bd0, .string = 0x98c379, .number = 0xd9a878,
        .operatorColor = 0x56b6c2, .preprocessor = 0xe5c07b, .definition = 0x6a9fdc, .error = 0xe06c75,
        .ansi = {0x2f343f, 0xe06c75, 0x98c379, 0xe5c07b, 0x6a9fdc, 0xbd8bd0, 0x56b6c2, 0xd3dae3,
                 0x747c8a, 0xef7a85, 0xa9d48a, 0xf0ce8c, 0x73aef0, 0xcda3de, 0x6fcbd6, 0xe6eaf0},
    },
    {
        // Chocolat noir, texte crème, caramel : chaud et peu contrasté.
        .id = "chocolat", .name = "Chocolat", .url = "",
        .dark = true,
        .background = 0x2a1e18, .foreground = 0xd9ccb8, .caret = 0xd0a070,
        .selection = 0x523c30, .currentLine = 0x33251e, .marginForeground = 0x857060,
        .braceMatch = 0x684c3c, .braceBad = 0xd9776a, .guides = 0x3f3027,
        .whitespace = 0x554236, .findMatch = 0xd9b36c,
        .windowBackground = 0x221812, .panelBackground = 0x30231c, .highlight = 0x65483a,
        .gitAdded = 0xa9b073, .gitModified = 0xd9b36c, .gitConflict = 0xd9776a, .gitIgnored = 0x857060,
        .comment = 0x958070, .keyword = 0xc99a72, .string = 0xa9b073, .number = 0xd9b36c,
        .operatorColor = 0xa3b09a, .preprocessor = 0xc08fa8, .definition = 0x9ab4c0, .error = 0xd9776a,
        .ansi = {0x3d2e26, 0xd9776a, 0xa9b073, 0xd9b36c, 0xc99a72, 0xc08fa8, 0xa3b09a, 0xd9ccb8,
                 0x8a7565, 0xe58e80, 0xbfc58a, 0xe6c586, 0xdbb08a, 0xd3a6bc, 0xb9c5b0, 0xf0e6d6},
    },
    {
        // Vert de forêt sombre, texte sauge pâle.
        .id = "sous-bois", .name = "Sous-bois", .url = "",
        .dark = true,
        .background = 0x18251e, .foreground = 0xcbd8c8, .caret = 0x8fc48a,
        .selection = 0x2f4a3b, .currentLine = 0x1f2e26, .marginForeground = 0x64796b,
        .braceMatch = 0x41634f, .braceBad = 0xd98078, .guides = 0x283a30,
        .whitespace = 0x3a5044, .findMatch = 0xd2c07c,
        .windowBackground = 0x121d17, .panelBackground = 0x1d2c24, .highlight = 0x355a46,
        .gitAdded = 0x8fc48a, .gitModified = 0xd2c07c, .gitConflict = 0xd98078, .gitIgnored = 0x64796b,
        .comment = 0x788f80, .keyword = 0xb89bb8, .string = 0x8fc48a, .number = 0xd2c07c,
        .operatorColor = 0x74bda0, .preprocessor = 0xd8a890, .definition = 0x7fb0b0, .error = 0xd98078,
        .ansi = {0x263a2f, 0xd98078, 0x8fc48a, 0xd2c07c, 0x7fb0b0, 0xb89bb8, 0x74bda0, 0xcbd8c8,
                 0x6f8877, 0xe59a92, 0xa8d6a2, 0xe2d396, 0x9ac6c6, 0xccb2cc, 0x92d0b7, 0xe6efe2},
    },
```
