#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd "$(dirname "$0")/../.."
d=${1:?répertoire de sortie absolu}
: "${SDK:?export LLVM 22}" "${OPENORBIS:?OpenOrbis 0.5.4}"
export OO_PS4_TOOLCHAIN="$OPENORBIS"
lib="$OPENORBIS/lib/libSceVideodec2.so"
echo "ce337199daa267e6595514ed0732abd403c07f56043f6696d9ad078939c324da  $lib" | sha256sum -c -
[[ "$d" == /* && ! -e "$d/stage" && ! -e "$d/out" ]] || { echo "Sortie occupée ou relative" >&2; exit 1; }
mkdir -p "$d/stage/sce_sys" "$d/out"
python3 - "$d" "${PEER_IP:?IPv4 du témoin}" <<'PYTHON'
import ipaddress, pathlib, sys
peer = ipaddress.IPv4Address(sys.argv[2])
if not peer.is_private or peer.is_loopback or peer.is_unspecified or peer.is_reserved:
    raise ValueError("Adresse privée du témoin requise")
(pathlib.Path(sys.argv[1]) / "peer.h").write_text(f"#define PEER_IP {int(peer)}U\n")
PYTHON
bash samples/videodec2-check/generate.sh "$d"
"$SDK/bin/ps4-kit-cc" -I"$d" -include "$d/peer.h" -DBUILD_ID='"VD2A09"' -Wall -Wextra -Werror \
    samples/videodec2-check/main.c -lSceSysmodule -lSceNet -L"$OPENORBIS/lib" -lSceVideodec2 -o "$d/probe.elf"
readelf -dW "$d/probe.elf" | grep -F '[libSceVideodec2.so]'
create-fself -in="$d/probe.elf" -out="$d/probe.oelf" --eboot "$d/stage/eboot.bin" --paid 0x3800000000000055
cp samples/kit-test/sce_sys/icon0.png "$d/stage/sce_sys/"
GP4_FILES_MODE=1 NO_RIGHT_SPRX=1 bash scripts/make-pkg.sh "$d/stage" KITV00184 'PS4 Kit - Videodec2 A09' 01.00 VD2PROBE00000009 "$d/out"
