# Inkwell

[Français](README.md) · [English](README.en.md) · [Español](README.es.md) · [Deutsch](README.de.md) · **Italiano**

Editor di codice grafico e leggero, ispirato a Pulsar/Atom, in C++20, Qt 6 Widgets e QScintilla.
Eseguibile: `ik`. Licenza GPL-3.0.

**Presentazione e guida all'uso: <https://notpeje.github.io/inkwell/it/>**

Senza Electron né motore web, con disegno via software: funziona con lo schermo in remoto (xrdp, X forwarding).

- Schede, albero del progetto con icone, 20 temi scuri o chiari (Minuit, Encre, Papier, Dracula, Nord, Gruvbox, Solarized,
  Tokyo Night…), terminale compreso.
- Colorazione di Python, Java, C/C++, Bash, JavaScript, JSON, YAML (e Ansible), Markdown, SQL, HTML, CSS, XML, TOML,
  INI, CMake, Makefile.
- Più cursori, operazioni sulle righe, commenti, scorciatoie di Pulsar (modificabili).
- Cerca / sostituisci (regex), ricerca nei file del progetto con anteprima della sostituzione.
- Ricerca approssimata dei file (ctrl-p) e delle schede (ctrl-b), tavolozza dei comandi (ctrl-shift-p).
- Snippet di Pulsar (prefisso e poi Tab: `env`, `class`, `def`…, Tab tra i campi) ed elenco di completamento mentre
  scrivi (snippet e parole delle schede aperte); i tuoi, in `~/.config/inkwell/snippets.json`.
- Due file affiancati: clic destro nell'albero, «Apri a destra».
- Terminale integrato a destra degli editor (ctrl-shift-t), nella cartella del progetto.
- Esecuzione dello script Python o Bash con una scorciatoia (ctrl-shift-r), nel terminale.
- File sorvegliati: ricaricati se cambiano sul disco, con un avviso in caso di conflitto.
- Non si perde nulla: testi non salvati ritrovati dopo un arresto anomalo, schede riaperte all'avvio, file Latin-1 e
  Windows-1252 mantenuti nella loro codifica.
- Errori sottolineati mentre scrivi in Python (`ruff`) e Bash (`shellcheck`).
- Git: righe modificate nel margine, pagina per rivedere, preparare e fare commit, grafo.
- Modalità quaderno (ctrl-shift-n): note Markdown nella loro cartella, separata dal progetto, che si salvano da sole:
  collegamenti `[[…]]` tra le note, modelli, tabelle di schede, disegni a mano libera nel formato Excalidraw, ed
  esportazione in un solo file cifrato con `gpg` (il quaderno vero e proprio sta su un disco cifrato, per esempio LUKS).
- Agenti opencode (ctrl-shift-a): i loro file, quelli di tutti i progetti e quelli del progetto aperto, e come avviarli
  in una o più cartelle, ciascuno nel suo terminale. Dal codice, alt-shift-a ne avvia uno sul progetto aperto,
  accanto ai file.
- IA facoltativa: commentare, spiegare o rivedere una selezione, con qualsiasi API compatibile con OpenAI, anche
  locale. Disattivata per impostazione predefinita.
- Anteprima Markdown a destra del testo, aggiornata mentre scrivi, senza andare in rete.
- Memoria usata, visibile nella barra di stato.
- Interfaccia nella lingua del sistema, o in quella indicata da `"language"` in `config.json`.

## Pacchetti da installare (Debian 13 / Ubuntu)

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
                 libqscintilla2-qt6-dev libqtermwidget-dev libgl-dev qt6-l10n-tools
