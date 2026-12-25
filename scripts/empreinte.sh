#!/usr/bin/env bash
# Empreinte des sources : sha256 de la liste « sha256  chemin » de tous les fichiers
# couverts par la validation. Indépendante des commits, des dates de fichiers et de la
# langue du système (tri en LC_ALL=C).
set -euo pipefail
cd "$(dirname "$0")/.."
find src tests cmake resources translations CMakeLists.txt -type f ! -name '*.valide' -print0 \
    | LC_ALL=C sort -z | xargs -0 sha256sum | sha256sum | cut -c1-16
