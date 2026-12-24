#!/usr/bin/env python3
"""Assemble docs/presentation.html, un seul fichier lisible sans réseau.

Écrits à la main : docs/presentation/modele.html (textes, style),
docs/presentation/opencode/ (exemples, vérifiés par tst_agents) et docs/presentation/captures/*.png. Repris du dépôt : commandes et raccourcis
(docs/CONFIG.md), thèmes (ThemeCatalog.cpp), version, icône, police Virgil. Dans le modèle, @@NOM@@
est une partie générée, @@EX-dossier-chemin@@ un exemple,
@@TREE-dossier@@ son arborescence et @@nom@@ la capture nom.png.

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
HERO_THEMES = ["encre", "papier", "braise", "vice"]   # proposés sous la capture du haut
TREE_NOTES = {   # commentaires des arborescences d'exemple
    "opencode.json": "réglages", "AGENTS.md": "consignes", "agents/": "un fichier par agent",
    "commands/": "tapées avec / dans opencode", "skills/": "un dossier par skill", ".opencode/": "propre au projet",
    "revue.md": "agent", "correction.md": "agent", "revue-puis-correction.md": "chef", "tests-au-vert.md": "chef"}
BANDS = ["encre", "cahier", "agents", "papier"]       # couleurs des bandes de la page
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
    """Une classe par thème de bande ; .notice suit le réglage clair ou sombre du lecteur."""
    css = {i: theme_css(themes[i]) for i in BANDS}
    return ("\n".join(f".{i}{{{css[i]}}}" for i in BANDS) + f"\n.notice{{{css['papier']}}}\n"
            f"@media(prefers-color-scheme:dark){{.notice{{{css['encre']}}}}}")


def hero_css():
    shown = ",".join(f".hero:has([value={i}]:checked) .{i}" for i in HERO_THEMES)
    return ".hero .shot img{display:none}\n" + shown + "{display:block}"


def version():
    return re.search(r"project\(.*?VERSION ([\d.]+)", read("CMakeLists.txt"), re.S)[1]


def capture(name):
    data = (SOURCE / "captures" / f"{name}.png").read_bytes()
    return "data:image/png;base64," + base64.b64encode(data).decode()


def hero(themes):
    return "".join(
        f'<img class="{i}" alt="Inkwell en thème {themes[i][0]} : arborescence, script Python '
        f'et terminal" width="1800" height="1110" src="{capture("code-" + i)}">'
        for i in HERO_THEMES)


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


def example(path):
    """Fichier à copier, coloré ; le texte copié reste exactement celui du fichier."""
    text = path.read_text(encoding="utf-8").rstrip("\n")
    if path.suffix == ".json":
        shown = re.sub(r'("[^"]*")(:?)', lambda m: f'<span class="{"k" if m[2] else "s"}">{m[1]}</span>{m[2]}',
                       html.escape(text, quote=False))
    elif text.startswith("---\n"):
        _, header, body = text.split("---\n", 2)
        header = re.sub(r"([\w]+:)( .*)?$",
                        lambda m: f'<span class="k">{m[1]}</span>'
                                  f'<span class="{effect_class(m[1], m[2])}">{html.escape(m[2] or "", quote=False)}</span>',
                        header, flags=re.M)
        shown = ('<span class="c">---</span>\n' + header + '<span class="c">---</span>\n'
                 + html.escape(body, quote=False))
    else:
        shown = html.escape(text, quote=False)
    return f'<div class="copy"><pre tabindex="0"><code>{shown}</code></pre></div>'


def tree(folder, title):
    """Arborescence d'un dossier d'exemple, telle qu'elle est dans le dépôt."""
    lines = [(f'<span class="k">{title}</span>', len(title), "")]

    def walk(directory, indent):
        # Fichiers d'abord, puis dossiers.
        entries = sorted(directory.iterdir(), key=lambda p: (p.is_dir(), p.name.lower()))
        for entry in entries:
            last = entry is entries[-1]
            branch = indent + ("└── " if last else "├── ")
            name = entry.name + ("/" if entry.is_dir() else "")
            shown = f'<span class="k">{name}</span>' if entry.is_dir() else name
            lines.append((branch + shown, len(branch + name), TREE_NOTES.get(name, "")))
            if entry.is_dir():
                walk(entry, indent + ("    " if last else "│   "))

    walk(folder, "")
    width = max(size for _, size, _ in lines) + 2
    return "<pre><code>" + "\n".join(
        shown + (" " * (width - size) + f'<span class="c"># {note}</span>' if note else "")
        for shown, size, note in lines) + "</code></pre>"


def effect_class(key, value):
    if key != "effect:":
        return "s"
    return "no" if value.strip() == "deny" else "yes"


def french_spaces(page):
    """Espaces insécables devant « : ; ? ! » et dans les guillemets, hors code, script et style."""
    parts = re.split(r"(<(pre|code|script|style)\b.*?</\2>|<[^>]*>)", page, flags=re.S)
    for i in range(0, len(parts), 3):   # texte, balise, nom de l'élément sauté
        parts[i] = re.sub(r" (?=[:;?!»])|(?<=«) ", "\u00a0", parts[i])
        parts[i + 1:i + 3] = [parts[i + 1], ""] if i + 1 < len(parts) else []
    return "".join(parts)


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
        "VERSION": version(),
        "NTHEMES": str(len(themes)),
        "NCOMMANDS": str(sum(map(len, commands.values()))),
        "VIRGIL": base64.b64encode((ROOT / "resources/fonts/Virgil.woff2").read_bytes()).decode(),
        "ICON": base64.b64encode(icon.encode()).decode(),
        "SVG": re.sub(r"<!--.*?-->", "", icon, flags=re.S).replace(
            "<svg ", '<svg aria-hidden="true" '),
    }
    for folder, title in (("partout", "~/.config/opencode/"), ("meteo", "~/meteo/")):
        root = SOURCE / "opencode" / folder
        parts["TREE-" + folder] = tree(root, title)
        for path in root.rglob("*"):
            if path.is_file():
                parts["EX-" + folder + "-" + re.sub(r"\W+", "-", str(path.relative_to(root)))] = example(path)
    template = (SOURCE / "modele.html").read_text(encoding="utf-8")
    page = re.sub(r"@@([\w-]+)@@",
                  lambda m: parts[m[1]] if m[1] in parts else capture(m[1]), french_spaces(template))
    TARGET.write_text(page, encoding="utf-8")
    print(f"{TARGET.relative_to(ROOT)} : {sum(map(len, commands.values()))} commandes, "
          f"{len(themes)} thèmes, {len(page) // 1000} Ko")


if __name__ == "__main__":
    main()
