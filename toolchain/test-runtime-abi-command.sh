#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir "$tmp/toolchain"
cp "$root/ps4-kit" "$tmp/ps4-kit"
cat >"$tmp/toolchain/build-orbis-runtime.sh" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
test "$#" -eq 1
test "$PS4_KIT_ORBIS_STAT72" = 1
printf '%s\n' "$1" >"$RESULT"
STUB

export RESULT="$tmp/result"
mkdir "$tmp/fresh" "$tmp/old" "$tmp/compatible"
# An inherited historical value must not select a different ABI.
PS4_KIT_ORBIS_STAT72=0 bash "$tmp/ps4-kit" build-runtime "$tmp/fresh"
grep -Fxq "$tmp/fresh" "$RESULT"
rm "$RESULT"

mkdir -p "$tmp/old/build/libcxx"
if bash "$tmp/ps4-kit" build-runtime "$tmp/old" >"$tmp/refused" 2>&1; then
    echo "Accepted old runtime workspace" >&2
    exit 1
fi
grep -Fxq "Use a fresh workspace for the Orbis stat ABI" "$tmp/refused"
test ! -e "$RESULT"

mkdir -p "$tmp/compatible/"{base/include/bits,sysroot/libc-overlay/bits}
printf '%s\n' 'struct stat { mode_t st_mode; };' >"$tmp/compatible/base/include/bits/stat.h"
printf '%s\n' 'struct stat { uint16_t st_mode; };' >"$tmp/compatible/sysroot/libc-overlay/bits/stat.h"
bash "$tmp/ps4-kit" build-runtime "$tmp/compatible"
grep -Fxq "$tmp/compatible" "$RESULT"
rm "$RESULT"
printf 'unrelated layout\n' >"$tmp/compatible/sysroot/libc-overlay/bits/stat.h"
if bash "$tmp/ps4-kit" build-runtime "$tmp/compatible" >"$tmp/refused" 2>&1; then
    echo "Accepted a different stat header" >&2
    exit 1
fi
grep -Fxq "Use a fresh workspace for the Orbis stat ABI" "$tmp/refused"
test ! -e "$RESULT"

if bash "$tmp/ps4-kit" build-runtime >"$tmp/refused" 2>&1; then
    echo "Accepted a missing workspace argument" >&2
    exit 1
fi
grep -Fq 'Usage:' "$tmp/refused"
test ! -e "$RESULT"
printf '%s\n' 'Orbis runtime command: default ABI, compatible reuse and incompatible refusal verified.'
