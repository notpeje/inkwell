# Inkwell

[Français](README.md) · [English](README.en.md) · [Español](README.es.md) · **Deutsch** · [Italiano](README.it.md)

Schlanker grafischer Code-Editor, inspiriert von Pulsar/Atom, in C++20, Qt 6 Widgets und QScintilla.
Programm: `ik`. Lizenz GPL-3.0.

**Vorstellung und Anleitung: <https://notpeje.github.io/inkwell/de/>**

Ohne Electron und ohne Web-Engine, mit Software-Rendering: läuft auch über einen entfernten Bildschirm (xrdp,
X-Forwarding).

- Tabs, Dateibaum des Projekts mit Symbolen, 20 dunkle oder helle Themes (Minuit, Encre, Papier, Dracula, Nord, Gruvbox,
  Solarized, Tokyo Night…), auch fürs Terminal.
- Syntaxhervorhebung für Python, Java, C/C++, Bash, JavaScript, JSON, YAML (und Ansible), Markdown, SQL, HTML, CSS,
  XML, TOML, INI, CMake, Makefile.
- Mehrere Cursor, Zeilenoperationen, Kommentare, Tastenkürzel von Pulsar (änderbar).
- Suchen / Ersetzen (Regex), Suche in den Dateien des Projekts mit Vorschau der Ersetzung.
- Unscharfe Suche nach Dateien (ctrl-p) und Tabs (ctrl-b), Befehlspalette (ctrl-shift-p).
- Snippets von Pulsar (Präfix, dann Tab: `env`, `class`, `def`…, Tab von Feld zu Feld) und Vervollständigungsliste
  beim Tippen (Snippets und Wörter der offenen Tabs); eigene Snippets in `~/.config/inkwell/snippets.json`.
- Zwei Dateien nebeneinander: Rechtsklick im Dateibaum, „Rechts öffnen“.
- Eingebautes Terminal rechts von den Editoren (ctrl-shift-t), im Ordner des Projekts.
- Python- oder Bash-Skript mit einem Kürzel ausführen (ctrl-shift-r), im Terminal.
- Überwachte Dateien: neu geladen, wenn sie sich auf der Festplatte ändern, mit Hinweis bei einem Konflikt.
- Nichts geht verloren: nicht gespeicherte Texte nach einem Absturz wiederhergestellt, Tabs beim Start wieder
  geöffnet, Dateien in Latin-1 und Windows-1252 bleiben in ihrer Kodierung.
- Fehler beim Tippen unterstrichen, in Python (`ruff`) und Bash (`shellcheck`).
- Git: geänderte Zeilen am Rand, Seite zum Prüfen, Vormerken und Committen, Graph.
- Notizbuch-Modus (ctrl-shift-n): Markdown-Notizen im eigenen Ordner, getrennt vom Projekt, die sich von selbst
  speichern: Links `[[…]]` zwischen Notizen, Vorlagen, Kartentabellen, Freihandzeichnungen im Excalidraw-Format und
  Export in eine einzige mit `gpg` verschlüsselte Datei (das Notizbuch selbst liegt auf einem verschlüsselten
  Datenträger, zum Beispiel LUKS).
- opencode-Agenten (ctrl-shift-a): ihre Dateien, die aller Projekte und die des offenen, und wie man sie in einem
  oder mehreren Ordnern startet, jeden in seinem Terminal. Im Code startet alt-shift-a einen im offenen Projekt,
  neben den Dateien.
- KI nach Wunsch: eine Auswahl kommentieren, erklären oder prüfen, mit jeder OpenAI-kompatiblen API, auch lokal.
  Standardmäßig aus.
- Markdown-Vorschau rechts vom Text, beim Tippen aktualisiert, ohne ins Netz zu gehen.
- Speicherverbrauch in der Statusleiste sichtbar.
- Oberfläche in der Sprache des Systems oder in der, die `"language"` in `config.json` angibt.

## Benötigte Pakete (Debian 13 / Ubuntu)

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
                 libqscintilla2-qt6-dev libqtermwidget-dev libgl-dev qt6-l10n-tools
