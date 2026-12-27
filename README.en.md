# Inkwell

[Français](README.md) · **English** · [Español](README.es.md) · [Deutsch](README.de.md) · [Italiano](README.it.md)

Lightweight graphical code editor inspired by Pulsar/Atom, in C++20, Qt 6 Widgets and
QScintilla. Executable: `ik`. GPL-3.0 licence.

**Presentation and user guide: <https://notpeje.github.io/inkwell/en/>**

No Electron, no web engine, software rendering: works over a remote display (xrdp, X forwarding).

- Tabs, project tree with icons, 20 dark or light themes (Minuit, Encre, Papier, Dracula, Nord, Gruvbox,
  Solarized, Tokyo Night…), terminal included.
- Highlighting for Python, Java, C/C++, Bash, JavaScript, JSON, YAML (and Ansible), Markdown, SQL, HTML,
  CSS, XML, TOML, INI, CMake, Makefile.
- Multiple cursors, line operations, comments, Pulsar's shortcuts (can be changed).
- Find / replace (regex), search in the project's files with a preview of the replacement.
- Fuzzy search for files (ctrl-p) and tabs (ctrl-b), command palette (ctrl-shift-p).
- Pulsar's snippets (prefix then Tab: `env`, `class`, `def`…, Tab between fields) and a completion list
  while typing (snippets and words from the open tabs); your own snippets in
  `~/.config/inkwell/snippets.json`.
- Two files side by side: right-click in the tree, “Open on the right”.
- Built-in terminal to the right of the editors (ctrl-shift-t), in the project's folder.
- Python or Bash script run with one shortcut (ctrl-shift-r), in the terminal.
- Watched files: reloaded if they change on disk, banner in case of conflict.
- Nothing gets lost: unsaved texts recovered after a crash, tabs reopened at startup, Latin-1 and
  Windows-1252 files kept in their encoding.
- Errors underlined while typing in Python (`ruff`) and Bash (`shellcheck`).
- Git: changed lines in the margin, a page to review, stage and commit, graph.
- Notebook mode (ctrl-shift-n): Markdown notes in their own folder, apart from the project, saved on their
  own: `[[…]]` links between notes, templates, tables of records, freehand drawings in the Excalidraw format,
  and export to a single file encrypted by `gpg` (the notebook itself lives on an encrypted disk, LUKS for
  example).
- opencode agents (ctrl-shift-a): their files, for all projects and for the open one, and the means to run
  them in one or several folders, each in its own terminal. From the code, alt-shift-a runs one on the open
  project, next to the files.
- Optional AI: comment, explain or review a selection, with any OpenAI-compatible API, local ones included.
  Off by default.
- Markdown preview to the right of the text, updated while typing, without going online.
- Memory in use shown in the status bar.
- Interface in the system's language, or the one set by `"language"` in `config.json`.

## Packages to install (Debian 13 / Ubuntu)

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
                 libqscintilla2-qt6-dev libqtermwidget-dev libgl-dev qt6-l10n-tools
```

Optional:
- `shellcheck` (package, installed by default with the `.deb`) and `ruff` (`uv tool install ruff` or
  `pipx install ruff`): errors underlined in Bash and Python;
- [`opencode`](https://opencode.ai): run agents;
- `gnupg`: export and import the notebook as a single encrypted file;
- `qt6-svg-plugins`: Inkwell's icon in the title bar and the taskbar;
- `qt6-translations-l10n`: buttons of Qt's dialogs in the chosen language;
- `desktop-file-utils`: lets the tests validate the `.desktop` file.

## Building

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

CMake options:
- `-DIK_BUILD_TESTS=OFF`: without the tests (faster build);
- `-DIK_REQUIRE_TRANSLATIONS=ON`: fail without `qt6-l10n-tools`, instead of falling back to French only;
- `-DIK_LTO=ON`: link-time optimisation;
- `-DQScintilla_ROOT=/path/prefix`: QScintilla installed outside the standard paths.

`scripts/valider.sh` runs configuration, build, tests and a dry start in one go.

## Installing

From a GitHub Release (Debian 13 / Ubuntu, amd64):

```
sudo apt install ./inkwell_X.Y.Z_amd64.deb
ik --doctor           # what is left to install (ruff, not in Debian 13)
```

From source, for yourself only (no administrator rights):

```
cmake --install build --prefix ~/.local --strip
```

For the whole system (`/usr/local`):

```
sudo cmake --install build --strip
```

Installed files:

| File | Role |
|---|---|
| `bin/ik` | the executable |
| `share/applications/inkwell.desktop` | “Inkwell” menu entry (Development), “Open with” |
| `share/icons/hicolor/scalable/apps/inkwell.svg` | icon |

`--strip` removes the debugging symbols (smaller binary). With `~/.local`, the folder `~/.local/bin` must be
in the `PATH` (on Debian/Ubuntu it is as soon as it exists, from the next login). If the entry does not
appear in the menu right away: `update-desktop-database ~/.local/share/applications`.

Uninstalling: `xargs rm -v < build/install_manifest.txt` (with `sudo` in front for a system-wide install).

## Usage

```
ik                    # opens the current directory as a project (except ~ and /)
ik <folder>           # opens the folder as a project
ik <file> [...]       # opens the files; their folder becomes the project
ik --version
ik --doctor           # checks the installation and says what to install (code 1 if there is something to do)
```

## Main shortcuts

They are Pulsar's on Linux. The full list, with each command's identifier, is in the
[user guide](https://notpeje.github.io/inkwell/en/#raccourcis); the command palette (ctrl-shift-p) shows
them too.

| Switch app | |
|---|---|
| ctrl-shift-i | code |
| ctrl-shift-n | notebook, and back to the code |
| ctrl-shift-a | agents, and back to the code |

| Right panel, in the code | |
|---|---|
| ctrl-shift-t | show / hide the terminal |
| alt-` (alt-²) | go from the editor to the terminal and back |
| alt-shift-a | the project's agent: choose, run, follow |
| alt-shift-g | Git changes to review and commit |
| ctrl-shift-g | Git graph |
| ctrl-shift-m | Markdown preview |

