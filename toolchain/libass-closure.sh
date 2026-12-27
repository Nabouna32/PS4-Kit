#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Racines exactes du fournisseur ; pas de détection hôte.
libass_closure() {
    local mode=$1 ft=$2 expat=$3 hb=$4 zlib=$5 bz=$6 png=$7 brotli=$8 fc=$9
    shift 9
    local fri=$1 ub=$2 name root pair
    fontconfig_closure "$mode" "$ft" "$expat" "$hb" "$zlib" "$bz" "$png" "$brotli"
    test "$fc_feature" = rich-final
    fontconfig_manifest | cmp - "$fc/share/fontconfig-dependencies.sha256"
    ass_pairs=("${fc_pairs[@]}" "fontconfig:$fc" "fribidi:$fri" "libunibreak:$ub")
    ass_pkg_dirs=("${fc_pkg_dirs[@]}" "$fc/lib/pkgconfig" "$fri/lib/pkgconfig" "$ub/lib/pkgconfig")
    for pair in "fontconfig:$fc" "fribidi:$fri" "libunibreak:$ub"; do
        name=${pair%%:*}; root=${pair#*:}
        grep -Fx "$mode" "$root/share/$name-profile" >&2
        (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    done
    ass_pc_path=$(IFS=:; echo "${ass_pkg_dirs[*]}")
}
libass_manifest() {
    local pair name root
    for pair in "${ass_pairs[@]}"; do
        name=${pair%%:*}; root=${pair#*:}
        printf '%s  %s-artifacts.sha256\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name"
    done
}
