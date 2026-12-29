#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || { echo "Usage : $0 SDK SYNTHETIC_ELF OLD_TOOL CANDIDATE_PREFIX" >&2; exit 2; }
sdk=$(realpath -e "$1") input=$(realpath -e "$2") old=$(realpath -e "$3") candidate=$(realpath -e "$4")
toolchain=$(cd "$(dirname "$0")" && pwd)
prefix="$candidate"
(cd "$prefix"; sha256sum --quiet -c share/create-fself-artifacts.sha256)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
sha256sum "$input" > "$tmp/input.sha256"
python3 -B "$toolchain/check-oelf-dynamic.py" "$input"
# Même ELF de témoin local, aucun lancement ni modification d'une signature ou autorisation.
for tool in old new; do
    exe=$old
    if [ "$tool" = new ]; then exe="$prefix/bin/create-fself"; fi
    OO_PS4_TOOLCHAIN="$sdk" "$exe" -in="$input" -out="$tmp/$tool.oelf" --eboot "$tmp/$tool.eboot" --paid 0x3800000000000055 >/dev/null
    cmake -DOELF="$tmp/$tool.oelf" -P "$sdk/cmake/check-oelf.cmake"
done
rc=0
python3 -B "$toolchain/check-oelf-dynamic.py" "$tmp/old.oelf" || rc=$?
test "$rc" = 1
python3 -B "$toolchain/check-oelf-dynamic.py" "$tmp/new.oelf"
llvm-readelf-${llvm_major} -l -W "$tmp/new.oelf" >/dev/null 2>"$tmp/warnings"
test ! -s "$tmp/warnings"
python3 -B - "$tmp/old.oelf" "$tmp/new.oelf" <<'PY'
import struct
import sys
a,b=(open(p,"rb").read() for p in sys.argv[1:])
assert len(a)==len(b)
_,_,_,_,_,_,off,_,_,_,_,size,count,_=struct.unpack_from("<16sHHIQQQIHHHHHH",b)
index=next(i for i in range(count) if struct.unpack_from("<I",b,off+i*size+4)[0]==6)
assert index>=1024
at=off+index*size+16
if a[:at]!=b[:at] or a[at+24:]!=b[at+24:]:
    raise SystemExit("Différence inattendue hors trois champs Addr/Off/Size de SHT_DYNAMIC")
print("OELF identiques hors les trois champs SHT_DYNAMIC ;",len(a),"octets")
PY
sha256sum -c "$tmp/input.sha256"
echo "Candidat create-fself : section ELF corrigee, aucun avertissement nouveau, PASS"