```

Optional:
- `shellcheck` (Paket, mit dem `.deb` standardmäßig installiert) und `ruff` (`uv tool install ruff` oder
  `pipx install ruff`): unterstrichene Fehler in Bash und Python;
- [`opencode`](https://opencode.ai): Agenten starten;
- `gnupg`: das Notizbuch als eine verschlüsselte Datei exportieren und importieren;
- `qt6-svg-plugins`: Symbol von Inkwell in Titelleiste und Taskleiste;
- `qt6-translations-l10n`: Knöpfe der Qt-Dialoge in der gewählten Sprache;
- `desktop-file-utils`: lässt die Tests die `.desktop`-Datei prüfen.

## Kompilieren

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

CMake-Optionen:
- `-DIK_BUILD_TESTS=OFF`: ohne die Tests (kompiliert schneller);
- `-DIK_REQUIRE_TRANSLATIONS=ON`: ohne `qt6-l10n-tools` abbrechen, statt bei Französisch allein zu bleiben;
- `-DIK_LTO=ON`: Optimierung beim Linken;
- `-DQScintilla_ROOT=/pfad/praefix`: QScintilla außerhalb der üblichen Pfade.

`scripts/valider.sh` erledigt Konfiguration, Kompilieren, Tests und einen Probestart in einem Zug.

## Installieren

Aus einem GitHub-Release (Debian 13 / Ubuntu, amd64):

```
sudo apt install ./inkwell_X.Y.Z_amd64.deb
ik --doctor           # was noch zu installieren ist (ruff, fehlt in Debian 13)
```

Aus dem Quellcode, nur für dich (ohne Administratorrechte):

```
cmake --install build --prefix ~/.local --strip
```

Für das ganze System (`/usr/local`):

```
sudo cmake --install build --strip
```

Installierte Dateien:

| Datei | Zweck |
|---|---|
| `bin/ik` | das Programm |
| `share/applications/inkwell.desktop` | Menüeintrag „Inkwell“ (Entwicklung), „Öffnen mit“ |
| `share/icons/hicolor/scalable/apps/inkwell.svg` | Symbol |

`--strip` entfernt die Debugsymbole (kleineres Programm). Mit `~/.local` muss der Ordner `~/.local/bin` im `PATH`
stehen (unter Debian/Ubuntu der Fall, sobald es ihn gibt, ab der nächsten Anmeldung). Erscheint der Eintrag nicht
gleich im Menü: `update-desktop-database ~/.local/share/applications`.

Deinstallieren: `xargs rm -v < build/install_manifest.txt` (bei einer systemweiten Installation mit `sudo` davor).

## Verwendung

```
ik                    # öffnet den aktuellen Ordner als Projekt (außer ~ und /)
ik <Ordner>           # öffnet den Ordner als Projekt
ik <Datei> [...]      # öffnet die Dateien; ihr Ordner wird zum Projekt
ik --version
ik --doctor           # prüft die Installation und sagt, was fehlt (Code 1, wenn etwas zu tun ist)
```

## Wichtigste Tastenkürzel

Es sind die von Pulsar unter Linux. Die vollständige Liste mit der Kennung jedes Befehls steht in der
[Anleitung](https://notpeje.github.io/inkwell/de/#raccourcis); die Befehlspalette (ctrl-shift-p) zeigt sie auch.

| App wechseln | |
|---|---|
| ctrl-shift-i | Code |
| ctrl-shift-n | Notizbuch und zurück zum Code |
| ctrl-shift-a | Agenten und zurück zum Code |

| Rechter Bereich, im Code | |
|---|---|
| ctrl-shift-t | das Terminal zeigen / ausblenden |
| alt-` (alt-²) | vom Editor zum Terminal und zurück |
| alt-shift-a | Agent des Projekts: wählen, starten, verfolgen |
| alt-shift-g | Git-Änderungen prüfen und committen |
| ctrl-shift-g | Git-Graph |
| ctrl-shift-m | Markdown-Vorschau |

| Dateien | |
|---|---|
| ctrl-n / ctrl-o / ctrl-shift-o | neu / Dateien öffnen / Ordner öffnen |
| ctrl-s / ctrl-shift-s | speichern / speichern unter |
| ctrl-w | den Tab schließen |
| ctrl-p (oder ctrl-t) | eine Datei des Projekts finden; `name:42` öffnet bei Zeile 42 |
| ctrl-b | einen offenen Tab finden |
| ctrl-r / ctrl-g | zu einer Funktion / zu einer Zeile |
| ctrl-q | beenden |

| Ansicht | |
|---|---|
| ctrl-shift-p | Befehlspalette |
| ctrl-shift-l | die Sprache des Tabs wählen |
| alt-g down / alt-g up | nächste / vorherige Git-Änderung |
| f8 / shift-f8 | nächster / vorheriger Fehler |
| ctrl-\ | den Dateibaum zeigen / ausblenden |
| ctrl-shift-r | das Skript speichern und ausführen (Python, Bash) |
| ctrl-tab / ctrl-shift-tab | zuvor benutzter Tab / umgekehrte Richtung |
| ctrl-pagedown / ctrl-pageup | nächster / vorheriger Tab |
| ctrl-k ctrl-left / ctrl-k ctrl-right | linke / rechte Spalte |

