#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Refus avant toute création de serveur ou de répertoire de résultats.
set -euo pipefail
test "$(id -u)" -ne 0
toolchain=$(cd "$(dirname "$0")" && pwd)
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
runner="$toolchain/test-mariadb-sql-host.sh"
# Les chemins de fournisseurs existent mais ne contiennent aucun paquet :
# les arguments invalides doivent être rejetés avant extraction.
args=("$scratch" "$scratch" "$scratch" "$scratch" "$scratch")
printf 'int main() { return 1; }\n' > "$scratch/source.cpp"
printf 'not a C++ source\n' > "$scratch/source.txt"
refused() {
    local id=$1 rc=0
    shift
    "$runner" "${args[@]}" "$scratch/$id" "$@" >"$scratch/$id.log" 2>&1 || rc=$?
    test "$rc" = 2
    test ! -e "$scratch/$id"
    grep -Fq 'Usage :' "$scratch/$id.log"
}
refused partial --probe-cxx "$scratch/source.cpp"
refused unknown --probe-exe "$scratch/source.cpp" --include-dir "$scratch"
refused swapped --include-dir "$scratch" --probe-cxx "$scratch/source.cpp"
refused missing-source --probe-cxx "$scratch/missing.cpp" --include-dir "$scratch"
refused non-cxx --probe-cxx "$scratch/source.txt" --include-dir "$scratch"
refused missing-include --probe-cxx "$scratch/source.cpp" --include-dir "$scratch/missing"
refused non-directory --probe-cxx "$scratch/source.cpp" --include-dir "$scratch/source.txt"
echo "Arguments du témoin SQL hôte : 7 refus avant mutation"
