#!/usr/bin/env python3
"""Assemble docs/presentation.html, un seul fichier lisible sans réseau.

Écrits à la main : docs/presentation/modele.html (textes, style) et
docs/presentation/captures/*.png. Repris du dépôt : commandes et raccourcis
(docs/CONFIG.md), thèmes (ThemeCatalog.cpp), icône. Dans le modèle, @@NOM@@
est une partie générée et @@nom@@ la capture nom.png.

S'arrête sans rien écrire si une commande du code manque dans docs/CONFIG.md.
"""
import base64
import html
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "docs/presentation"
TARGET = ROOT / "docs/presentation.html"
PAGE_THEMES = ["encre", "papier", "braise", "vice"]   # proposés en haut de la page
MENUS = ["Fichier", "Édition", "Sélection", "Rechercher", "Affichage", "—"]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def load_themes():
    """Thèmes du catalogue : id -> (nom, couleurs, sombre)."""
    source = read("src/editor/ThemeCatalog.cpp")
    themes = {}
    for m in re.finditer(r'\.id = "([\w-]+)", \.name = "([^"]+)"(.*?)\.ansi', source, re.S):
        colors = dict(re.findall(r"\.(\w+) = 0x([0-9a-f]{6})", m[3]))
        themes[m[1]] = (m[2], colors, ".dark = true" in m[3])
    if len(themes) != source.count('.id = "'):
        sys.exit("presentation : des thèmes de ThemeCatalog.cpp n'ont pas été reconnus")
    return themes


def load_commands():
    """Commandes de CONFIG.md : menu -> [(identifiant, touches, effet)]."""
    commands = {}
    for line in read("docs/CONFIG.md").split("### Commandes")[1].splitlines():
        m = re.match(r"\| `([\w-]+:[\w-]+)` \| (.*?) ?\| (\w+|—) \| (.*) \|$", line)
        if m:
            keys = re.findall(r"`((?:\\`|[^`])+)`", m[2])
            commands.setdefault(m[3], []).append((m[1], keys, m[4]))
    documented = {c[0] for group in commands.values() for c in group}
    in_code = set()
    for path in (ROOT / "src").rglob("*.cpp"):
        in_code |= set(re.findall(r'"([a-z-]+:[a-z0-9-]+)"', path.read_text(encoding="utf-8")))
    if missing := sorted(in_code - documented):
        sys.exit("presentation : absentes de docs/CONFIG.md : " + ", ".join(missing))
    if unknown := set(commands) - set(MENUS):
        sys.exit("presentation : menus inconnus dans docs/CONFIG.md : " + ", ".join(unknown))
    return commands


def theme_css(theme):
    _, c, dark = theme
    return (f"color-scheme:{'dark' if dark else 'light'};--win:#{c['windowBackground']};"
            f"--panel:#{c['panelBackground']};--bg:#{c['background']};--fg:#{c['foreground']};"
            f"--dim:color-mix(in srgb,#{c['comment']} 80%,#{c['foreground']});"
            f"--key:#{c['keyword']};--str:#{c['string']};--hl:#{c['highlight']};"
            f"--line:color-mix(in srgb,#{c['foreground']} 14%,transparent)")


def page_css(themes):
    css = {i: theme_css(themes[i]) for i in PAGE_THEMES}
    return (f":root{{{css['papier']}}}\n"
            f"@media(prefers-color-scheme:dark){{:root{{{css['encre']}}}}}\n"
            + "\n".join(f":root[data-theme={i}]{{{css[i]}}}" for i in PAGE_THEMES))


def hero_css():
    shown = ",".join(f":root[data-theme={i}] .hero .shot img.{i}" for i in PAGE_THEMES)
    return (".hero .shot img.papier{display:block}\n"
            "@media(prefers-color-scheme:dark){.hero .shot img.papier{display:none}"
            ".hero .shot img.encre{display:block}}\n"
            ":root[data-theme] .hero .shot img{display:none}\n" + shown + "{display:block}")


def capture(name):
    data = (SOURCE / "captures" / f"{name}.png").read_bytes()
    return "data:image/png;base64," + base64.b64encode(data).decode()


def hero(themes):
    return "".join(
        f'<img class="{i}" alt="Inkwell en thème {themes[i][0]} : arborescence, script Python '
        f'et terminal" width="1800" height="1110" src="{capture("code-" + i)}">'
        for i in PAGE_THEMES)


def swatches(themes):
    items = ""
    for theme_id, (name, c, _) in themes.items():
        dots = "".join(f'<i style="background:#{c[k]}"></i>'
                       for k in ("keyword", "string", "number", "definition"))
        items += (f'<li style="background:#{c["background"]};color:#{c["foreground"]}">'
                  f"{name}<code>{theme_id}</code>{dots}</li>")
    return items


def effect_html(text):
    """Effet d'une commande : le code entre accents graves, le reste échappé."""
    text = html.escape(text, quote=False).replace("\\`", "\x01")
    text = text.replace("```` ```python ````", "<code>\x02python</code>")
    text = re.sub(r"`([^`]+)`", r"<code>\1</code>", text)
    return text.replace("\x01", "`").replace("\x02", "```")


def group_of(menu, command_id):
    if menu == "—":
        return "IA"
    if menu == "Affichage" and command_id.startswith("git"):
        return "Git"
    if menu == "Affichage" and command_id.startswith("notebook:"):
        return "Cahier"
    return menu


def command_rows(commands):
    groups = {}
    for menu in MENUS:
        for command in commands.get(menu, []):
            groups.setdefault(group_of(menu, command[0]), []).append(command)
    rows = ""
    for group, items in groups.items():
        rows += f'<tr class="h"><td colspan="3">{group}</td></tr>\n'
        for command_id, keys, effect in items:
            shown = "".join(f"<kbd>{html.escape(k.replace(chr(92) + '`', '`'))}</kbd>"
                            for k in keys) or "palette"
            rows += (f'<tr><td><div class="keyset">{shown}</div></td><td>{effect_html(effect)}</td>'
                     f'<td><code>{command_id.replace(":", ":<wbr>")}</code></td></tr>\n')
    return rows


def main():
    themes = load_themes()
    commands = load_commands()
    icon = read("resources/icons/inkwell.svg")
    parts = {
        "VARS": page_css(themes),
        "HEROCSS": hero_css(),
        "HERO": hero(themes),
        "SWATCHES": swatches(themes),
        "KEYS": command_rows(commands),
        "ICON": base64.b64encode(icon.encode()).decode(),
        "SVG": re.sub(r"<!--.*?-->", "", icon, flags=re.S).replace(
            "<svg ", '<svg aria-hidden="true" '),
    }
    template = (SOURCE / "modele.html").read_text(encoding="utf-8")
    page = re.sub(r"@@([\w-]+)@@",
                  lambda m: parts[m[1]] if m[1] in parts else capture(m[1]), template)
    TARGET.write_text(page, encoding="utf-8")
    print(f"{TARGET.relative_to(ROOT)} : {sum(map(len, commands.values()))} commandes, "
          f"{len(themes)} thèmes, {len(page) // 1000} Ko")


if __name__ == "__main__":
    main()
