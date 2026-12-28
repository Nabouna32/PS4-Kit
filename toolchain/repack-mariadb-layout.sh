#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 3 ] || { echo "Usage : $0 MODE OLD_PREFIX NEW_PREFIX" >&2; exit 2; }
mode=$1 old=$(realpath -e "$2") new=$3
toolchain=$(cd "$(dirname "$0")" && pwd)
[[ "$new" =~ ^/[a-zA-Z0-9._/-]+$ ]]
test ! -e "$new" && test ! -L "$new"
python3 -B "$toolchain/verify-mariadb-layout.py" "$mode" "$old"
cp -a "$old" "$new"
source "$toolchain/mariadb-package-metadata.sh"
mariadb_write_metadata "$mode" "$new"
(cd "$new"; find . -type f ! -path './share/mariadb-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/mariadb-artifacts.sha256)
python3 -B "$toolchain/verify-mariadb-layout.py" "$mode" "$old" "$new"
