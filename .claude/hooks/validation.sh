#!/usr/bin/env bash
# Hook Stop : renvoie Claude au travail si les sources ne sont pas celles que
# scripts/valider.sh a validées. Une seule relance par tour : au deuxième arrêt,
# Claude peut finir (question à poser, échec à expliquer) et l'utilisateur est prévenu.
set -uo pipefail
entree="$(cat)"
cd "${CLAUDE_PROJECT_DIR:-$(dirname "$0")/../..}" || exit 0

empreinte="$(scripts/empreinte.sh)" || exit 0
grep -qxF "empreinte: $empreinte" tests/local.valide 2>/dev/null && exit 0

if grep -qE '"stop_hook_active"[[:space:]]*:[[:space:]]*true' <<<"$entree"; then
    echo '{"systemMessage": "Attention : les sources actuelles ne sont pas validées (scripts/valider.sh)."}'
    exit 0
fi
echo "Les sources ont changé depuis la dernière validation. Lance scripts/valider.sh et corrige ce qui échoue.
Si tu attends une réponse de l'utilisateur, termine en précisant que le code n'est pas validé." >&2
exit 2
