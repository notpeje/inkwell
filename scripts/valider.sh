#!/usr/bin/env bash
# Validation locale d'Inkwell : configure, compile, lance les tests et un démarrage
# à blanc hors écran. Si tout réussit, écrit tests/local.valide avec l'empreinte
# des sources validées (lue par le hook `.claude/hooks/validation.sh`).
set -euo pipefail

racine="$(cd "$(dirname "$0")/.." && pwd)"
build="$racine/build"
cd "$racine"

"$racine/scripts/regles.sh"

generateur=()
command -v ninja >/dev/null && [ ! -f "$build/Makefile" ] && generateur=(-G Ninja)

cmake -S . -B "$build" "${generateur[@]}" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --parallel
QT_QPA_PLATFORM=offscreen ctest --test-dir "$build" --output-on-failure
QT_QPA_PLATFORM=offscreen timeout 20 "$build/ik" --quit-after-start "$racine" >/dev/null

empreinte="$("$racine/scripts/empreinte.sh")"
printf 'date: %s\nempreinte: %s\n' "$(date +%F)" "$empreinte" > tests/local.valide
echo "Validation réussie ($empreinte)"
