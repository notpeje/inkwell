#!/usr/bin/env python3
"""Assemble docs/presentation.html, un seul fichier lisible sans réseau, et le site en toutes les langues.

  scripts/presentation.py                  docs/presentation.html (français)
  scripts/presentation.py --site DOSSIER   le site : français à la racine, les autres dans DOSSIER/<langue>/
  scripts/presentation.py --verifier       n'écrit rien ; échoue s'il manque une traduction
  scripts/presentation.py --manquants LANGUE   textes français encore sans traduction, en JSON

Écrits à la main : docs/presentation/modele.html (textes, style),
docs/presentation/opencode/ (exemples, vérifiés par tst_agents) et docs/presentation/captures/*.png. Repris du dépôt : commandes et raccourcis
(docs/CONFIG.md), thèmes (ThemeCatalog.cpp), version, icône, police Virgil. Dans le modèle, @@NOM@@
est une partie générée, @@EX-dossier-chemin@@ un exemple,
@@TREE-dossier@@ son arborescence et @@nom@@ la capture nom.png.

Autres langues : docs/presentation/<langue>/, avec textes.json (chaque phrase du modèle et chaque effet de
commande, français -> traduction), opencode/ (les mêmes exemples traduits) et captures/. Le modèle reste
unique : une phrase changée en français demande sa nouvelle traduction.

S'arrête sans rien écrire si une commande du code manque dans docs/CONFIG.md.
"""
import argparse
import base64
import html
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "docs/presentation"
TARGET = ROOT / "docs/presentation.html"
HERO_THEMES = ["minuit", "papier", "braise", "vice"]   # proposés sous la capture du haut
TREE_NOTES = {   # commentaires des arborescences d'exemple
    "opencode.json": "réglages", "AGENTS.md": "consignes", "agents/": "un fichier par agent",
    "commands/": "tapées avec / dans opencode", "skills/": "un dossier par skill", ".opencode/": "propre au projet",
    "revue.md": "agent", "correction.md": "agent", "revue-puis-correction.md": "chef", "tests-au-vert.md": "chef"}
SITE = "https://notpeje.github.io/inkwell/"
LOCALES = {"fr": "fr_FR", "en": "en_GB", "es": "es_ES", "de": "de_DE", "it": "it_IT"}
BANDS = ["minuit", "chocolat", "sous-bois", "papier"]   # couleurs des bandes de la page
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
            f"@media(prefers-color-scheme:dark){{.notice{{{css['minuit']}}}}}")


def hero_css():
    shown = ",".join(f".hero:has([value={i}]:checked) .{i}" for i in HERO_THEMES)
    return ".hero .shot img{display:none}\n" + shown + "{display:block}"


def version():
    return re.search(r"project\(.*?VERSION ([\d.]+)", read("CMakeLists.txt"), re.S)[1]


class Language:
    """Textes d'une langue ; le français se traduit par lui-même."""

    def __init__(self, code):
        self.code = code
        self.folder = SOURCE if code == "fr" else SOURCE / code
        data = {} if code == "fr" else json.loads((self.folder / "textes.json").read_text(encoding="utf-8"))
        self.texts = data.get("textes", {})
        self.names = data.get("noms", {})       # fichiers d'exemple : nom français -> nom traduit
        self.keys = data.get("touches", {})     # nom français d'une touche -> traduit
        self.others = data.get("autres", [])    # remplacements bruts : code, script de la page
        self.missing = []
        self.used = set()

    def text(self, french):
        if self.code == "fr":
            return french
        key = " ".join(french.split())
        if key not in self.texts:
            if key not in self.missing:
                self.missing.append(key)
            return french
        self.used.add(key)
        return self.texts[key]

    def url(self):
        return SITE if self.code == "fr" else f"{SITE}{self.code}/"


def languages():
    return ["fr"] + [c for c in LOCALES if (SOURCE / c / "textes.json").exists()]


def has_words(fragment):
    """Reste-t-il des mots une fois ôtés les touches, le code et les balises ?"""
    fragment = re.sub(r"<(kbd|code)\b.*?</\1>|<[^>]*>|@@[\w-]+@@|&\w+;", " ", fragment, flags=re.S)
    return re.search(r"[^\W\d_]{2,}", fragment) is not None


