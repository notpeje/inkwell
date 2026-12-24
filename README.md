# Inkwell

**Français** · [English](README.en.md) · [Español](README.es.md) · [Deutsch](README.de.md) · [Italiano](README.it.md)

Éditeur de code graphique léger inspiré de Pulsar/Atom, en C++20, Qt 6 Widgets et
QScintilla. Exécutable : `ik`. Licence GPL-3.0.

**Présentation et guide d'utilisation : <https://notpeje.github.io/inkwell/>** (la même page, lisible sans réseau :
[`docs/presentation.html`](docs/presentation.html)).

Sans Electron ni moteur web, rendu logiciel : fonctionne en déport d'écran (xrdp, X forwarding).

- Onglets, arborescence du projet avec icônes, 17 thèmes sombres ou clairs (Encre, Papier, Dracula,
  Nord, Gruvbox, Solarized, Tokyo Night…), terminal compris.
- Coloration de Python, Java, C/C++, Bash, JavaScript, JSON, YAML (et Ansible), Markdown, SQL, HTML,
  CSS, XML, TOML, INI, CMake, Makefile.
- Multi-curseur, opérations de ligne, commentaires, raccourcis de Pulsar (modifiables).
- Rechercher / remplacer (regex), recherche dans les fichiers du projet avec aperçu du
  remplacement.
- Recherche floue de fichiers (ctrl-p), d'onglets (ctrl-b), palette de commandes
  (ctrl-shift-p).
- Snippets de Pulsar (préfixe puis Tab : `env`, `class`, `def`…, Tab entre les champs)
  et liste de complétion pendant la frappe (snippets et mots des onglets ouverts) ;
  snippets personnels dans `~/.config/inkwell/snippets.json`.
- Terminal intégré à droite des éditeurs (ctrl-shift-t), dans le dossier du projet.
- Script Python ou Bash exécuté d'une touche (ctrl-shift-r), dans le terminal.
- Fichiers surveillés : rechargés s'ils changent sur le disque, bandeau en cas de conflit.
- Rien ne se perd : textes non enregistrés retrouvés après un plantage, onglets rouverts au
  lancement, fichiers Latin-1 et Windows-1252 gardés dans leur encodage.
- Erreurs soulignées pendant la frappe en Python (`ruff`) et Bash (`shellcheck`).
- Git : lignes changées dans la marge, page pour relire, indexer et commiter, graphe.
- Mode cahier (ctrl-shift-n) : des notes Markdown dans leur propre dossier, à part du projet, enregistrées
  toutes seules : liens `[[…]]` entre notes, modèles, tableaux de fiches, dessins à main levée au format
  Excalidraw, et export en un seul fichier chiffré par `gpg` (le cahier lui-même vit sur un disque chiffré,
  LUKS par exemple).
- Agents opencode (ctrl-shift-a) : leurs fichiers, ceux de tous les projets et ceux du projet ouvert, et de quoi
  les lancer dans un ou plusieurs dossiers, chacun dans son terminal.
- IA en option : commenter, expliquer ou vérifier une sélection, avec toute API compatible OpenAI, locale
  comprise. Désactivée par défaut.
- Aperçu Markdown à droite du texte, mis à jour pendant la frappe, sans accès au réseau.
- Mémoire utilisée affichée dans la barre d'état.
- Interface dans la langue du système, ou celle de `"language"` dans `config.json`.

## Paquets à installer (Debian 13 / Ubuntu)

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
                 libqscintilla2-qt6-dev libqtermwidget-dev libgl-dev qt6-l10n-tools
