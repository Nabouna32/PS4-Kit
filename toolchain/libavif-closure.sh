#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
avif_closure() {
    local mode=$1 profile=$2 sdk=$3 aom=$4 dav=$5
    local lock="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/libavif.lock.json"
    local sdksha aomsha davsha
    read -r sdksha aomsha davsha <<< "$(python3 -B -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["sdk_manifest_sha256"],j["providers"][sys.argv[2]]["aom"],j["providers"][sys.argv[2]]["dav1d"])' "$lock" "$mode")"
    printf '%s  %s\n' "$sdksha" "$sdk/sdk-manifest.json" | sha256sum --quiet -c -
    avif_dav=$(realpath -e "$dav")
    avif_aom=
    avif_manifest_data="$davsha  dav1d"
    printf '%s  %s\n' "$davsha" "$avif_dav/share/dav1d-artifacts.sha256" | sha256sum --quiet -c -
    (cd "$avif_dav"; sha256sum --quiet -c share/dav1d-artifacts.sha256)
    grep -Fx "$mode" "$avif_dav/share/dav1d-profile"
    avif_pc="$avif_dav/lib/pkgconfig"
    case "$profile" in
      full)
        avif_aom=$(realpath -e "$aom")
        printf '%s  %s\n' "$aomsha" "$avif_aom/share/aom-artifacts.sha256" | sha256sum --quiet -c -
        (cd "$avif_aom"; sha256sum --quiet -c share/aom-artifacts.sha256)
        grep -Fx "$mode" "$avif_aom/share/aom-profile"
        avif_pc="$avif_aom/lib/pkgconfig:$avif_pc"
        avif_manifest_data="$aomsha  aom"$'\n'"$avif_manifest_data";;
      decode) test "$aom" = -;;
      *) echo "Profil libavif inconnu : $profile" >&2; return 2;;
    esac
    export PKG_CONFIG_LIBDIR="$avif_pc"
    unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
    pkg-config --exact-version=1.5.5 dav1d
    test "$(realpath "$(pkg-config --path dav1d)")" = "$avif_dav/lib/pkgconfig/dav1d.pc"
    if [ "$profile" = full ]; then
        pkg-config --exact-version=3.15.3 aom
        test "$(realpath "$(pkg-config --path aom)")" = "$avif_aom/lib/pkgconfig/aom.pc"
    fi
}
