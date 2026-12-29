#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 4 ]; then
    echo "Usage: $0 MODE SDK ARCHIVE OUTPUT" >&2
    exit 2
fi
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) echo "Mode inconnu" >&2; exit 2;; esac
for path in "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
toolchain=$(cd "$(dirname "$0")" && pwd)
printf '%s  %s\n' b3e3fcbb629e4d357a9cc0af5b146b85959bcf1cefe87e529d2c0a9234be737f "$archive" | sha256sum -c -
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/expat-2.11.0"
stage="$out/install"
prefix="$out/prefix"
patch --fuzz=0 -p1 -d "$source" < "$toolchain/expat-2.11.0-entropy.patch"
patch --fuzz=0 -p1 -d "$source" < "$toolchain/expat-2.11.0-interface.patch"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=Release
else
    export PS4_KIT_MODE="$mode"
    args+=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake")
    build_type="${mode^}"
fi
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$stage" \
    -DCMAKE_C_FLAGS=-DPS4KIT_EXPAT_REQUIRE_GETENTROPY=1 \
    -DEXPAT_SHARED_LIBS=OFF -DEXPAT_BUILD_TOOLS=OFF -DEXPAT_BUILD_EXAMPLES=OFF \
    -DEXPAT_BUILD_TESTS=OFF -DEXPAT_BUILD_DOCS=OFF -DEXPAT_BUILD_PKGCONFIG=ON \
    -DEXPAT_BUILD_FUZZERS=OFF -DEXPAT_CHAR_TYPE=char -DEXPAT_DTD=ON -DEXPAT_GE=ON -DEXPAT_NS=ON \
    -DEXPAT_WITH_GETENTROPY=ON -DEXPAT_WITH_ARC4RANDOM=OFF -DEXPAT_WITH_ARC4RANDOM_BUF=OFF \
    -DEXPAT_WITH_GETRANDOM=OFF -DEXPAT_WITH_SYS_GETRANDOM=OFF -DEXPAT_DEV_URANDOM=OFF \
    -DEXPAT_DEBUG_POSTFIX= -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_INCLUDEDIR=include
grep -Fx '#define HAVE_GETENTROPY' "$out/build/expat_config.h"
cmake --build "$out/build" --target expat --parallel "${JOBS:-3}"
cmake --install "$out/build"
mkdir "$prefix"
cp -a "$stage/include" "$stage/lib" "$prefix/"
test -s "$prefix/lib/libexpat.a"
test -s "$prefix/include/expat.h"
test -s "$prefix/include/expat_external.h"
test -z "$(find "$prefix/lib" -type f -name '*.so*' -print -quit)"
pc="$prefix/lib/pkgconfig/expat.pc"
grep -Fx "prefix=$stage" "$pc"
sed -i 's|^prefix=.*$|prefix=${pcfiledir}/../..|' "$pc"
grep -Fx 'Cflags.private: -DXML_STATIC' "$pc"
sed -i 's/^Cflags.private: -DXML_STATIC$/Cflags.private: -DXML_STATIC -DXML_DTD=1 -DXML_GE=1 -DXML_NS=1/' "$pc"
llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libexpat.a" > "$out/expat-undefined.txt"
grep -E '[[:space:]]getentropy$' "$out/expat-undefined.txt"
mkdir -p "$prefix/share/licenses"
printf '%s  %s\n' 31b15de82aa19a845156169a17a5488bf597e561b2c318d159ed583139b25e87 "$source/COPYING" | sha256sum -c -
cp "$source/COPYING" "$prefix/share/licenses/expat-COPYING"
cp "$toolchain/expat-2.11.0-entropy.patch" "$toolchain/expat-2.11.0-interface.patch" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/expat-profile"
cat > "$prefix/share/expat-source.sha256" <<'EOF'
# https://github.com/libexpat/libexpat/releases/tag/R_2_11_0
# Signature détachée : 3176EF7DB2367F1FCA4F306B1F9B0E909AF37285 (confiance locale non certifiée)
b3e3fcbb629e4d357a9cc0af5b146b85959bcf1cefe87e529d2c0a9234be737f  expat-2.11.0.tar.gz
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/expat-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/expat-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=2.11.0 expat
pkg-config --static --cflags --libs expat
printf 'Préfixe autonome Expat : %s\n' "$prefix"
