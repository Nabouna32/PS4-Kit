#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
toolchain=$(cd "$(dirname "$0")" && pwd -P)
source "$toolchain/orbis-runtime.lock"
major="${LLVM_VERSION%%.*}"
[ "$#" = 4 ] || exit 2
mode=$1 sdk=$2 out=$3 sdksha=$4
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$out"; do [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || exit 2; done
test "$(realpath -e "$sdk")" = "$sdk"
test "$(realpath -e "$out")" = "$out"
read -r version notice authors patchsha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(*(j[k] for k in ("version","license_sha256","authors_sha256","patch_sha256")))' "$toolchain/libsodium.lock.json")"
src="$out/libsodium-stable"
patch_file="$toolchain/libsodium-1.0.23-orbis-profile.patch"
printf '%s  %s\n' "$notice" "$src/LICENSE" "$authors" "$src/AUTHORS" "$patchsha" "$patch_file" | sha256sum -c -
if [[ $mode == host ]]; then
 test -z "$sdksha"
else
 [[ "$sdksha" =~ ^[0-9a-f]{64}$ ]]
 printf '%s  %s\n' "$sdksha" "$sdk/sdk-manifest.json" | sha256sum -c -
fi
stage="$out/stage/usr"
prefix="$out/prefix"
test ! -e "$prefix" && test ! -L "$prefix"
mkdir -p "$prefix/include" "$prefix/lib/pkgconfig" "$prefix/lib/cmake/Sodium" "$prefix/share/licenses/libsodium"
cp "$stage/lib/libsodium.a" "$prefix/lib/"
cp "$stage/include/sodium.h" "$prefix/include/"
cp -R "$stage/include/sodium" "$prefix/include/"
if [[ $mode != host ]]; then
 sed -i '/^#define SODIUM_LIBRARY_MINIMAL 1$/a #define SODIUM_LIBRARY_PS4_KIT_ORBIS 1' "$prefix/include/sodium/version.h"
 grep -Fx '#define SODIUM_LIBRARY_PS4_KIT_ORBIS 1' "$prefix/include/sodium/version.h"
fi
# Métadonnées strictes relocalisables ; aucune dépendance externe à la crypto.
cat > "$prefix/lib/pkgconfig/libsodium.pc" <<PC
prefix=\${pcfiledir}/../..
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: libsodium
Description: Sodium crypto library, PS4 Kit minimal high-level profile
Version: $version
Libs: -L\${libdir} -lsodium
Libs.private: -pthread
Cflags: -I\${includedir}
PC
cat > "$prefix/lib/cmake/Sodium/SodiumConfig.cmake" <<'CMAKE'
# SPDX-License-Identifier: MIT
get_filename_component(_sodium_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
if(TARGET Sodium::sodium)
  get_target_property(_sodium_existing Sodium::sodium IMPORTED_LOCATION)
  if(NOT _sodium_existing STREQUAL "${_sodium_prefix}/lib/libsodium.a")
    message(FATAL_ERROR "Fournisseur Sodium concurrent")
  endif()
else()
  add_library(Sodium::sodium STATIC IMPORTED)
  set_target_properties(Sodium::sodium PROPERTIES
    IMPORTED_LOCATION "${_sodium_prefix}/lib/libsodium.a"
    INTERFACE_INCLUDE_DIRECTORIES "${_sodium_prefix}/include"
    INTERFACE_LINK_LIBRARIES "-pthread")
endif()
unset(_sodium_prefix)
unset(_sodium_existing)
CMAKE
cat >"$out/version.cmake" <<CMAKE
set(CMAKE_SIZEOF_VOID_P 8)
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/Sodium/SodiumConfigVersion.cmake" VERSION $version COMPATIBILITY ExactVersion)
CMAKE
cmake -P "$out/version.cmake"
cp "$src/LICENSE" "$src/AUTHORS" "$prefix/share/licenses/libsodium/"
python3 -B "$toolchain/libsodium-notices.py" "$src" "$prefix/share/licenses/libsodium"
cp "$toolchain/libsodium.lock.json" "$patch_file" "$prefix/share/"
printf '%s\n' "$mode" > "$prefix/share/libsodium-profile"
if [[ $mode == host ]]; then
 printf '%s\n' native-host > "$prefix/share/libsodium-capability"
else
 printf '%s\n' "$sdksha" > "$prefix/share/sdk-manifest.sha256"
 printf '%s\n' system-entropy-no-protected-allocation > "$prefix/share/libsodium-capability"
 # Le profil bas niveau n'est pas annoncé ; vérifier les imports réels.
 llvm-nm-$major --undefined-only "$prefix/lib/libsodium.a" > "$out/undefined.txt"
 grep -Eq '[[:space:]]getrandom$' "$out/undefined.txt"
 llvm-nm-$major --defined-only "$prefix/lib/libsodium.a" > "$out/defined.txt"
 ! grep -Eq '[[:space:]]randombytes_internal_implementation$' "$out/defined.txt" || { echo "Générateur interne inattendu" >&2; exit 1; }
 if grep -Eq '[[:space:]](arc4random|arc4random_buf|open|read|mlock|munlock|mprotect|madvise|rand|random)$' "$out/undefined.txt"; then
   echo "Import de secours ou mémoire sécurisée non qualifié" >&2
   exit 1
 fi
fi
test -s "$prefix/lib/libsodium.a"
grep -Fx "#define SODIUM_VERSION_STRING \"$version\"" "$prefix/include/sodium/version.h"
grep -Fx '#define SODIUM_LIBRARY_MINIMAL 1' "$prefix/include/sodium/version.h"
test -z "$(grep -rlF "$out" "$prefix/lib/pkgconfig" "$prefix/lib/cmake" || true)"
(cd "$prefix"; test -z "$(find . -type l -print -quit)"
 find . -type f ! -path './share/libsodium-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libsodium-artifacts.sha256)
echo "Libsodium $mode : fournisseur préparé, qualification séparée requise."
