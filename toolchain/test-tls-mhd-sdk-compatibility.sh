#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 6 ] || { echo "Usage : $0 MODE OLD_SDK NEW_SDK TLS MHD CREATE_FSELF" >&2; exit 2; }
mode=$1 old=$(realpath -e "$2") new=$(realpath -e "$3") tls=$(realpath -e "$4") mhd=$(realpath -e "$5") fself=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in debug|release) ;; *) exit 2;; esac
python3 -B "$toolchain/verify-tls-mhd-sdk-diff.py" "$old" "$new"
read -r tls_sha mhd_sha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1]))[sys.argv[2]]; print(j["tls_manifest_sha256"],j["mhd_manifest_sha256"])' "$toolchain/tls-mhd-sdk-compatibility.json" "$mode")"
printf '%s  %s\n' "$tls_sha" "$tls/share/tls-artifacts.sha256" "$mhd_sha" "$mhd/share/microhttpd-artifacts.sha256" | sha256sum -c -
(cd "$tls"; sha256sum --quiet -c share/tls-artifacts.sha256)
(cd "$mhd"; sha256sum --quiet -c share/microhttpd-artifacts.sha256)
grep -Fx "$tls_sha" "$mhd/share/tls-manifest.sha256"
grep -Fx "$mode" "$tls/share/tls-profile" "$mhd/share/microhttpd-profile"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
archives=("$tls"/lib/*.a "$mhd"/lib/*.a)
# Aucun symbole externe requis par la fermeture ne doit appartenir aux archives SDK modifiées.
for sdk in "$old" "$new"; do
    llvm-nm-${llvm_major} --defined-only --extern-only --format=posix "$sdk"/lib/{libz,libEGL,libgallium-26.0.8,libmesa_util,libvulkan_radeon}.a | awk '$2 ~ /^[A-Za-z]$/ {print $1}'
done | sort -u > "$tmp/changed-defs"
llvm-nm-${llvm_major} --undefined-only --format=posix "${archives[@]}" | awk '$2 ~ /^[Uuwv]$/ {print $1}' | sort -u > "$tmp/undefined"
llvm-nm-${llvm_major} --defined-only --extern-only --format=posix "${archives[@]}" | awk '$2 ~ /^[A-Za-z]$/ {print $1}' | sort -u > "$tmp/defined"
comm -23 "$tmp/undefined" "$tmp/defined" > "$tmp/external"
comm -12 "$tmp/changed-defs" "$tmp/external" > "$tmp/intersection"
test ! -s "$tmp/intersection"
printf 'Symboles externes hors fermeture : %s ; intersection archives modifiées : 0\n' "$(wc -l < "$tmp/external")"
grep -hE '^(Requires|Libs)' "$tls"/lib/pkgconfig/*.pc "$mhd"/lib/pkgconfig/*.pc > "$tmp/pc"
if grep -Ei 'zlib|(-lz([[:space:]]|$))|mesa|gallium|egl|vulkan' "$tmp/pc"; then exit 1; fi
llvm-dwarfdump-${llvm_major} --debug-line "${archives[@]}" > "$tmp/debug-lines"
if grep -E 'name: "(zlib|zconf)\.h"' "$tmp/debug-lines"; then exit 1; fi
# Tests natifs existants sur les artefacts intacts, puis copie de fermeture dans un emplacement neuf.
bash "$toolchain/test-tls-prefix.sh" "$mode" "$new" "$tls" "$fself"
bash "$toolchain/test-microhttpd.sh" "$mode" "$new" "$mhd" "$tls" "$fself"
cp -a "$tls" "$tmp/tls"; cp -a "$mhd" "$tmp/mhd"
bash "$toolchain/test-microhttpd.sh" "$mode" "$new" "$tmp/mhd" "$tmp/tls" "$fself"
# Trace réelle de la fermeture PC relocalisée ; aucune bibliothèque modifiée ne doit être sélectionnée.
export PS4_KIT_MODE="$mode" PKG_CONFIG_LIBDIR="$tmp/mhd/lib/pkgconfig:$tmp/tls/lib/pkgconfig" PKG_CONFIG_PATH=
unset PKG_CONFIG_SYSROOT_DIR
read -r -a cflags <<< "$(pkg-config --static --cflags libmicrohttpd)"
read -r -a libs <<< "$(pkg-config --static --libs libmicrohttpd)"
"$new/bin/ps4-kit-cc" -std=c11 "${cflags[@]}" "$toolchain/test-microhttpd.c" -Wl,-t -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$tmp/trace-probe" > "$tmp/link.trace" 2>&1 || { cat "$tmp/link.trace"; exit 1; }
for archive in "$tmp/mhd/lib/libmicrohttpd.a" "$tmp/tls"/lib/*.a; do
    selected=$(grep -m1 -E "/${archive##*/}(\\(|$)" "$tmp/link.trace" | sed 's/(.*$//')
    test "$(realpath "$selected")" = "$(realpath "$archive")"
done
if grep -E '/lib(z|EGL|gallium-26[.]0[.]8|mesa_util|vulkan_radeon)[.]a(\(|$)' "$tmp/link.trace"; then exit 1; fi
echo "TLS/MHD $mode : SDK nouveau, archives historiques exactes, fermeture relocalisée PASS"
