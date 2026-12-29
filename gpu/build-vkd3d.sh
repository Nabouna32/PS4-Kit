#!/usr/bin/env bash
# VKD3D 2.1 WineHQ (LGPL), compilation intégrale avec le Kit.
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/../toolchain/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
OUT=$(realpath "${1:?répertoire de travail neuf}")
[[ ! -e $OUT/src ]] || { echo "Sources déjà présentes" >&2; exit 1; }
case ${PS4_KIT_MODE:?mode requis} in debug|release) ;; *) exit 2 ;; esac
PS4_CC="${SDK:?export PS4 Kit qualifié}/bin/ps4-kit-cc"
PS4_AR=llvm-ar-${llvm_major}
python3 -B "$SDK/bin/verify-orbis-sdk.py"
printf '%s  %s\n' 7510146aff2adfb4ae07ab890701a607e5ff7c66e57100cfc9f630ec92eeda6a "${VKD3D_TARBALL:?archive WineHQ}" \
    80b93d4d792fe9195b38db8992370ea025302edc8d220e763a50e294c0d49f73 "${SPIRV_DEB:?paquet Ubuntu spirv-headers}" | sha256sum -c -
mkdir -p "$OUT/src"
tar -xf "$VKD3D_TARBALL" -C "$OUT/src"
dpkg-deb -x "$SPIRV_DEB" "$OUT/src/headers"
SRC="$OUT/src/vkd3d-2.1"
for parser in hlsl preproc; do
    base="$SRC/libs/vkd3d-shader/$parser"
    bison -d -o "$base.tab.c" "$base.y"
    flex -o "$base.yy.c" "$base.l"
done
mkdir -p "$OUT/include" "$OUT/obj"
cat > "$OUT/include/config.h" <<'CONFIG'
/* vkd3d 2.1 on the PS4 (ps4-kit gpu/build-vkd3d.sh) */
#define HAVE_SPIRV_UNIFIED1_SPIRV_H 1
#define HAVE_SPIRV_UNIFIED1_GLSL_STD_450_H 1
#define HAVE_ATOMIC_EXCHANGE_N 1
#define HAVE_BUILTIN_ADD_OVERFLOW 1
#define HAVE_BUILTIN_CLZ 1
#define HAVE_BUILTIN_CTZ 1
#define HAVE_BUILTIN_POPCOUNT 1
#define HAVE_INTTYPES_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_SYNC_ADD_AND_FETCH 1
#define HAVE_SYNC_BOOL_COMPARE_AND_SWAP 1
#define HAVE_PTHREAD_H 1
#define HAVE_STRINGS_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_WCHAR_H 1
#define PACKAGE_NAME "vkd3d"
#define PACKAGE_VERSION "2.1"
#define PACKAGE_STRING "vkd3d 2.1"
#define PACKAGE_BUGREPORT ""
#define PACKAGE_TARNAME "vkd3d"
#define PACKAGE_URL ""
#define VERSION "2.1"
#define SONAME_LIBVULKAN "libvulkan.so.1"
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
CONFIG
echo '#define VKD3D_VCS_ID " (ps4-kit)"' > "$OUT/include/vkd3d_version.h"

# shellcheck disable=SC2206
CFLAGS=(-std=gnu11
        -I"$OUT/include" -I"$SRC/include" -I"$SRC/include/private" -I"$OUT/src/headers/usr/include"
        -Wno-unused-parameter)

compile() {   # <archive> <defines> <sources...>
    local lib="$1" defs="$2"; shift 2
    local objs=() pids=()
    mkdir -p "$OUT/obj/$lib"
    for c in "$@"; do
        local o="$OUT/obj/$lib/$(basename "${c%.c}").o"
        # shellcheck disable=SC2086
        "$PS4_CC" "${CFLAGS[@]}" $defs -I"$SRC/$(dirname "$c")" -c "$SRC/$c" -o "$o" &
        pids+=($!); objs+=("$o")
    done
    local failed=0
    for p in "${pids[@]}"; do wait "$p" || failed=1; done
    [ $failed = 0 ] || { echo "$lib: compile failed" >&2; exit 1; }
    for o in "${objs[@]}"; do
        for sym in $RENAME; do "llvm-objcopy-${llvm_major}" --redefine-sym "$sym=vkd3d_utils_$sym" "$o"; done
        for pair in ${REDIRECT:-}; do "llvm-objcopy-${llvm_major}" --redefine-sym "$pair" "$o"; done
    done
    rm -f "$OUT/$lib"
    "$PS4_AR" rcs "$OUT/$lib" "${objs[@]}"
    echo "$lib: ${#objs[@]} objects"
}


cd "$SRC"
RENAME="" compile libvkd3d-shader.a "-DLIBVKD3D_SHADER_SOURCE -DVKD3D_DEBUG_ENV=VKD3D_SHADER_DEBUG" \
    libs/vkd3d-common/*.c libs/vkd3d-shader/*.c
RENAME="" REDIRECT="vkd3d_set_thread_name=ps4_vkd3d_set_thread_name" compile libvkd3d.a "-DLIBVKD3D_SOURCE -DVKD3D_NO_TRACE_MESSAGES -DVKD3D_NO_DEBUG_MESSAGES" libs/vkd3d/*.c
RENAME="D3D12CreateDevice D3DCompile" compile libvkd3d-utils.a "-DLIBVKD3D_UTILS_SOURCE" \
    libs/vkd3d-utils/reflection.c libs/vkd3d-utils/vkd3d_utils_main.c
sha256sum "$SDK/sdk-manifest.json" | cut -d' ' -f1 > "$OUT/sdk.sha256"
echo "$PS4_KIT_MODE" > "$OUT/mode"
