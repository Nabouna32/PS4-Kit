#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 8 ] || { echo "Usage : $0 debug|release OLD_SDK NEW_SDK OLD_PREFIX NEW_PREFIX OPENSSL ZSTD CREATE_FSELF" >&2; exit 2; }
mode=$1 old_sdk=$(realpath -e "$2") sdk=$(realpath -e "$3") old=$4 prefix=$5 ssl=$6 zstd=$7 fself=$8
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in debug|release) ;; *) exit 2;; esac
python3 -B - "$toolchain" "$old_sdk" "$sdk" <<'PY'
import json,runpy,sys
from pathlib import Path
toolchain,old,new=map(Path,sys.argv[1:])
lock=json.loads((toolchain/"mariadb-layout-compatibility.json").read_text())
actual=runpy.run_path(str(toolchain/"diff-orbis-sdk.py"))["compare"](old,new)
if actual != lock["comparison"]:
    raise SystemExit("Delta SDK MariaDB non attesté")
print("Delta SDK MariaDB exact : 2926 fichiers inchangés, un en-tête ajouté")
PY
python3 -B "$toolchain/verify-mariadb-layout.py" "$mode" "$old" "$prefix"
for layout in legacy namespaced; do
    "$toolchain/test-mariadb.sh" "$mode" "$sdk" "$prefix" "$ssl" "$sdk" "$zstd" "$fself" "$layout"
done
