#!/usr/bin/env bash
# Règles de CLAUDE.md qu'un grep sait vérifier, lancées par scripts/valider.sh.
# Sort en erreur en nommant chaque écart trouvé.
set -uo pipefail

racine="$(cd "$(dirname "$0")/.." && pwd)"
cd "$racine"
ecarts=0

# Mots-clés Qt : Q_SIGNALS, Q_SLOTS et Q_EMIT, jamais signals, slots ni emit.
motsCles="$(grep -rnE '^[[:space:]]*((public|private|protected)[[:space:]]+)?(signals|slots)[[:space:]]*:|\bemit\b' \
    src tests --include='*.h' --include='*.cpp')"
if [ -n "$motsCles" ]; then
    echo "Mots-clés Qt : utiliser Q_SIGNALS, Q_SLOTS et Q_EMIT :"
    echo "$motsCles"
    ecarts=1
fi

# Toute source de src/, sauf src/main.cpp, est déclarée dans inkwell_core.
while IFS= read -r source; do
    if ! grep -qE "(^|[[:space:]])${source}([[:space:]]|$)" CMakeLists.txt; then
        echo "Source absente de inkwell_core (CMakeLists.txt) : $source"
        ecarts=1
    fi
done < <(find src \( -name '*.h' -o -name '*.cpp' \) ! -path src/main.cpp | sort)

exit "$ecarts"
