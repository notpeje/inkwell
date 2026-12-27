# Inkwell

[Français](README.md) · [English](README.en.md) · **Español** · [Deutsch](README.de.md) · [Italiano](README.it.md)

Editor de código gráfico y ligero, inspirado en Pulsar/Atom, en C++20, Qt 6 Widgets y QScintilla.
Ejecutable: `ik`. Licencia GPL-3.0.

**Presentación y guía de uso: <https://notpeje.github.io/inkwell/es/>**

Sin Electron ni motor web, con dibujado por software: funciona con la pantalla en remoto (xrdp, X forwarding).

- Pestañas, árbol del proyecto con iconos, 20 temas oscuros o claros (Minuit, Encre, Papier, Dracula, Nord, Gruvbox,
  Solarized, Tokyo Night…), terminal incluido.
- Resaltado de Python, Java, C/C++, Bash, JavaScript, JSON, YAML (y Ansible), Markdown, SQL, HTML, CSS, XML,
  TOML, INI, CMake, Makefile.
- Varios cursores, operaciones con líneas, comentarios, atajos de Pulsar (se pueden cambiar).
- Buscar / reemplazar (regex), búsqueda en los archivos del proyecto con vista previa del reemplazo.
- Búsqueda aproximada de archivos (ctrl-p) y de pestañas (ctrl-b), paleta de comandos (ctrl-shift-p).
- Snippets de Pulsar (prefijo y luego Tab: `env`, `class`, `def`…, Tab entre los campos) y lista de
  autocompletado al escribir (snippets y palabras de las pestañas abiertas); los tuyos, en
  `~/.config/inkwell/snippets.json`.
- Dos archivos lado a lado: clic derecho en el árbol, «Abrir a la derecha».
- Terminal integrado a la derecha de los editores (ctrl-shift-t), en la carpeta del proyecto.
- Ejecución del script Python o Bash con un atajo (ctrl-shift-r), en el terminal.
- Archivos vigilados: se recargan si cambian en el disco, con un aviso en caso de conflicto.
- No se pierde nada: textos sin guardar recuperados tras un cierre inesperado, pestañas reabiertas al iniciar,
  archivos Latin-1 y Windows-1252 conservados en su codificación.
- Errores subrayados al escribir en Python (`ruff`) y Bash (`shellcheck`).
- Git: líneas modificadas en el margen, página para revisar, preparar y hacer commit, grafo.
- Modo cuaderno (ctrl-shift-n): notas Markdown en su propia carpeta, aparte del proyecto, que se guardan solas:
  enlaces `[[…]]` entre notas, plantillas, tablas de fichas, dibujos a mano alzada en formato Excalidraw, y
  exportación a un solo archivo cifrado con `gpg` (el cuaderno en sí vive en un disco cifrado, por ejemplo LUKS).
- Agentes de opencode (ctrl-shift-a): sus archivos, los de todos los proyectos y los del que está abierto, y cómo
  ejecutarlos en una o varias carpetas, cada uno en su terminal. Desde el código, alt-shift-a ejecuta uno en el
  proyecto abierto, junto a los archivos.
- IA opcional: comentar, explicar o revisar una selección, con cualquier API compatible con OpenAI, incluso
  local. Desactivada por defecto.
- Vista previa de Markdown a la derecha del texto, actualizada al escribir, sin conectarse a la red.
- Memoria usada, visible en la barra de estado.
- Interfaz en el idioma del sistema, o en el indicado por `"language"` en `config.json`.

## Paquetes que instalar (Debian 13 / Ubuntu)

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
                 libqscintilla2-qt6-dev libqtermwidget-dev libgl-dev qt6-l10n-tools
