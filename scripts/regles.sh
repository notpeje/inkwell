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

# Agents de Claude Code : en-tête complet, et rien pour écrire ni lancer chez les rôles en lecture seule.
# AGENTS_DIR permet d'essayer la règle sur un autre dossier.
lectureSeule=" relecteur chasseur auditeur "
sansBash=" traducteur "
for agent in "${AGENTS_DIR:-.claude/agents}"/*.md; do
    [ -e "$agent" ] || continue
    # En-tête : entre la première ligne « --- » et la suivante.
    entete="$(awk 'NR == 1 && $0 != "---" { exit } NR > 1 && $0 == "---" { exit } NR > 1 { print }' "$agent")"
    for cle in name description model tools; do
        if ! grep -qE "^${cle}:[[:space:]]*[^[:space:]]" <<<"$entete"; then
            echo "Agent sans « $cle » dans son en-tête : $agent"
            ecarts=1
        fi
    done
    nom="$(sed -n 's/^name:[[:space:]]*//p' <<<"$entete" | tr -d '[:space:]')"
    outils="$(sed -n 's/^tools:[[:space:]]*//p' <<<"$entete")"
    interdits=""
    case "$lectureSeule" in *" $nom "*) interdits='Bash|Edit|MultiEdit|Write|NotebookEdit' ;; esac
    case "$sansBash" in *" $nom "*) interdits='Bash' ;; esac
    if [ -n "$interdits" ] && { grep -qwE "$interdits" <<<"$outils" || grep -qF '*' <<<"$outils"; }; then
        echo "Agent « $nom » : outils interdits pour son rôle ($interdits) : $agent"
        ecarts=1
    fi
done

exit "$ecarts"
