#!/usr/bin/env bash
# Mesures d'Inkwell : temps de démarrage et mémoire avec 5 fichiers ouverts.
#
#   scripts/mesurer.sh [binaire]        (défaut : build/ik)
#
# Écran : celui de la session ($DISPLAY), sinon la plateforme Qt hors écran.
# Démarrage : médiane de 10 lancements « --quit-after-start » (fenêtre affichée,
# 5 fichiers chargés), à froid exclu (un premier lancement réchauffe le cache disque).
# Mémoire : ik reste ouvert 3 s avec les 5 fichiers, puis on lit /proc :
#   RSS = mémoire résidente (ce qu'affiche l'indicateur de la barre d'état),
#   PSS = RSS avec les bibliothèques partagées divisées entre les processus qui les
#         utilisent (part réelle d'Inkwell quand d'autres applis Qt tournent).
# Objectif de la feuille de route : moins de 50 Mo.
set -euo pipefail

racine="$(cd "$(dirname "$0")/.." && pwd)"
ik="${1:-$racine/build/ik}"
[ -x "$ik" ] || { echo "Binaire introuvable : $ik (compiler d'abord)" >&2; exit 1; }

if [ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    export QT_QPA_PLATFORM=offscreen
fi
plateforme="${QT_QPA_PLATFORM:-écran de la session}"

# 5 fichiers de langages différents, pris dans le dépôt.
fichiers=(
    "$racine/src/app/MainWindow.cpp"
    "$racine/src/app/MainWindow.h"
    "$racine/CMakeLists.txt"
    "$racine/docs/CONFIG.md"
    "$racine/scripts/valider.sh"
)

# --- Temps de démarrage -------------------------------------------------------
"$ik" --quit-after-start "${fichiers[@]}" >/dev/null 2>&1   # réchauffe le cache
temps=()
for _ in $(seq 10); do
    debut=$(date +%s%N)
    "$ik" --quit-after-start "${fichiers[@]}" >/dev/null 2>&1
    fin=$(date +%s%N)
    temps+=($(( (fin - debut) / 1000000 )))
done
mediane=$(printf '%s\n' "${temps[@]}" | sort -n | sed -n 5p)

# --- Mémoire ------------------------------------------------------------------
"$ik" "${fichiers[@]}" >/dev/null 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
sleep 3
rss=$(awk '/^VmRSS:/ {print $2}' "/proc/$pid/status")
pss=$(awk '/^Pss:/ {print $2}' "/proc/$pid/smaps_rollup")
kill "$pid"
wait "$pid" 2>/dev/null || true
trap - EXIT

mo() { awk -v k="$1" 'BEGIN { printf "%.1f", k / 1024 }'; }

echo "Inkwell $("$ik" --version 2>/dev/null | awk '{print $NF}') — plateforme : $plateforme"
echo "Démarrage (5 fichiers, médiane de 10) : ${mediane} ms   [$(printf '%s ' "${temps[@]}")ms]"
echo "Mémoire avec 5 fichiers : RSS $(mo "$rss") Mo, PSS $(mo "$pss") Mo (objectif < 50 Mo)"