| Files | |
|---|---|
| ctrl-n / ctrl-o / ctrl-shift-o | new / open files / open a folder |
| ctrl-s / ctrl-shift-s | save / save as |
| ctrl-w | close the tab |
| ctrl-p (or ctrl-t) | find a file in the project; `name:42` opens at line 42 |
| ctrl-b | find an open tab |
| ctrl-r / ctrl-g | go to a function / to a line |
| ctrl-q | quit |

| View | |
|---|---|
| ctrl-shift-p | command palette |
| ctrl-shift-l | choose the tab's language |
| alt-g down / alt-g up | next / previous Git change |
| f8 / shift-f8 | next / previous error |
| ctrl-\ | show / hide the file tree |
| ctrl-shift-r | save and run the script (Python, Bash) |
| ctrl-tab / ctrl-shift-tab | tab used just before / the other way round |
| ctrl-pagedown / ctrl-pageup | next / previous tab |
| ctrl-k ctrl-left / ctrl-k ctrl-right | left / right column |

| Editing | |
|---|---|
| ctrl-z / ctrl-y | undo / redo |
| ctrl-/ | comment / uncomment |
| ctrl-up / ctrl-down | move the lines up / down |
| ctrl-shift-d | duplicate the lines |
| ctrl-shift-k | delete the lines |
| ctrl-j | join with the next line |
| prefix then tab | unfold the snippet (`env`, `class`, `def`, `for`…) |
| ctrl-space | open the completion list |
| alt-shift-s | list of the language's snippets |

| Selection and multiple cursors | |
|---|---|
| ctrl-d | word under the cursor, then the next occurrence as well |
| ctrl-k ctrl-d | skip the occurrence |
| ctrl-u | remove the last selection added |
| alt-f3 | all occurrences |
| alt-shift-up / alt-shift-down | one more cursor above / below |
| ctrl-click | add / remove a cursor |
| ctrl-l | select the line |
| escape | a single selection (or close the search bar) |

| Search | |
|---|---|
| ctrl-f / ctrl-h | find / replace |
| f3 / shift-f3 | next / previous |
| ctrl-e | the selection becomes the pattern |
| ctrl-shift-f | search the project's files |
| ctrl-alt-c / ctrl-alt-w / ctrl-alt-/ | options: case / whole word / regex |

| Notebook | |
|---|---|
| ctrl-n | new note, empty or from a template |
| alt-enter (or ctrl-click) | follow the `[[…]]` link |
| ctrl-alt-b | notes linking here |
| ctrl-alt-k | task list |
| ctrl-alt-g | table of records |

## Configuration

A single file, no settings screen: `~/.config/inkwell/config.json`. It is created at the first start with
all the options commented (possible values and default), in the interface's language.

```
ik ~/.config/inkwell/config.json
```

Each save in Inkwell applies the configuration at once. It sets the theme (the list, with a link to an
example of each, is at the top of the file), the font, tabs, margins, line wrapping… and the shortcuts:

```json
"keymap": {
  "core:save": "f2",
  "tree-view:toggle": ""
}
```

Your own snippets: `~/.config/inkwell/snippets.json` (“My snippets” command in the Edit menu, which creates
it with an example), in the same format as Pulsar's.

## Credits

- Snippets: Pulsar's language packages (MIT licence,
  [`resources/snippets/LICENSE-pulsar.md`](resources/snippets/LICENSE-pulsar.md)), except those for Ansible,
  written for Inkwell.
- Drawings: strokes ported from rough.js (MIT,
  [`resources/licenses/rough-LICENSE.txt`](resources/licenses/rough-LICENSE.txt)), Virgil font (OFL,
  [`resources/fonts/Virgil-LICENSE.md`](resources/fonts/Virgil-LICENSE.md)).

## Going further

The code, its comments and the rest of the documentation are in French: [`docs/CONFIG.md`](docs/CONFIG.md)
(configuration in detail), [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md),
[`docs/CHANGELOG.md`](docs/CHANGELOG.md). Memory and startup measurements are in the
[French README](README.md#mesures).

To report a security flaw, please use GitHub's
[private reporting](https://github.com/notpeje/inkwell/security/advisories/new).