```

Facoltativi:
- `shellcheck` (pacchetto, installato in modo predefinito con il `.deb`) e `ruff` (`uv tool install ruff` o
  `pipx install ruff`): errori sottolineati in Bash e in Python;
- [`opencode`](https://opencode.ai): avviare agenti;
- `gnupg`: esportare e importare il quaderno in un solo file cifrato;
- `qt6-svg-plugins`: icona di Inkwell nella barra del titolo e nella barra delle applicazioni;
- `qt6-translations-l10n`: pulsanti delle finestre di Qt nella lingua scelta;
- `desktop-file-utils`: permette ai test di controllare il file `.desktop`.

## Compilare

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

Opzioni di CMake:
- `-DIK_BUILD_TESTS=OFF`: senza i test (compilazione più rapida);
- `-DIK_REQUIRE_TRANSLATIONS=ON`: fallire senza `qt6-l10n-tools`, invece di restare al solo francese;
- `-DIK_LTO=ON`: ottimizzazione al collegamento;
- `-DQScintilla_ROOT=/percorso/prefisso`: QScintilla installata fuori dai percorsi abituali.

`scripts/valider.sh` esegue di seguito configurazione, compilazione, test e un avvio di prova.

## Installare

Da una Release di GitHub (Debian 13 / Ubuntu, amd64):

```
sudo apt install ./inkwell_X.Y.Z_amd64.deb
ik --doctor           # quello che resta da installare (ruff, assente in Debian 13)
```

Dai sorgenti, solo per te (senza permessi di amministratore):

```
cmake --install build --prefix ~/.local --strip
```

Per tutto il sistema (`/usr/local`):

```
sudo cmake --install build --strip
```

File installati:

| File | Ruolo |
|---|---|
| `bin/ik` | l'eseguibile |
| `share/applications/inkwell.desktop` | voce «Inkwell» del menu (Sviluppo), «Apri con» |
| `share/icons/hicolor/scalable/apps/inkwell.svg` | icona |

`--strip` toglie i simboli di debug (binario più piccolo). Con `~/.local`, la cartella `~/.local/bin` deve essere nel
`PATH` (su Debian/Ubuntu lo è appena esiste, dal prossimo accesso). Se la voce non compare subito nel menu:
`update-desktop-database ~/.local/share/applications`.

Disinstallare: `xargs rm -v < build/install_manifest.txt` (con `sudo` davanti se installato per tutto il sistema).

## Uso

```
ik                    # apre la cartella attuale come progetto (tranne ~ e /)
ik <cartella>         # apre la cartella come progetto
ik <file> [...]       # apre i file; la loro cartella diventa il progetto
ik --version
ik --doctor           # controlla l'installazione e dice cosa installare (codice 1 se c'è qualcosa da fare)
```

## Scorciatoie principali

Sono quelle di Pulsar su Linux. L'elenco completo, con l'identificatore di ogni comando, è nella
[guida all'uso](https://notpeje.github.io/inkwell/it/#raccourcis); anche la tavolozza dei comandi (ctrl-shift-p) le
mostra.

| Cambiare app | |
|---|---|
| ctrl-shift-i | codice |
| ctrl-shift-n | quaderno, e ritorno al codice |
| ctrl-shift-a | agenti, e ritorno al codice |

| Pannello destro, nel codice | |
|---|---|
| ctrl-shift-t | mostrare / nascondere il terminale |
| alt-` (alt-²) | passare dall'editor al terminale e viceversa |
| alt-shift-a | agente del progetto: scegliere, avviare, seguire |
| alt-shift-g | modifiche Git da rivedere e mettere in un commit |
| ctrl-shift-g | grafo Git |
| ctrl-shift-m | anteprima Markdown |

| File | |
|---|---|
| ctrl-n / ctrl-o / ctrl-shift-o | nuovo / aprire file / aprire una cartella |
| ctrl-s / ctrl-shift-s | salvare / salvare con nome |
| ctrl-w | chiudere la scheda |
| ctrl-p (o ctrl-t) | trovare un file del progetto; `nome:42` apre alla riga 42 |
| ctrl-b | trovare una scheda aperta |
| ctrl-r / ctrl-g | andare a una funzione / a una riga |
| ctrl-q | uscire |

| Visualizza | |
|---|---|
| ctrl-shift-p | tavolozza dei comandi |
| ctrl-shift-l | scegliere il linguaggio della scheda |
| alt-g down / alt-g up | modifica Git successiva / precedente |
| f8 / shift-f8 | errore successivo / precedente |
| ctrl-\ | mostrare / nascondere l'albero dei file |
| ctrl-shift-r | salvare ed eseguire lo script (Python, Bash) |
| ctrl-tab / ctrl-shift-tab | scheda usata subito prima / percorso inverso |
| ctrl-pagedown / ctrl-pageup | scheda successiva / precedente |
| ctrl-k ctrl-left / ctrl-k ctrl-right | colonna sinistra / destra |

