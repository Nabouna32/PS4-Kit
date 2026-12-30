#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 5 ] || { echo "Usage : $0 OLD_SDK NEW_SDK PACKAGES_ROOT CREATE_FSELF session|debug|release" >&2; exit 2; }
old=$(realpath -e "$1") sdk=$(realpath -e "$2") root=$(realpath -e "$3") fself=$(realpath -e "$4") mode=$5
toolchain=$(cd "$(dirname "$0")" && pwd)
python3 -B "$toolchain/verify-avc-sdk-compatibility.py" "$old" "$sdk" "$root"
if [ "$mode" = session ]; then
 tmp=$(mktemp -d)
 trap 'rm -rf -- "$tmp"' EXIT
 # Hote : copier seulement les en-tetes publics, pas le sysroot Orbis.
 cp -a "$sdk/include/ps4-kit" "$tmp/"
 clang++-${llvm_major} -std=c++17 -Wall -Wextra -Werror -I"$tmp" -fsanitize=address,undefined "$toolchain/test-avc-session.cpp" -o "$tmp/session-host"
 "$tmp/session-host"
 echo "Session AVC hote (en-tetes exportes) ASan/UBSan : PASS"
 for m in debug release; do
  PS4_KIT_MODE=$m "$sdk/bin/ps4-kit-c++" -std=c++17 -Wall -Wextra -Werror "$toolchain/test-avc-session.cpp" -lSceVideodec2 -o "$tmp/session-$m.elf"
  readelf -Ws "$tmp/session-$m.elf" | awk '/UND.*sceVideodec2/{print $NF}' | sort -u >"$tmp/imports"
  printf '%s\n' sceVideodec2AllocateComputeQueue sceVideodec2CreateDecoder sceVideodec2DeleteDecoder sceVideodec2QueryComputeMemoryInfo sceVideodec2QueryDecoderMemoryInfo sceVideodec2ReleaseComputeQueue | cmp - "$tmp/imports"
  OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$tmp/session-$m.elf" -out="$tmp/session-$m.oelf" --eboot "$tmp/session-$m.eboot" --paid 0x3800000000000055 >/dev/null
  cmake -DOELF="$tmp/session-$m.oelf" -P "$sdk/cmake/check-oelf.cmake"
  python3 -B "$toolchain/check-oelf-dynamic.py" "$tmp/session-$m.oelf"
 done
 exit
fi
case "$mode" in debug|release) ;; *) exit 2;; esac
prefix() {
 python3 -B - "$toolchain" "$root" "$1" "${2:-$mode}" <<'PY'
import json,sys
from pathlib import Path
toolchain,root=map(Path,sys.argv[1:3])
sys.path.insert(0,str(toolchain))
from historical_provider_layout import resolve_manifest
name,mode=sys.argv[3:]
prior=json.loads((toolchain/'wchar-sdk-compatibility.json').read_text())['packages']
extra=json.loads((toolchain/'avc-sdk-compatibility.json').read_text())['additional_packages']
packages=prior | extra
matches=[p for p in packages if Path(p).parts[0]=='ps4-kit-'+name and Path(p).parts[2]==mode and Path(p).parent.name=='share']
if len(matches)!=1:
 raise SystemExit(f"Préfixe ambigu ou absent : {name} {mode}")
print(resolve_manifest(root,matches[0],packages[matches[0]]).parent.parent)
PY
}
run_test() {
 local name=$1; shift
 printf '\n=== %s %s\n' "$mode" "$name"
 bash "$toolchain/test-$name.sh" "$mode" "$sdk" "$@"
}
fmt=$(prefix fmt)
tiny2=$(prefix tinyxml2)
jpeg=$(prefix libjpeg-turbo)
webp=$(prefix libwebp)
zstd=$(prefix zstd)
ssl=$(prefix openssl)
lerc=$(prefix lerc)
deflate=$(prefix libdeflate)
run_test fmt "$fmt" "$fself"
run_test spdlog "$(prefix spdlog)" "$fmt" "$fself"
run_test pcre2 "$(prefix pcre2)" "$fself"
run_test tinyxml2 "$tiny2" "$fself"
run_test tinyxml "$(prefix tinyxml)" "$tiny2" "$fself"
run_test lzo "$(prefix lzo)" "$fself"
run_test fstrcmp "$(prefix fstrcmp)" "$fself"
run_test flatbuffers "$(prefix flatbuffers)" "$(prefix flatbuffers host)" "$fself"
run_test libjpeg-turbo "$jpeg" "$sdk" "$fself"
run_test libwebp "$webp" "$fself"
run_test lerc "$lerc" "$fself"
run_test libdeflate "$deflate" "$fself"
run_test lcms2 "$(prefix lcms2)" "$fself"
run_test libssh "$(prefix libssh)" "$ssl" "$sdk" "$fself"
run_test mariadb "$(prefix mariadb)" "$ssl" "$sdk" "$zstd" "$fself"
run_test libvpx "$(prefix libvpx)" "$fself"
run_test soxr "$(prefix soxr)" "$fself"
# TIFF et autres recettes verrouillees a 1bec123 : requalification distincte.