def translate_template(template, language):
    """Traduit le modèle phrase par phrase : contenu des éléments de texte, attributs, commentaires du code."""
    if language.code == "fr":
        return template
    head, style, rest = re.split(r"(<style>.*?</style>)", template, flags=re.S)

    def attribute(m):
        return m[1] + html.escape(language.text(html.unescape(m[2])), quote=True) + '"' if has_words(m[2]) else m[0]

    def element(m):
        opening, tag, inner = m[1], m[2], m[3]
        return opening + language.text(inner) + f"</{tag}>" if has_words(inner) else m[0]

    def translate(part):
        part = re.sub(r"<!--.*?-->\n?", "", part, flags=re.S)
        part = re.sub(r'((?:alt|aria-label|placeholder)=")([^"]*)"', attribute, part)
        part = re.sub(r'(<meta (?:name="description"|property="og:(?:title|description|image:alt)") content=")([^"]*)"',
                      attribute, part)
        part = re.sub(r'(<nav\b[^>]*>)(.*?)(</nav>)', lambda m: m[1] + re.sub(
            r"(<(a)\b[^>]*>)(.*?)</\2>", element, m[2]) + m[3], part, flags=re.S)
        part = re.sub(r"(<(title|h[1-4]|p|li|th|td|dd|figcaption|legend)\b[^>]*>)"
                      r"((?:(?!<(?:p|li|td|ul|ol|table|div|pre)\b).)*?)</\2>", element, part, flags=re.S)
        part = re.sub(r'(<p class="file"><code>)(.*?)(</code>)', lambda m: m[1] + "/".join(
            language.names.get(piece, piece) for piece in m[2].split("/")) + m[3], part)
        part = re.sub(r'(<(label) for="f">)(.*?)</label>', element, part)
        part = re.sub(r'(<(span) class="c">)(.*?)</span>', element, part)
        return part

    page = translate(head) + style + translate(rest)
    page = re.sub(r"<kbd>(.*?)</kbd>", lambda m: "<kbd>" + translate_keys(m[1], language) + "</kbd>", page)
    for old, new in language.others:
        if old not in page:
            sys.exit(f"presentation : {language.code}, « {old} » (autres) n'est plus dans le modèle")
        page = page.replace(old, new)
    return page


def translate_keys(keys, language):
    return re.sub(r"[^\W\d_]+", lambda m: language.keys.get(m[0], m[0]), keys)


def capture(name, language):
    data = (language.folder / "captures" / f"{name}.png").read_bytes()
    return "data:image/png;base64," + base64.b64encode(data).decode()


