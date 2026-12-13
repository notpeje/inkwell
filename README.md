# Inkwell

Éditeur de code graphique léger inspiré de Pulsar/Atom, en C++20, Qt 6 Widgets et
QScintilla. Exécutable : `ik`. Licence GPL-3.0.

Sans Electron ni moteur web, rendu logiciel : fonctionne en déport d'écran (xrdp, X forwarding).

## Paquets à installer (Debian 13 / Ubuntu)

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
                 libqscintilla2-qt6-dev libgl-dev
```

Facultatif, pour l'icône SVG dans la fenêtre : `qt6-svg-plugins`.

## Compilation

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

QScintilla installé ailleurs : `-DQScintilla_ROOT=/chemin/prefixe`.

## Installation

```
cmake --install build --prefix ~/.local     # ou sudo cmake --install build
```

## Utilisation

```
ik                    # ouvre l'éditeur
ik <dossier>          # ouvre le dossier comme projet
ik <fichier> [...]    # ouvre les fichiers ; leur dossier devient le projet
```

## Raccourcis

| Raccourci | Action |
|---|---|
| ctrl-o | ouvrir un fichier |
| ctrl-shift-o | ouvrir un dossier |
| ctrl-\ | afficher/masquer l'arborescence |
| ctrl-q | quitter |

(La liste complète arrive avec les étapes suivantes, voir `docs/ROADMAP.md`.)

## Documentation

- `docs/ARCHITECTURE.md` : classes, flux, décisions
- `docs/ROADMAP.md` : avancement
- `docs/JOURNAL.md` : journal des sessions
- `docs/CONFIG.md` : configuration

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
