#!/usr/bin/env bash
# Remet les fichiers de traduction à jour d'après les textes du code, et dit ce qui reste à traduire.
#
#   scripts/traductions.sh            toutes les langues
#   scripts/traductions.sh pt         ajoute une langue (translations/ik_pt.ts)
#
# Demande lupdate (paquet qt6-l10n-tools). Les traductions s'écrivent avec Qt Linguist ou un éditeur.
set -euo pipefail
cd "$(dirname "$0")/.."

lupdate="${LUPDATE:-/usr/lib/qt6/bin/lupdate}"
[ -x "$lupdate" ] || { echo "traductions : installer le paquet qt6-l10n-tools." >&2; exit 2; }
mkdir -p translations
fichiers=(translations/ik_*.ts)
[ -e "${fichiers[0]}" ] || fichiers=()
if [ $# -gt 0 ]; then fichiers=("translations/ik_$1.ts"); fi
[ ${#fichiers[@]} -gt 0 ] || { echo "traductions : aucune langue." >&2; exit 1; }

for ts in "${fichiers[@]}"; do
    langue="$(basename "$ts" .ts)"
    "$lupdate" -silent -no-obsolete -locations none -source-language fr -target-language "${langue#ik_}" src -ts "$ts" 2>/dev/null
    echo "$ts : $(grep -c 'type="unfinished"' "$ts" || true) à traduire"
done
