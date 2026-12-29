#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/../../toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf -- "$d"' EXIT
"${HOST_CC:-clang-${llvm_major}}" -Wall -Wextra -Werror -I runtime -fsanitize=address,undefined \
    samples/usb-check/main.c -o "$d/check"
mkdir -p "$d/usb3" "$d/data" "$d/app0" "$d/mnt/usb0" "$d/mnt/usb7"
touch "$d/mnt/usb1"
"$d/check" "$d" > "$d/result"
grep 'slot=0 stat=0 distinct=0 open=0 close=0 capacity=0 changed=0' "$d/result"
grep "/usb3 stat=0 .*fstat=0 space=0" "$d/result"
grep "slot=2 .*capacity=-1 changed=-1 fstat=-1 space=-1" "$d/result"
grep 'slot=1 .*open=20 ' "$d/result"
grep 'slot=2 stat=2 ' "$d/result"
grep 'slot=7 .*open=0 close=0 capacity=0' "$d/result"
grep '^USB291 END$' "$d/result"
mv "$d/mnt" "$d/other"
"$d/check" "$d" > "$d/absent"
grep '^USB291 /data stat=0 ' "$d/absent"
grep '^USB291 /mnt stat=2 ' "$d/absent"
test "$(grep -c '^USB291 slot=.* stat=2 distinct=-1 ' "$d/absent")" = 8
grep '^USB291 END$' "$d/absent"
# Reproduire le refus de mesure sans masquer une ouverture réussie.
cat > "$d/deny.c" <<'C'
#include <errno.h>
#include <sys/statvfs.h>
int __wrap_fstatvfs(int fd, struct statvfs *out) {
    (void)fd;
    (void)out;
    errno = EPERM;
    return -1;
}
C
"${HOST_CC:-clang-${llvm_major}}" -Wall -Wextra -Werror -I runtime samples/usb-check/main.c \
    "$d/deny.c" -Wl,--wrap=fstatvfs -o "$d/deny"
"$d/deny" "$d" > "$d/denied"
grep '^USB291 /data stat=0 .*open=0 close=0 capacity=-1 changed=0 fstat=0 space=1 ' "$d/denied"
grep '^USB291 /usb3 stat=0 ' "$d/absent"
"${HOST_CC:-clang-${llvm_major}}" -Wall -Wextra -Werror -fsanitize=address,undefined \
    samples/usb-check/test-exports.c -o "$d/exports"
"$d/exports" > "$d/symbols"
grep 'sceUsbStorageInit rc=00000000 present=1' "$d/symbols"
grep 'sceUsbStorageGetDeviceList rc=ffffffff present=0' "$d/symbols"
grep 'sceUsbStorageTerm rc=00000000 present=0' "$d/symbols"
grep 'matches=0 infoErrors=256' "$d/symbols"
grep '^USB291 skip=missing-export$' "$d/symbols"
grep -m1 'input=8 devices=00000000 count=2 filled=2 valid=1 guard=1' "$d/symbols"
grep -m1 'input=8 devices=00000000 count=0 filled=0 valid=1 guard=1' "$d/symbols"
grep -m1 'input=8 devices=00000000 count=8 filled=0 valid=0 guard=1' "$d/symbols"
grep 'devices=00000000 count=-1 filled=0 valid=0 guard=1' "$d/symbols"
grep 'devices=00000000 count=257 filled=0 valid=0 guard=1' "$d/symbols"
grep 'devices=00000000 count=2 filled=0 valid=0 guard=0' "$d/symbols"
grep -m1 'devices=fffffffd count=-1 filled=0 valid=0' "$d/symbols"
grep 'term=fffffffc' "$d/symbols"
sed "/^END_DELAYED$/q" "$d/symbols" | grep " step=.* devices=" | tail -6 > "$d/delayed"
test "$(grep -c 'input=8 .*count=2 filled=2 valid=1' "$d/delayed")" = 2
test "$(grep -c 'count=0 filled=0 valid=1' "$d/delayed")" = 4
grep 'info=00000000 index=0 valid=1 guard=1 totalMiB=8192 availableMiB=4096' "$d/symbols"
test "$(grep -c 'index=1 valid=1 guard=1 totalMiB=8192 availableMiB=0' "$d/symbols")" = 3
grep 'info=fffffffb index=0 valid=0' "$d/symbols"
grep 'info=00000000 index=0 valid=0' "$d/symbols"
grep 'skip=duplicate-id' "$d/symbols"
if grep -q 'PRIVATE_TEST' "$d/symbols"; then exit 1; fi
"${HOST_CC:-clang-${llvm_major}}" -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-sanitize-recover=all samples/usb-check/test-directory.c -o "$d/dir"
mkdir "$d/media"
printf video >"$d/media/clip.mp4"
touch "$d/media/empty.mp4"
ln -s clip.mp4 "$d/media/alias.mp4"
timeout 10 "$d/dir" "$d/media" > "$d/summary"
printf video | cmp - "$d/media/clip.mp4"
grep "scope=child map=80f40014 guard=1" "$d/summary"
grep "scope=root unmap=ffffffff" "$d/summary"
grep "videoBytes=5" "$d/summary"
grep 'result=end .*pages=2 dirs=1 files=2 pkg=1 video=1 other=0' "$d/summary"
for status in size read length guard format limit; do
    grep -q "result=$status " "$d/summary"
done
grep 'skip=missing-getdents' "$d/summary"
if grep -q 'PRIVATE_TEST' "$d/summary"; then exit 1; fi
test "$(grep -c '^USB291 directory=linked-aux$' "$d/symbols")" = 2
grep '^USB291 skip=ambiguous-modules$' "$d/symbols"
grep 'index=0 scope=root map=80f40014 guard=1 accepted=0 pathChanged=0 terminated=0 featuresChanged=0' "$d/summary"
grep 'index=1 scope=child map=80f40014 guard=1 accepted=0 pathChanged=1 terminated=1 featuresChanged=1' "$d/summary"
test "$(grep -c 'comparison=complete' "$d/summary")" = 1