```

Opcional:
- `shellcheck` (paquete, se instala por defecto con el `.deb`) y `ruff` (`uv tool install ruff` o
  `pipx install ruff`): errores subrayados en Bash y en Python;
- [`opencode`](https://opencode.ai): ejecutar agentes;
- `gnupg`: exportar e importar el cuaderno en un solo archivo cifrado;
- `qt6-svg-plugins`: icono de Inkwell en la barra de título y la barra de tareas;
- `qt6-translations-l10n`: botones de los diálogos de Qt en el idioma elegido;
- `desktop-file-utils`: permite que los tests validen el archivo `.desktop`.

## Compilar

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

Opciones de CMake:
- `-DIK_BUILD_TESTS=OFF`: sin los tests (compilación más rápida);
- `-DIK_REQUIRE_TRANSLATIONS=ON`: fallar sin `qt6-l10n-tools`, en lugar de quedarse solo con el francés;
- `-DIK_LTO=ON`: optimización al enlazar;
- `-DQScintilla_ROOT=/ruta/prefijo`: QScintilla instalada fuera de las rutas habituales.

`scripts/valider.sh` encadena configuración, compilación, tests y un arranque de prueba.

## Instalar

Desde una Release de GitHub (Debian 13 / Ubuntu, amd64):

```
sudo apt install ./inkwell_X.Y.Z_amd64.deb
ik --doctor           # lo que queda por instalar (ruff, ausente en Debian 13)
```

Desde el código fuente, solo para ti (sin permisos de administrador):

```
cmake --install build --prefix ~/.local --strip
```

Para todo el sistema (`/usr/local`):

```
sudo cmake --install build --strip
```

Archivos instalados:

| Archivo | Función |
|---|---|
| `bin/ik` | el ejecutable |
| `share/applications/inkwell.desktop` | entrada «Inkwell» del menú (Desarrollo), «Abrir con» |
| `share/icons/hicolor/scalable/apps/inkwell.svg` | icono |

`--strip` quita los símbolos de depuración (binario más pequeño). Con `~/.local`, la carpeta `~/.local/bin` debe
estar en el `PATH` (en Debian/Ubuntu lo está en cuanto existe, desde el siguiente inicio de sesión). Si la
entrada no aparece enseguida en el menú: `update-desktop-database ~/.local/share/applications`.

Desinstalar: `xargs rm -v < build/install_manifest.txt` (con `sudo` delante si se instaló para todo el sistema).

## Uso

```
ik                    # abre la carpeta actual como proyecto (salvo ~ y /)
ik <carpeta>          # abre la carpeta como proyecto
ik <archivo> [...]    # abre los archivos; su carpeta pasa a ser el proyecto
ik --version
ik --doctor           # comprueba la instalación y dice qué instalar (código 1 si hay algo que hacer)
```

## Atajos principales

Son los de Pulsar en Linux. La lista completa, con el identificador de cada comando, está en la
[guía de uso](https://notpeje.github.io/inkwell/es/#raccourcis); la paleta de comandos (ctrl-shift-p) también los
muestra.

| Cambiar de aplicación | |
|---|---|
| ctrl-shift-i | código |
| ctrl-shift-n | cuaderno, y vuelta al código |
| ctrl-shift-a | agentes, y vuelta al código |

| Panel derecho, en el código | |
|---|---|
| ctrl-shift-t | mostrar / ocultar el terminal |
| alt-` (alt-²) | pasar del editor al terminal y volver |
| alt-shift-a | agente del proyecto: elegir, ejecutar, seguir |
| alt-shift-g | cambios de Git para revisar y hacer commit |
| ctrl-shift-g | grafo de Git |
| ctrl-shift-m | vista previa de Markdown |

| Archivos | |
|---|---|
| ctrl-n / ctrl-o / ctrl-shift-o | nuevo / abrir archivos / abrir una carpeta |
| ctrl-s / ctrl-shift-s | guardar / guardar como |
| ctrl-w | cerrar la pestaña |
| ctrl-p (o ctrl-t) | encontrar un archivo del proyecto; `nombre:42` abre en la línea 42 |
| ctrl-b | encontrar una pestaña abierta |
| ctrl-r / ctrl-g | ir a una función / a una línea |
| ctrl-q | salir |

| Ver | |
|---|---|
| ctrl-shift-p | paleta de comandos |
| ctrl-shift-l | elegir el lenguaje de la pestaña |
| alt-g down / alt-g up | cambio de Git siguiente / anterior |
| f8 / shift-f8 | error siguiente / anterior |
| ctrl-\ | mostrar / ocultar el árbol de archivos |
| ctrl-shift-r | guardar y ejecutar el script (Python, Bash) |
| ctrl-tab / ctrl-shift-tab | pestaña usada justo antes / en sentido inverso |
| ctrl-pagedown / ctrl-pageup | pestaña siguiente / anterior |
| ctrl-k ctrl-left / ctrl-k ctrl-right | columna izquierda / derecha |

