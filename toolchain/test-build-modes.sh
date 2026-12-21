#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/.."
for mode in debug release; do
    ./ps4-kit build "$mode" -- bash -c '[[ $PS4_KIT_MODE == "$1" && $PS4_KIT_MODE_FLAG == "-DPS4_KIT_${1^^}=1" ]]' _ "$mode"
done
refuse() {
    if ./ps4-kit build "$@" >/dev/null 2>&1; then exit 1; else test $? = 2; fi
}
refuse
refuse minimal
refuse debug --
refuse qualification relative
refuse qualification -- true
refuse release /tmp
refuse debug /tmp/a /tmp/b
if ./ps4-kit build release -- bash -c 'exit 47'; then exit 1; else test $? = 47; fi
echo 'Modes, refus et transmission des erreurs conformes'
