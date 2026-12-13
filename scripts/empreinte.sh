#!/usr/bin/env bash
# Empreinte des sources : sha256 de la liste « sha256  chemin » de tous les fichiers
# couverts par la validation. Indépendante des commits et des dates de fichiers.
set -euo pipefail
cd "$(dirname "$0")/.."
find src tests cmake resources CMakeLists.txt -type f ! -name '*.valide' -print0 \
    | sort -z | xargs -0 sha256sum | sha256sum | cut -c1-16
