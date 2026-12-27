#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
libbluray_closure() {
    local mode=$1 udf=$2 ft=$3 fc=$4 expat=$5 xml=$6 zlib=$7 name root pair
    shift 7
    source "$(dirname "${BASH_SOURCE[0]}")/fontconfig-closure.sh"
    if [ "$#" = 4 ]; then
        fontconfig_closure "$mode" "$ft" "$expat" "$1" "$zlib" "$2" "$3" "$4"
    else
        [ "$#" = 0 ] || return 2
        fontconfig_closure "$mode" "$ft" "$expat"
    fi
    if [ -f "$fc/share/fontconfig-feature-profile" ]; then
        grep -Fx "$fc_feature" "$fc/share/fontconfig-feature-profile" >&2
    else
        test "$fc_feature" = autonomous
    fi
    fontconfig_manifest | cmp - "$fc/share/fontconfig-dependencies.sha256"
    bluray_pairs=("libudfread:$udf" "freetype:$ft" "fontconfig:$fc" "expat:$expat" "libxml2:$xml")
    if [ "$fc_feature" = rich-final ]; then bluray_pairs+=("harfbuzz:$fc_hb"); fi
    for pair in "${bluray_pairs[@]}"; do
        name=${pair%%:*}; root=${pair#*:}
        grep -Fx "$mode" "$root/share/$name-profile" >&2
        (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    done
    bash "$(dirname "${BASH_SOURCE[0]}")/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$xml/share/libxml2-zlib.identity"
    bluray_pkg_dirs=("$udf/lib/pkgconfig" "$fc/lib/pkgconfig" "$xml/lib/pkgconfig" "${fc_pkg_dirs[@]}")
    if [ "$fc_feature" = autonomous ]; then bluray_pkg_dirs+=("$zlib/lib/pkgconfig"); fi
    bluray_pc_path=$(IFS=:; echo "${bluray_pkg_dirs[*]}")
}
libbluray_manifest() {
    local pair name root
    for pair in "${bluray_pairs[@]}"; do
        name=${pair%%:*}; root=${pair#*:}
        printf '%s  %s-artifacts.sha256\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name"
    done
}