def hero(themes, language):
    alt = language.text("Inkwell en thème %s : arborescence, script Python et terminal")
    return "".join(
        f'<img class="{i}" alt="{html.escape(alt % themes[i][0])}" width="1800" height="1110" '
        f'src="{capture("code-" + i, language)}">'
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


def command_rows(commands, language):
    groups = {}
    for menu in MENUS:
        for command in commands.get(menu, []):
            groups.setdefault(group_of(menu, command[0]), []).append(command)
    rows = ""
    for group, items in groups.items():
        rows += f'<tr class="h"><td colspan="3">{language.text(group)}</td></tr>\n'
        for command_id, keys, effect in items:
            shown = "".join(f"<kbd>{html.escape(k.replace(chr(92) + '`', '`'))}</kbd>"
                            for k in keys) or language.text("palette")
            rows += (f'<tr><td><div class="keyset">{shown}</div></td><td>{effect_html(language.text(effect))}</td>'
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


def tree(folder, title, language):
    """Arborescence d'un dossier d'exemple, telle qu'elle est dans le dépôt."""
    notes = {language.names.get(name.strip("/"), name.strip("/")) + ("/" if name.endswith("/") else ""): note
             for name, note in TREE_NOTES.items()}
    lines = [(f'<span class="k">{title}</span>', len(title), "")]

    def walk(directory, indent):
        # Fichiers d'abord, puis dossiers.
        entries = sorted(directory.iterdir(), key=lambda p: (p.is_dir(), p.name.lower()))
        for entry in entries:
            last = entry is entries[-1]
            branch = indent + ("└── " if last else "├── ")
            name = entry.name + ("/" if entry.is_dir() else "")
            shown = f'<span class="k">{name}</span>' if entry.is_dir() else name
            lines.append((branch + shown, len(branch + name), language.text(notes[name]) if name in notes else ""))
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


def language_links(current):
    links = "".join(f'<a href="{Language(c).url()}" hreflang="{c}" lang="{c}"'
                    + (' aria-current="page"' if c == current.code else "") + f">{c.upper()}</a>"
                    for c in languages())
    return f'<div class="langs">{links}</div>' if len(languages()) > 1 else ""


def examples(language):
    """Exemples d'agents : la clé vient du nom français, le contenu de la langue."""
    parts = {}
    french = {new: old for old, new in language.names.items()}
    for folder in ("partout", "meteo"):
        title = "~/.config/opencode/" if folder == "partout" else f"~/{language.names.get('meteo', 'meteo')}/"
        root = language.folder / "opencode" / folder
        parts["TREE-" + folder] = tree(root, title, language)
        for path in root.rglob("*"):
            if path.is_file():
                name = "/".join(french.get(p, p) for p in path.relative_to(root).parts)
                parts["EX-" + folder + "-" + re.sub(r"\W+", "-", name)] = example(path)
    return parts


def build(language, themes, commands, with_images=True):
    icon = read("resources/icons/inkwell.svg")
    parts = {
        "LANG": language.code,
        "LOCALE": LOCALES[language.code],
        "URL": language.url(),
        "ALTERNATES": "\n".join(f'<link rel="alternate" hreflang="{c}" href="{Language(c).url()}">'
                                for c in languages()),
        "LANGS": language_links(language),
        "VARS": page_css(themes),
        "HEROCSS": hero_css(),
        "HERO": hero(themes, language) if with_images else language.text(
            "Inkwell en thème %s : arborescence, script Python et terminal"),
        "SWATCHES": swatches(themes),
        "KEYS": command_rows(commands, language),
        "VERSION": version(),
        "NTHEMES": str(len(themes)),
        "NCOMMANDS": str(sum(map(len, commands.values()))),
        "VIRGIL": base64.b64encode((ROOT / "resources/fonts/Virgil.woff2").read_bytes()).decode(),
        "ICON": base64.b64encode(icon.encode()).decode(),
        "SVG": re.sub(r"<!--.*?-->", "", icon, flags=re.S).replace(
            "<svg ", '<svg aria-hidden="true" '),
    }
    parts |= examples(language)
    template = translate_template((SOURCE / "modele.html").read_text(encoding="utf-8"), language)
    if language.code == "fr":
        template = french_spaces(template)

    def part(m):
        if m[1] in parts:
            return parts[m[1]]
        if m[1].startswith(("EX-", "TREE-")):
            sys.exit(f"presentation : {language.code}, exemple absent : {m[1]}")
        return capture(m[1], language) if with_images else ""

    return re.sub(r"@@([\w-]+)@@", part, template)


def check(language):
    """Arrête tout s'il manque une traduction, ou s'il en reste une qui ne sert plus."""
    if language.missing:
        sys.exit(f"presentation : {language.code}, {len(language.missing)} textes sans traduction :\n  "
                 + "\n  ".join(language.missing[:20]))
    if unused := [t for t in language.texts if t not in language.used]:
        sys.exit(f"presentation : {language.code}, traductions qui ne servent plus :\n  " + "\n  ".join(unused[:20]))


def main():
    parser = argparse.ArgumentParser(description="Assemble la page de présentation.")
    parser.add_argument("--site", type=Path, metavar="DOSSIER")
    parser.add_argument("--verifier", action="store_true")
    parser.add_argument("--manquants", metavar="LANGUE")
    args = parser.parse_args()
    themes = load_themes()
    commands = load_commands()

    if args.manquants:
        language = Language(args.manquants)
        build(language, themes, commands, with_images=False)
        print(json.dumps(language.missing, ensure_ascii=False, indent=1))
        return
    if args.verifier or args.site:
        pages = {}
        for code in languages():
            language = Language(code)
            pages[code] = build(language, themes, commands, with_images=not args.verifier)
            check(language)
        if args.verifier:
            print("Page complète : " + ", ".join(pages))
            return
        for code, page in pages.items():
            folder = args.site if code == "fr" else args.site / code
            folder.mkdir(parents=True, exist_ok=True)
            (folder / "index.html").write_text(page, encoding="utf-8")
            print(f"{folder / 'index.html'} : {len(page) // 1000} Ko")
        return
    page = build(Language("fr"), themes, commands)
    TARGET.write_text(page, encoding="utf-8")
    print(f"{TARGET.relative_to(ROOT)} : {sum(map(len, commands.values()))} commandes, "
          f"{len(themes)} thèmes, {len(page) // 1000} Ko")


if __name__ == "__main__":
    main()