| Modifica | |
|---|---|
| ctrl-z / ctrl-y | annullare / ripetere |
| ctrl-/ | commentare / togliere il commento |
| ctrl-up / ctrl-down | spostare le righe in su / in giù |
| ctrl-shift-d | duplicare le righe |
| ctrl-shift-k | eliminare le righe |
| ctrl-j | unire alla riga successiva |
| prefisso e poi tab | espandere lo snippet (`env`, `class`, `def`, `for`…) |
| ctrl-space | aprire l'elenco di completamento |
| alt-shift-s | elenco degli snippet del linguaggio |

| Selezione e più cursori | |
|---|---|
| ctrl-d | parola sotto il cursore, poi anche l'occorrenza successiva |
| ctrl-k ctrl-d | saltare l'occorrenza |
| ctrl-u | togliere l'ultima selezione aggiunta |
| alt-f3 | tutte le occorrenze |
| alt-shift-up / alt-shift-down | un cursore in più sopra / sotto |
| ctrl-clic | aggiungere / togliere un cursore |
| ctrl-l | selezionare la riga |
| esc | una sola selezione (o chiudere la barra di ricerca) |

| Cerca | |
|---|---|
| ctrl-f / ctrl-h | cercare / sostituire |
| f3 / shift-f3 | successivo / precedente |
| ctrl-e | la selezione diventa il testo da cercare |
| ctrl-shift-f | cercare nei file del progetto |
| ctrl-alt-c / ctrl-alt-w / ctrl-alt-/ | opzioni: maiuscole / parola intera / regex |

| Quaderno | |
|---|---|
| ctrl-n | nuova nota, vuota o da un modello |
| alt-enter (o ctrl-clic) | seguire il collegamento `[[…]]` |
| ctrl-alt-b | note che portano qui |
| ctrl-alt-k | elenco delle attività |
| ctrl-alt-g | tabella delle schede |

## Configurazione

Un solo file, nessuna schermata di preferenze: `~/.config/inkwell/config.json`. Viene creato al primo avvio con tutte le
opzioni commentate (valori possibili e predefinito), nella lingua dell'interfaccia.

```
ik ~/.config/inkwell/config.json
```

Ogni salvataggio in Inkwell applica subito la configurazione. Lì si regolano il tema (l'elenco, con un collegamento a un
esempio di ciascuno, è all'inizio del file), il carattere, le tabulazioni, i margini, l'a capo automatico… e le
scorciatoie:

```json
"keymap": {
  "core:save": "f2",
  "tree-view:toggle": ""
}
```

I tuoi snippet: `~/.config/inkwell/snippets.json` (comando «I miei snippet» del menu Modifica, che lo crea con un
esempio), nello stesso formato di quelli di Pulsar.

## Crediti

- Snippet: pacchetti dei linguaggi di Pulsar (licenza MIT,
  [`resources/snippets/LICENSE-pulsar.md`](resources/snippets/LICENSE-pulsar.md)), tranne quelli per Ansible, scritti
  per Inkwell.
- Disegni: tratti ripresi da rough.js (MIT,
  [`resources/licenses/rough-LICENSE.txt`](resources/licenses/rough-LICENSE.txt)), carattere Virgil (OFL,
  [`resources/fonts/Virgil-LICENSE.md`](resources/fonts/Virgil-LICENSE.md)).

## Per saperne di più

Il codice, i suoi commenti e il resto della documentazione sono in francese: [`docs/CONFIG.md`](docs/CONFIG.md) (la
configurazione in dettaglio), [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md),
[`docs/CHANGELOG.md`](docs/CHANGELOG.md). Le misure di memoria e di avvio sono nel
[README francese](README.md#mesures).

Per segnalare una falla di sicurezza, usa la
[segnalazione privata](https://github.com/notpeje/inkwell/security/advisories/new) di GitHub.