```

Facultatif :
- `shellcheck` (paquet, installé par défaut avec le `.deb`) et `ruff` (`uv tool install ruff` ou `pipx install ruff`) : erreurs
  soulignées en Bash et en Python ;
- [`opencode`](https://opencode.ai) : lancer des agents ;
- `gnupg` : export et import du cahier en un seul fichier chiffré ;
- `qt6-svg-plugins` : icône d'Inkwell dans la barre de titre et la barre des tâches ;
- `qt6-translations-l10n` : boutons des dialogues de Qt dans la langue choisie ;
- `desktop-file-utils` : validation du fichier `.desktop` par les tests.

## Compilation

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

Options CMake :
- `-DIK_BUILD_TESTS=OFF` : sans les tests (compilation plus rapide) ;
- `-DIK_REQUIRE_TRANSLATIONS=ON` : échouer sans `qt6-l10n-tools`, au lieu de se rabattre sur le français seul ;
- `-DIK_LTO=ON` : optimisation à l'édition de liens ;
- `-DQScintilla_ROOT=/chemin/prefixe` : QScintilla installé hors des chemins standard.

`scripts/valider.sh` enchaîne configuration, compilation, tests et un démarrage à blanc.

## Installation

Depuis une Release GitHub (Debian 13 / Ubuntu, amd64) :

```
sudo apt install ./inkwell_X.Y.Z_amd64.deb
ik --doctor           # ce qui reste à installer (ruff, absent de Debian 13)
```

Depuis les sources :

Pour soi seul (aucun droit administrateur) :

```
cmake --install build --prefix ~/.local --strip
```

Pour tout le système (`/usr/local`) :

```
sudo cmake --install build --strip
```

Fichiers installés :

| Fichier | Rôle |
|---|---|
| `bin/ik` | l'exécutable |
| `share/applications/inkwell.desktop` | entrée « Inkwell » du menu (Développement), « Ouvrir avec » |
| `share/icons/hicolor/scalable/apps/inkwell.svg` | icône |

`--strip` retire les symboles de débogage (binaire plus petit). Avec `~/.local`, le dossier
`~/.local/bin` doit être dans le `PATH` (c'est le cas sous Debian/Ubuntu dès qu'il existe,
à la connexion suivante). Si l'entrée n'apparaît pas tout de suite dans le menu :
`update-desktop-database ~/.local/share/applications`.

Désinstallation : `xargs rm -v < build/install_manifest.txt` (préfixer `sudo` pour une
installation système).

## Utilisation

```
ik                    # ouvre le répertoire courant comme projet (sauf ~ et /)
ik <dossier>          # ouvre le dossier comme projet
ik <fichier> [...]    # ouvre les fichiers ; leur dossier devient le projet
ik --version
ik --doctor           # vérifie l'installation et dit quoi installer (code 1 s'il y a à faire)
```

## Raccourcis principaux

Ce sont ceux de Pulsar sous Linux. La liste complète (avec l'identifiant de chaque
commande, pour les changer) est dans [`docs/CONFIG.md`](docs/CONFIG.md#commandes) ; la
palette de commandes (ctrl-shift-p) les montre aussi.

| Fichiers | |
|---|---|
| ctrl-n / ctrl-o / ctrl-shift-o | nouveau / ouvrir des fichiers / ouvrir un dossier |
| ctrl-s / ctrl-shift-s | enregistrer / enregistrer sous |
| ctrl-w | fermer l'onglet |
| ctrl-p (ou ctrl-t) | trouver un fichier du projet ; `nom:42` ouvre à la ligne 42 |
| ctrl-b | trouver un onglet ouvert |
| ctrl-r / ctrl-g | aller à une fonction / à une ligne |
| ctrl-q | quitter |

| Affichage | |
|---|---|
| ctrl-shift-p | palette de commandes |
| ctrl-shift-l | choisir le langage de l'onglet |
| ctrl-shift-m | aperçu Markdown |
| alt-shift-g / ctrl-shift-g | changements à relire et commiter / graphe Git |
| alt-g down / alt-g up | changement Git suivant / précédent |
| f8 / shift-f8 | erreur suivante / précédente |
| ctrl-\ | afficher / masquer l'arborescence |
| ctrl-shift-t (ou ctrl-`, ctrl-²) | afficher / masquer le terminal |
| alt-` (alt-²) | passer de l'éditeur au terminal et retour |
| ctrl-shift-r | enregistrer et exécuter le script (Python, Bash) |
| ctrl-tab / ctrl-shift-tab | onglet utilisé juste avant / parcours inverse |
| ctrl-pagedown / ctrl-pageup | onglet suivant / précédent |

| Édition | |
|---|---|
| ctrl-z / ctrl-y | annuler / rétablir |
| ctrl-/ | commenter / décommenter |
| ctrl-up / ctrl-down | monter / descendre les lignes |
| ctrl-shift-d | dupliquer les lignes |
| ctrl-shift-k | supprimer les lignes |
| ctrl-j | joindre à la ligne suivante |

| Snippets et complétion | |
|---|---|
| préfixe puis tab | déployer le snippet (`env`, `class`, `def`, `for`…) |
| tab / shift-tab | dans un snippet : champ suivant / précédent ; échap : fin |
| tab ou entrée | dans la liste de complétion : choisir ; échap : fermer |
| ctrl-space | ouvrir la liste de complétion |
| alt-shift-s | liste des snippets du langage |

| Sélection et multi-curseur | |
|---|---|
| ctrl-d | mot sous le curseur, puis occurrence suivante en plus |
| ctrl-k ctrl-d | passer l'occurrence |
| ctrl-u | retirer la dernière sélection ajoutée |
| alt-f3 | toutes les occurrences |
| alt-shift-up / alt-shift-down | curseur en plus au-dessus / en dessous |
| ctrl-clic | ajouter / retirer un curseur |
| ctrl-l | sélectionner la ligne |
| échap | une seule sélection (ou fermer la barre de recherche) |

| Recherche | |
|---|---|
| ctrl-f / ctrl-h | rechercher / remplacer |
| f3 / shift-f3 | suivant / précédent |
| ctrl-e | la sélection devient le motif |
| ctrl-shift-f | rechercher dans les fichiers du projet |
| ctrl-alt-c / ctrl-alt-w / ctrl-alt-/ | options casse / mot entier / regex |

| Cahier | |
|---|---|
| ctrl-shift-n | passer du code au cahier et inversement |
| ctrl-n | nouvelle note, vide ou d'après un modèle |
| alt-enter (ou ctrl-clic) | suivre le lien `[[…]]` |
| ctrl-alt-b | notes qui mènent ici |
| ctrl-alt-n / ctrl-alt-e | nouveau dessin / inséré dans la note |
| ctrl-alt-k | liste de tâches du cahier |
| ctrl-alt-g | tableau des fiches |

## Configuration

Un seul fichier, sans écran de réglages : `~/.config/inkwell/config.json`. Il est créé au
premier lancement avec toutes les options commentées (valeurs possibles et défaut).

```
ik ~/.config/inkwell/config.json
```

Chaque enregistrement dans Inkwell applique la configuration aussitôt. On y règle le thème
(`dark`, `light`, `dracula`, `nord`… : la liste, avec un lien d'exemple par thème, est en tête
du fichier), la police, la tabulation, les marges, le retour à la ligne… et les
raccourcis :

```json
"keymap": {
  "core:save": "f2",
  "tree-view:toggle": ""
}
```

Détail des options, des langages reconnus et des commandes : [`docs/CONFIG.md`](docs/CONFIG.md).

Snippets personnels : `~/.config/inkwell/snippets.json` (commande « Mes snippets » du menu
Édition, qui le crée avec un exemple), même forme que les snippets de Pulsar. Les snippets
fournis viennent des paquets de langage de Pulsar (sauf ceux d'Ansible, écrits pour Inkwell) (licence MIT,
[`resources/snippets/LICENSE-pulsar.md`](resources/snippets/LICENSE-pulsar.md)).

Dessins : tracé porté de rough.js (MIT, [`resources/licenses/rough-LICENSE.txt`](resources/licenses/rough-LICENSE.txt)),
police Virgil (OFL, [`resources/fonts/Virgil-LICENSE.md`](resources/fonts/Virgil-LICENSE.md)).

## Mesures

`scripts/mesurer.sh` donne le temps de démarrage et la mémoire avec 5 fichiers ouverts.
Relevé du 2026-12-13 (version 0.1.0, Debian 13, Xfce, Qt 6.8) :

| | Écran X11 | Hors écran |
|---|---|---|
| Démarrage avec 5 fichiers (médiane) | 240 ms | 77 ms |
| Mémoire résidente (RSS) | 76 Mo | 55 Mo |
| Part propre (PSS) | 46 Mo | 41 Mo |

La RSS compte en entier les bibliothèques partagées (Qt, GTK chargé par le thème de
plateforme de Qt, polices) : une fenêtre Qt minimale avec une zone de texte en occupe déjà
64 Mo sur le même bureau, Inkwell ajoute environ 12 Mo. La PSS partage ces bibliothèques
entre les processus qui les utilisent ; c'est elle qui passe sous l'objectif de 50 Mo.
L'indicateur de la barre d'état affiche la RSS.

Le terminal (QTermWidget) n'est créé qu'au premier ctrl-` : sa bibliothèque, chargée au
démarrage, ajoute 0,3 Mo de PSS et rien de mesurable au temps de démarrage.