| Bearbeiten | |
|---|---|
| ctrl-z / ctrl-y | rückgängig / wiederholen |
| ctrl-/ | kommentieren / Kommentar entfernen |
| ctrl-up / ctrl-down | die Zeilen nach oben / unten |
| ctrl-shift-d | die Zeilen duplizieren |
| ctrl-shift-k | die Zeilen löschen |
| ctrl-j | mit der nächsten Zeile verbinden |
| Präfix, dann tab | das Snippet entfalten (`env`, `class`, `def`, `for`…) |
| ctrl-space | die Vervollständigungsliste öffnen |
| alt-shift-s | Liste der Snippets der Sprache |

| Auswahl und mehrere Cursor | |
|---|---|
| ctrl-d | Wort unter dem Cursor, dann zusätzlich das nächste Vorkommen |
| ctrl-k ctrl-d | das Vorkommen überspringen |
| ctrl-u | die zuletzt hinzugefügte Auswahl entfernen |
| alt-f3 | alle Vorkommen |
| alt-shift-up / alt-shift-down | ein weiterer Cursor darüber / darunter |
| ctrl-Klick | einen Cursor hinzufügen / entfernen |
| ctrl-l | die Zeile auswählen |
| Esc | nur eine Auswahl (oder die Suchleiste schließen) |

| Suchen | |
|---|---|
| ctrl-f / ctrl-h | suchen / ersetzen |
| f3 / shift-f3 | nächster / vorheriger Treffer |
| ctrl-e | die Auswahl wird zum Suchmuster |
| ctrl-shift-f | in den Dateien des Projekts suchen |
| ctrl-alt-c / ctrl-alt-w / ctrl-alt-/ | Optionen: Groß-/Kleinschreibung / ganzes Wort / Regex |

| Notizbuch | |
|---|---|
| ctrl-n | neue Notiz, leer oder aus einer Vorlage |
| alt-enter (oder ctrl-Klick) | dem Link `[[…]]` folgen |
| ctrl-alt-b | Notizen, die hierher führen |
| ctrl-alt-k | Aufgabenliste |
| ctrl-alt-g | Kartentabelle |

## Konfiguration

Eine einzige Datei, kein Einstellungsfenster: `~/.config/inkwell/config.json`. Sie wird beim ersten Start angelegt,
mit allen Optionen samt Kommentar (mögliche Werte und Standard), in der Sprache der Oberfläche.

```
ik ~/.config/inkwell/config.json
```

Jedes Speichern in Inkwell wendet die Konfiguration sofort an. Dort stellst du das Theme ein (die Liste, mit einem
Link zu einem Beispiel für jedes, steht oben in der Datei), die Schriftart, Tabulatoren, Ränder, den
Zeilenumbruch… und die Tastenkürzel:

```json
"keymap": {
  "core:save": "f2",
  "tree-view:toggle": ""
}
```

Eigene Snippets: `~/.config/inkwell/snippets.json` (Befehl „Meine Snippets“ im Menü Bearbeiten, der sie mit einem
Beispiel anlegt), im selben Format wie die von Pulsar.

## Danksagung

- Snippets: Sprachpakete von Pulsar (MIT-Lizenz,
  [`resources/snippets/LICENSE-pulsar.md`](resources/snippets/LICENSE-pulsar.md)), außer denen für Ansible, die für
  Inkwell geschrieben wurden.
- Zeichnungen: Striche nach rough.js (MIT,
  [`resources/licenses/rough-LICENSE.txt`](resources/licenses/rough-LICENSE.txt)), Schrift Virgil (OFL,
  [`resources/fonts/Virgil-LICENSE.md`](resources/fonts/Virgil-LICENSE.md)).

## Mehr dazu

Der Code, seine Kommentare und die übrige Dokumentation sind auf Französisch: [`docs/CONFIG.md`](docs/CONFIG.md)
(die Konfiguration im Einzelnen), [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md),
[`docs/CHANGELOG.md`](docs/CHANGELOG.md). Messwerte zu Speicher und Start stehen in der
[französischen README](README.md#mesures).

Eine Sicherheitslücke meldest du bitte über die
[private Meldung](https://github.com/notpeje/inkwell/security/advisories/new) von GitHub.
