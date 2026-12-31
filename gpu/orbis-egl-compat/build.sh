#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
here=$(cd "$(dirname "$0")" && pwd -P)
[ "$#" = 3 ] || { echo "Usage : $0 debug|release SDK PREFIX" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$3
case "$mode" in debug|release) ;; *) exit 2;; esac
test "$sdk" = "$(realpath -e "$sdk")"
test "$prefix" = "$(realpath -m "$prefix")"
test ! -e "$prefix" && test ! -L "$prefix"
source "$here/../../toolchain/orbis-runtime.lock"
export PATH="$(dirname "$sdk")/llvm-$LLVM_VERSION/bin:/usr/bin:/bin"
export PS4_KIT_MODE="$mode"
"$sdk/bin/ps4-kit-cc" --verify-sdk
mkdir -p "$prefix/lib/pkgconfig" "$prefix/share/licenses/orbis-egl-compat"
obj=$(mktemp)
trap 'rm -f -- "$obj"' EXIT
opt=(-O2)
if [ "$mode" = debug ]; then opt=(-O0 -g); fi
"$sdk/bin/ps4-kit-cc" -std=c11 -Wall -Wextra -Werror "${opt[@]}" -c "$here/compat.c" -o "$obj"
llvm-ar rcs "$prefix/lib/libps4-kit-egl-compat.a" "$obj"
cat > "$prefix/lib/pkgconfig/ps4-kit-egl-compat.pc" <<'PC'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
Name: ps4-kit-egl-compat
Description: Optional static Mesa compatibility
Version: 1.0.1
Libs: -L${libdir} -lps4-kit-egl-compat -Wl,--wrap=sysconf -Wl,--wrap=vk_icdGetInstanceProcAddr
PC
cp "$here/../../LICENSE" "$prefix/share/licenses/orbis-egl-compat/LICENSE"
cp "$here/README.md" "$prefix/share/licenses/orbis-egl-compat/"
printf '%s\n' "$mode" > "$prefix/share/orbis-egl-compat-profile"
printf '%s\n' "$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)" > "$prefix/share/sdk-manifest.sha256"
printf '%s  %s\n' "$(sha256sum "$here/compat.c" | cut -d' ' -f1)" "https://github.com/Nabouna32/PS4-Kit" > "$prefix/share/orbis-egl-compat-source.sha256"
(cd "$prefix"; find . -type f ! -path './share/orbis-egl-compat-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/orbis-egl-compat-artifacts.sha256)
