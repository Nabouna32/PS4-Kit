#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Version compatible Kodi Piers, distincte du futur fournisseur libnfs 8.x.
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[[ $# == 4 ]] || { echo "Usage: $0 MODE SDK ARCHIVE OUTPUT" >&2; exit 2; }
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2
done
[[ ! -e "$out" && ! -L "$out" ]]
printf '%s  %s\n' 6dcf4ea8a01b35beb53694625d20fbebd858a88725c2742671878ad6fe7877999f93d262fb58a435b00c283c3e6fb6fa7222d04bb4540bf674b7ce196e9424f5 "$archive" | sha512sum -c -
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out"
tar -xf "$archive" -C "$out"
source="$out/libnfs-libnfs-5.0.2"
prefix="$out/prefix"
printf '%s  %s\n' edd960c0142b8ada98b43b6396b78f4e557b0bc70ac601a51e397ad04070e2c5 "$source/COPYING" \
    d9406ced95457941032aa11d04623b8ab71f2827a3395ebef137aec475be35b1 "$source/LICENCE-BSD.txt" \
    dc626520dcd53a22f727af3ee42c770e56c97a64fe3adb063799d8ab032fe551 "$source/LICENCE-LGPL-2.1.txt" | sha256sum -c -
args=()
if [[ "$mode" == host ]]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major}
    build_type=Release
else
    export PS4_KIT_MODE="$mode"
    args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake")
    build_type="${mode^}"
fi
cmake -S "$source" -B "$out/build" -G Ninja "${args[@]}" \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE="$build_type" \
    -DCMAKE_INSTALL_PREFIX="$prefix" -DBUILD_SHARED_LIBS=OFF \
    -DINSTALL_LIB_DIR:STRING=lib -DINSTALL_INC_DIR:STRING=include \
    -DINSTALL_CMAKE_DIR:STRING=lib/cmake/libnfs -DINSTALL_PKGCONFIG_DIR:STRING=lib/pkgconfig \
    -DENABLE_TESTS=OFF -DENABLE_DOCUMENTATION=OFF -DENABLE_UTILS=OFF -DENABLE_EXAMPLES=OFF
cmake --build "$out/build" --parallel "${JOBS:-$(nproc)}"
cmake --install "$out/build"
test -s "$prefix/include/nfsc/libnfs.h"
test -s "$prefix/lib/libnfs.a"
llvm-nm-${llvm_major} --defined-only "$prefix/lib/libnfs.a" > "$out/defined.txt"
for symbol in nfs_init_context nfs_destroy_context nfs_mount nfs_pread nfs_parse_url_full nfs_set_version; do
    grep -E " T ${symbol}$" "$out/defined.txt"
done
pc="$prefix/lib/pkgconfig/libnfs.pc"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^exec_prefix=.*$|exec_prefix=${prefix}|' \
    -e 's|^libdir=.*$|libdir=${prefix}/lib|' -e 's|^includedir=.*$|includedir=${prefix}/include|' "$pc"
# L'export amont ne porte pas les en-têtes publics de son interface.
printf '\nset_property(TARGET libnfs::nfs APPEND PROPERTY INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/../../../include")\n' >> "$prefix/lib/cmake/libnfs/libnfs-config.cmake"
if [[ "$mode" != host ]]; then
    printf '%s\n' 'Libs.private: -lSceNet' >> "$pc"
    # L'export généré par CMake conserve son chemin relocalisable. L'interface
    # cible doit également porter l'import système requis par le résolveur Orbis.
    printf '\nset_property(TARGET libnfs::nfs APPEND PROPERTY INTERFACE_LINK_LIBRARIES SceNet)\n' >> "$prefix/lib/cmake/libnfs/libnfs-config.cmake"
fi
mkdir -p "$prefix/share/licenses/libnfs"
cp "$source/COPYING" "$source/LICENCE-BSD.txt" "$source/LICENCE-LGPL-2.1.txt" "$prefix/share/licenses/libnfs/"
printf '%s\n' "$mode" > "$prefix/share/libnfs-profile"
cat > "$prefix/share/libnfs-source.sha512" <<'EOF'
# Archive épinglée Kodi Piers : https://mirrors.kodi.tv/build-deps/sources/libnfs-5.0.2.tar.gz
6dcf4ea8a01b35beb53694625d20fbebd858a88725c2742671878ad6fe7877999f93d262fb58a435b00c283c3e6fb6fa7222d04bb4540bf674b7ce196e9424f5  libnfs-5.0.2.tar.gz
EOF
cat > "$prefix/share/licenses/libnfs/README-redistribution.txt" <<'EOF'
Client libnfs : LGPL-2.1-or-later ; définitions de protocole : BSD (voir COPYING).
Les sources correspondantes, notices et possibilités de reliaison en cas de
redistribution statique doivent être préservées. Outils GPL et exemples non
construits. Aucun binaire distribué dans Git.
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/libnfs-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libnfs-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=5.0.2 libnfs
pkg-config --static --cflags --libs libnfs
printf 'Préfixe autonome libnfs 5.0.2 : %s\n' "$prefix"
