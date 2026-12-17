#!/usr/bin/env bash
# Torture d'Inkwell : un robot martèle de vraies fenêtres sur de gros projets inventés, et
# mesure réactivité, mémoire et processeur. Hors écran, sans toucher à la configuration.
#
#   scripts/torture.sh [rapide|complet|travail|repos|extremes|fuites] [minutes] [fenêtres]
#
#   rapide (défaut)  tout, environ 10 minutes ; 2 minutes de travail, 3 fenêtres
#   complet          tout, 40 minutes de travail (une heure en tout)
#   travail, repos, extremes, fuites   cette partie seulement
#
# Données (environ 1 Go) dans build/torture, effacées à la fin ; journaux dans
# build/torture-journaux. Code de sortie : 0 si tous les verdicts sont bons.
set -euo pipefail

racine="$(cd "$(dirname "$0")/.." && pwd)"
build="$racine/build"
partie="${1:-rapide}"
case "$partie" in
    rapide) minutes="${2:-2}" ;;
    complet) minutes="${2:-40}" ;;
    travail | repos | extremes | fuites) minutes="${2:-2}" ;;
    *) sed -n '2,14p' "$0"; exit 2 ;;
esac
fenetres="${3:-3}"

[ -f "$build/CMakeCache.txt" ] || cmake -S "$racine" -B "$build" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$build" --parallel --target ik_torture >/dev/null

donnees="$build/torture"
journaux="$build/torture-journaux"
if [ -e "$donnees" ]; then
    echo "$donnees existe déjà : torture en cours, ou interrompue (le supprimer alors)." >&2
    exit 1
fi
mkdir -p "$donnees" "$journaux"
pids=()
fin() {
    for p in "${pids[@]}"; do kill "$p" 2>/dev/null || true; done
    wait 2>/dev/null || true
    rm -rf "$donnees"
}
trap fin EXIT
trap 'exit 130' INT TERM

echo "Données…"
python3 "$racine/tests/torture/generer.py" "$donnees" "$fenetres"

export HOME="$donnees/home" QT_QPA_PLATFORM=offscreen
export XDG_CONFIG_HOME="$HOME/.config" XDG_STATE_HOME="$HOME/.state" XDG_CACHE_HOME="$HOME/.cache"
export XDG_DATA_HOME="$HOME/.local/share" XDG_RUNTIME_DIR="$HOME/run"

echec=0
lancer() {   # nom du journal, arguments du banc
    local journal="$journaux/$1.txt"
    shift
    "$build/tests/ik_torture" "$donnees" "$@" 2>&1 | grep -v "This plugin does not support" >"$journal"
}
montrer() {
    echo; echo "=== $1"
    grep -E '^(PROBLÈME|FUITE|VERDICT)' "$journaux/$1.txt" || echo "PROBLÈME arrêt brutal (voir le journal)"
    grep -q '^VERDICT bon' "$journaux/$1.txt" || echec=1
}
seule() { echo; echo "$1…"; lancer "$1" projet1 "$1" "$minutes" || true; montrer "$1"; }
travail() {
    echo; echo "travail : $fenetres fenêtres, $minutes min…"
    pids=()
    for i in $(seq "$fenetres"); do
        lancer "travail$i" "projet$i" travail "$minutes" cahier &
        pids+=($!)
    done
    for p in "${pids[@]}"; do wait "$p" || true; done
    pids=()
    for i in $(seq "$fenetres"); do montrer "travail$i"; done
}

case "$partie" in
    travail) travail ;;
    rapide | complet)
        travail
        minutes=2
        for p in repos extremes fuites; do seule "$p"; done ;;
    *) seule "$partie" ;;
esac
echo; echo "Journaux : $journaux"
exit "$echec"