## Documentation

- `docs/presentation.html` : présentation et guide d'utilisation (un seul fichier, sans réseau)
- `docs/ARCHITECTURE.md` : classes, flux, décisions
- `docs/ROADMAP.md` : avancement
- `docs/JOURNAL.md` : journal des sessions
- `docs/CONFIG.md` : configuration, langages, commandes et raccourcis
- `docs/CHANGELOG.md` : versions publiées

## Mod Claude Code « État d'Inkwell »

Dossier : `.claude/skills/etat-inkwell/`. Panneau affiché à côté de la conversation
Claude Code (commande `/etat`) qui suit :

| Étape | Faite quand | Lettre |
|---|---|---|
| ROADMAP | toutes les cases de `docs/ROADMAP.md` cochées (sinon : étape en cours) | `e` |
| BUILD | `build/ik` plus récent que toutes les sources | `b` |
| VALIDATION | `tests/local.valide` correspond à l'empreinte actuelle des sources | `l` |
| DOCS | `docs/JOURNAL.md` plus récent que toutes les sources | `o` |
| COMMIT | arbre git propre | `c` |
| PUSH | rien à pousser (gris sans remote) | `p` |

Envoyer la lettre seule lance l'étape quand elle est à faire.
Tests du mod : `claude plugin test .claude/skills/etat-inkwell`.
