#!/usr/bin/env python3
"""Traduit la démonstration des captures (lancé par scripts/captures.sh).

  traduire.py DEMO TRADUCTION.json DESTINATION

« textes » : français -> traduction, appliqués en une passe, les plus longs d'abord, à des mots
entiers, dans les fichiers, leurs noms et l'historique Git ; « mots » : noms que les scènes emploient.
"""
import json
import re
import shutil
import sys
from pathlib import Path


def main():
    source, dictionary, target = map(Path, sys.argv[1:4])
    data = json.loads(dictionary.read_text(encoding="utf-8"))
    texts, words = data["textes"], data["mots"]
    pattern = re.compile("|".join(
        (r"(?<!\w)" if key[0].isalnum() else "") + re.escape(key) + (r"(?!\w)" if key[-1].isalnum() else "")
        for key in sorted(texts, key=len, reverse=True)))
    used = set()

    def translate(text):
        def found(m):
            used.add(m[0])
            return texts[m[0]]
        return pattern.sub(found, text)

    def history(raw):
        """fast-export : la taille annoncée par « data N » suit le texte traduit."""
        out, at = b"", 0
        while at < len(raw):
            end = raw.index(b"\n", at) + 1
            line = raw[at:end].decode()
            at = end
            if m := re.fullmatch(r"data (\d+)\n", line):
                size = int(m[1])
                body = translate(raw[at:at + size].decode()).encode()
                at += size
                out += b"data %d\n" % len(body) + body
            else:
                out += translate(line).encode()
        return out

    shutil.rmtree(target, ignore_errors=True)
    for path in source.rglob("*"):
        if path.is_dir():
            continue
        new = target / translate(str(path.relative_to(source)))
        # Les dossiers cherchés par captures.sh gardent leur nom ici.
        if path.relative_to(source).parts[0] == "cahier":
            new = target / "cahier" / translate(str(path.relative_to(source / "cahier")))
        elif len(path.relative_to(source).parts) == 1:
            new = target / path.name
        new.parent.mkdir(parents=True, exist_ok=True)
        raw = path.read_bytes()
        new.write_bytes(history(raw) if path.suffix == ".fast-export" else translate(raw.decode()).encode())
        shutil.copymode(path, new)
    (target / "mots.json").write_text(json.dumps(words, ensure_ascii=False), encoding="utf-8")
    meteo = words["meteo"]
    (target / "noms.sh").write_text(
        f"meteo={meteo} cahier={words['/cahier'].strip('/')} rapport={meteo}/{words['rapport.py']} "
        f"echelle={words['echelle']}\n", encoding="utf-8")
    if unused := set(texts) - used:
        sys.exit("traduire : textes absents de la démonstration : " + " | ".join(sorted(unused)))


if __name__ == "__main__":
    main()
