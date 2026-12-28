#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Vérification CMake de profils/préfixes sans compilation ni exécution cible.
set -Eeuo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 SDK HOST DEBUG RELEASE" >&2; exit 2; }
sdk=$(realpath -e "$1") host=$(realpath -e "$2") debug=$(realpath -e "$3") release=$(realpath -e "$4")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cat > "$tmp/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(crossguid_guard NONE)
find_package(crossguid 0.2.3 EXACT CONFIG REQUIRED PATHS "${CROSSGUID_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
CMAKE
configure() {
 local name=$1 source=$2
 shift 2
 cmake -G Ninja -S "$tmp" -B "$tmp/$name" "-DCROSSGUID_PREFIX=$source" "$@" > "$tmp/$name.log" 2>&1
}
refuse() {
 local name=$1 message=$2 source=$3
 shift 3
 if configure "$name" "$source" "$@"; then
   echo "Fournisseur incompatible accepté: $name" >&2; exit 1
 fi
 grep -F "$message" "$tmp/$name.log"
}
target=(-DCMAKE_SYSTEM_NAME=Generic "-DPS4_KIT_ROOT=$sdk")
configure host "$host"
configure debug "$debug" "${target[@]}" -DCMAKE_BUILD_TYPE=Debug
configure release "$release" "${target[@]}" -DCMAKE_BUILD_TYPE=Release
refuse host-on-target 'Profil CrossGUID incompatible' "$host" "${target[@]}" -DCMAKE_BUILD_TYPE=Debug
refuse target-on-host 'Profil CrossGUID incompatible' "$debug"
refuse wrong-mode 'Profil CrossGUID différent' "$debug" "${target[@]}" -DCMAKE_BUILD_TYPE=Release
mkdir "$tmp/other-sdk"
printf 'synthetic mismatch\n' > "$tmp/other-sdk/sdk-manifest.json"
refuse wrong-sdk 'SDK CrossGUID différent' "$debug" -DCMAKE_SYSTEM_NAME=Generic "-DPS4_KIT_ROOT=$tmp/other-sdk" -DCMAKE_BUILD_TYPE=Debug
cp -a "$host" "$tmp/other-host"
printf '\n// synthetic scratch mismatch\n' >> "$tmp/other-host/include/crossguid/guid.hpp"
refuse wrong-header 'En-tête CrossGUID différent' "$tmp/other-host"
echo "CrossGUID CMake : trois profils acceptés, cinq incompatibilités refusées"
