#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK ARCHIVE OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
done
test ! -e "$out"
toolchain=$(cd "$(dirname "$0")" && pwd)
runtime=$(cd "$toolchain/../runtime" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
printf '%s  %s\n' 4372dfab0655d9ef2b68e7f3878e5284a133e7f5740d3c7a0bdba610619d6e1f "$archive" | sha256sum -c -
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/libnfs-504caa8c1c249da799b4a3bf88419f10b650e75b"
prefix="$out/prefix"
printf '%s  %s\n' edd960c0142b8ada98b43b6396b78f4e557b0bc70ac601a51e397ad04070e2c5 "$source/COPYING" \
    d9406ced95457941032aa11d04623b8ab71f2827a3395ebef137aec475be35b1 "$source/LICENCE-BSD.txt" \
    8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903 "$source/LICENCE-GPL-3.txt" \
    dc626520dcd53a22f727af3ee42c770e56c97a64fe3adb063799d8ab032fe551 "$source/LICENCE-LGPL-2.1.txt" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/libnfs-8.0.1-fd.patch"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-22 CXX=clang++-22
    build_type=Release
else
    export PS4_KIT_MODE="$mode"
    args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake")
    build_type="${mode^}"
fi
# Contrat commun host/Orbis : API synchrone et asynchrone, sans thread
# de service sem_t non qualifié sur Orbis. RPC-with-TLS exige Linux kTLS.
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_BUILD_TYPE="$build_type" -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DBUILD_SHARED_LIBS=OFF -DENABLE_TESTS=OFF -DENABLE_DOCUMENTATION=OFF \
    -DENABLE_UTILS=OFF -DENABLE_EXAMPLES=OFF -DENABLE_MULTITHREADING=OFF \
    -DENABLE_NFS4_2=ON -DENABLE_TLS=OFF "-DCMAKE_C_FLAGS=-I$runtime"
cmake --build "$out/build" --target nfs --parallel "${JOBS:-2}"
cmake --install "$out/build"
test -s "$prefix/lib/libnfs.a"
grep -Fx '#define LIBNFS_API_V2' "$prefix/include/nfsc/libnfs.h"
llvm-nm-22 --defined-only "$prefix/lib/libnfs.a" > "$out/defined.txt"
for symbol in nfs_init_context nfs_mount nfs_pread nfs_set_version nfs_fallocate rpc_nfs3_read_task rpc_nfs4_compound_task; do
    grep -E " T $symbol$" "$out/defined.txt"
done
llvm-nm-22 --undefined-only "$prefix/lib/libnfs.a" > "$out/undefined.txt"
if grep -E ' U (gnutls_[a-z0-9_]+|krb5_[a-z0-9_]+|sem_(init|wait|post|destroy))$' "$out/undefined.txt"; then
    echo "Dépendance TLS/GSSAPI ou sémaphore inattendue" >&2; exit 1
fi
pc="$prefix/lib/pkgconfig/libnfs.pc"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
if [ "$mode" != host ]; then
    sed -i 's|^Libs.private:.*|Libs.private: -lSceNet|' "$pc"
fi
mkdir -p "$prefix/share/licenses"
cp "$toolchain/libnfs-config.cmake" "$prefix/lib/cmake/libnfs/"
cp "$source/COPYING" "$source/LICENCE-BSD.txt" "$source/LICENCE-LGPL-2.1.txt" "$prefix/share/licenses/"
cp "$toolchain/libnfs-8.0.1-fd.patch" "$prefix/share/"
cp "$runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
printf '%s\n' "$mode" > "$prefix/share/libnfs-profile"
printf '%s\n' 'Release amont : 8.0.1 ; version CMake/pkg-config : 18.1.0 ; ABI SONAME 18' 'NFSv3 NFSv4.0 NFSv4.2 (API, exécution cible non validée)' 'TLS=OFF' 'MULTITHREADING=OFF' > "$prefix/share/libnfs-capabilities"
cat > "$prefix/share/libnfs-source.sha256" <<'EOF'
# https://github.com/sahlberg/libnfs/releases/tag/libnfs-8.0.1
# tag annoté 4fadd0b27bfc1133e81684bd107c44f87c805056 (non signé)
# https://codeload.github.com/sahlberg/libnfs/tar.gz/504caa8c1c249da799b4a3bf88419f10b650e75b
4372dfab0655d9ef2b68e7f3878e5284a133e7f5740d3c7a0bdba610619d6e1f  libnfs-504caa8.tar.gz
EOF
cat > "$prefix/share/licenses/README-redistribution.txt" <<'EOF'
Bibliothèque libnfs LGPL-2.1-or-later, protocoles et fichiers RPC générés BSD
simplifiée. Modifications du patch sous les conditions de la bibliothèque.
Préserver notices, sources correspondantes, modifications et possibilités de
reliaison lors d'une distribution statique. Exemples et utilitaires GPL-3
ne sont pas compilés ni distribués. Aucun binaire publié par le Kit.
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/libnfs-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libnfs-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=18.1.0 libnfs
pkg-config --static --cflags --libs libnfs
printf 'Préfixe autonome libnfs : %s\n' "$prefix"
