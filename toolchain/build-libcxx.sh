#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Conserver le point d’entrée des intégrations CMake avec le runtime commun.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd -P)
[[ $# == 0 ]] || { echo "Utiliser ./ps4-kit build-runtime DOSSIER" >&2; exit 2; }
: "${PSB:?Préparer le runtime avec ./ps4-kit prepare et définir PSB sur ce dossier}"
exec "$root/ps4-kit" build-runtime "$PSB"