| Editar | |
|---|---|
| ctrl-z / ctrl-y | deshacer / rehacer |
| ctrl-/ | comentar / descomentar |
| ctrl-up / ctrl-down | subir / bajar las líneas |
| ctrl-shift-d | duplicar las líneas |
| ctrl-shift-k | eliminar las líneas |
| ctrl-j | unir con la línea siguiente |
| prefijo y luego tab | desplegar el snippet (`env`, `class`, `def`, `for`…) |
| ctrl-space | abrir la lista de autocompletado |
| alt-shift-s | lista de los snippets del lenguaje |

| Selección y varios cursores | |
|---|---|
| ctrl-d | palabra bajo el cursor y luego también la aparición siguiente |
| ctrl-k ctrl-d | saltar la aparición |
| ctrl-u | quitar la última selección añadida |
| alt-f3 | todas las apariciones |
| alt-shift-up / alt-shift-down | un cursor más arriba / abajo |
| ctrl-clic | añadir / quitar un cursor |
| ctrl-l | seleccionar la línea |
| esc | una sola selección (o cerrar la barra de búsqueda) |

| Buscar | |
|---|---|
| ctrl-f / ctrl-h | buscar / reemplazar |
| f3 / shift-f3 | siguiente / anterior |
| ctrl-e | la selección pasa a ser el patrón |
| ctrl-shift-f | buscar en los archivos del proyecto |
| ctrl-alt-c / ctrl-alt-w / ctrl-alt-/ | opciones: mayúsculas / palabra completa / regex |

| Cuaderno | |
|---|---|
| ctrl-n | nueva nota, vacía o a partir de una plantilla |
| alt-enter (o ctrl-clic) | seguir el enlace `[[…]]` |
| ctrl-alt-b | notas que llevan aquí |
| ctrl-alt-k | lista de tareas |
| ctrl-alt-g | tabla de fichas |

## Configuración

Un solo archivo, sin pantalla de preferencias: `~/.config/inkwell/config.json`. Se crea la primera vez que se
inicia, con todas las opciones comentadas (valores posibles y por defecto), en el idioma de la interfaz.

```
ik ~/.config/inkwell/config.json
```

Cada vez que lo guardas en Inkwell, la configuración se aplica al instante. Ahí se ajustan el tema (la lista, con
un enlace a un ejemplo de cada uno, está al principio del archivo), la fuente, las tabulaciones, los márgenes, el
ajuste de línea… y los atajos:

```json
"keymap": {
  "core:save": "f2",
  "tree-view:toggle": ""
}
```

Tus propios snippets: `~/.config/inkwell/snippets.json` (comando «Mis snippets» del menú Editar, que lo crea con
un ejemplo), con el mismo formato que los de Pulsar.

## Créditos

- Snippets: paquetes de lenguajes de Pulsar (licencia MIT,
  [`resources/snippets/LICENSE-pulsar.md`](resources/snippets/LICENSE-pulsar.md)), salvo los de Ansible, escritos
  para Inkwell.
- Dibujos: trazos adaptados de rough.js (MIT,
  [`resources/licenses/rough-LICENSE.txt`](resources/licenses/rough-LICENSE.txt)), fuente Virgil (OFL,
  [`resources/fonts/Virgil-LICENSE.md`](resources/fonts/Virgil-LICENSE.md)).

## Para saber más

El código, sus comentarios y el resto de la documentación están en francés: [`docs/CONFIG.md`](docs/CONFIG.md)
(la configuración en detalle), [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md),
[`docs/CHANGELOG.md`](docs/CHANGELOG.md). Las medidas de memoria y de arranque están en el
[README en francés](README.md#mesures).

Para avisar de un fallo de seguridad, usa el
[aviso privado](https://github.com/notpeje/inkwell/security/advisories/new) de GitHub.
