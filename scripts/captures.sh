#!/usr/bin/env bash
# Refait les captures de la page de présentation avec le vrai ik, hors écran, sur le projet et
# le cahier de démonstration (tests/captures/demo). Seules celles dont l'écran a changé sont
# réécrites dans docs/presentation/captures ; leurs noms sont affichés.
#
#   scripts/captures.sh [--langue en] [scène…]      français et toutes les scènes par défaut
#
# Autre langue : démonstration traduite d'après tests/captures/demo.<langue>.json, images dans
# docs/presentation/<langue>/captures.
#
# Demande bubblewrap : le dossier personnel montré est un faux /home/lea, le vrai n'est ni lu ni
# visible. D'une machine à l'autre, polices et version de Qt suffisent à changer les images.
set -euo pipefail

racine="$(cd "$(dirname "$0")/.." && pwd)"
build="${IK_BUILD:-$racine/build}"
langue=fr
if [ "${1:-}" = --langue ]; then langue="$2"; shift 2; fi
demo="$racine/tests/captures/demo"
images="$racine/docs/presentation/captures"
exemples="$racine/docs/presentation/opencode"
if [ "$langue" != fr ]; then
    images="$racine/docs/presentation/$langue/captures"
    exemples="$racine/docs/presentation/$langue/opencode"
fi
command -v bwrap >/dev/null || { echo "captures : installer le paquet bubblewrap." >&2; exit 2; }

[ -f "$build/CMakeCache.txt" ] || cmake -S "$racine" -B "$build" -DCMAKE_BUILD_TYPE=Release >/dev/null
sortie="$(cmake --build "$build" --parallel --target ik_captures 2>&1)" || { echo "$sortie" >&2; exit 1; }

travail="$(mktemp -d)"
trap 'rm -rf "$travail"' EXIT
cp "$build/tests/ik_captures" "$travail/"
meteo=meteo cahier=cahier rapport=meteo/rapport.py echelle=echelle
if [ "$langue" != fr ]; then
    python3 "$racine/tests/captures/traduire.py" "$demo" "$demo.$langue.json" "$travail/demo"
    demo="$travail/demo"
    # shellcheck disable=SC1091
    . "$demo/noms.sh"   # meteo, cahier, rapport, echelle dans cette langue
fi

# Dossier personnel neuf pour chaque scène : rien ne passe de l'une à l'autre.
preparer() {
    rm -rf "$travail/home"
    mkdir -p "$travail/home/$meteo"
    cp -r "$demo/cahier" "$travail/home/$cahier"
    if [ -f "$demo/mots.json" ]; then cp "$demo/mots.json" "$travail/home/"; fi
    mkdir -p "$travail/home/.config"
    # Les exemples de la page ; plus bas, ceux du projet, pour la seule scène qui les montre.
    cp -r "$exemples/partout" "$travail/home/.config/opencode"
    cp "$demo/faux-opencode" "$travail/home/faux-opencode"
    printf '%s\n' "PS1='\[\e[34m\]\W\[\e[0m\] \\$ '" > "$travail/home/.bashrc"
    local git=(env GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null git -C "$travail/home/$meteo")
    "${git[@]}" init -q -b main
    "${git[@]}" fast-import --quiet < "$demo/meteo.fast-export"
    "${git[@]}" reset -q --hard main
    # Une modification en cours, à montrer dans la marge et dans l'arborescence.
    sed -i "s/$echelle=2/$echelle=1/" "$travail/home/$meteo/$rapport"
    if [ "${1:-}" = agents ]; then cp -r "$exemples/meteo/." "$travail/home/$meteo/"; fi
}

isoler() {
    env -i PATH=/usr/bin:/bin LANG="${LANG:-C.UTF-8}" HOME=/home/lea SHELL=/bin/bash IK_CAPTURES=1 IK_LANGUE="$langue" \
        QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1.5 \
        timeout 60 bwrap --unshare-all --die-with-parent --ro-bind / / --dev /dev --proc /proc \
        --tmpfs /home --bind "$travail/home" /home/lea \
        --tmpfs /mnt --ro-bind "$travail/ik_captures" /mnt/ik_captures --bind "$images" /mnt/images \
        --chdir /home/lea /mnt/ik_captures "$@"
}

mkdir -p "$images"
preparer
if [ $# -gt 0 ]; then scenes=("$@"); else mapfile -t scenes < <(isoler --liste); fi
[ ${#scenes[@]} -gt 0 ] || { echo "captures : aucune scène." >&2; exit 1; }
changees=0 echecs=0
for scene in "${scenes[@]}"; do
    preparer "$scene"
    code=0
    isoler "$scene" "/mnt/images/$scene.png" 2>"$travail/erreurs" || code=$?
    case $code in
        0) ;;
        10) echo "changée : $scene"; changees=$((changees + 1)) ;;
        *) echo "échec : $scene (code $code)" >&2; tail -3 "$travail/erreurs" >&2; echecs=$((echecs + 1)) ;;
    esac
done
echo "${#scenes[@]} captures, $changees changées, $echecs en échec"
[ "$echecs" -eq 0 ]
