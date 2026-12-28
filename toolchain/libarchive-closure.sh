#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
archive_closure() {
    local mode=$1 zlib=$2 bz=$3 xz=$4 zstd=$5 expat=$6 ssl=$7 name root pair
    shift 7
    archive_feature=core
    archive_lz4=
    [ "$#" -le 1 ] || return 2
    archive_pairs=("bzip2:$bz" "xz:$xz" "zstd:$zstd" "expat:$expat" "openssl:$ssl")
    archive_pkg_dirs=("$zlib/lib/pkgconfig")
    if [ "$#" = 1 ]; then
        archive_feature=lz4
        archive_lz4=$1
        archive_pairs+=("lz4:$1")
    fi
    bash "$(dirname "${BASH_SOURCE[0]}")/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$ssl/share/openssl-zlib.identity"
    for pair in "${archive_pairs[@]}"; do
        name=${pair%%:*}; root=${pair#*:}
        grep -Fx "$mode" "$root/share/$name-profile" >&2
        (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
        archive_pkg_dirs+=("$root/lib/pkgconfig")
    done
    archive_pc_path=$(IFS=:; echo "${archive_pkg_dirs[*]}")
}
archive_manifest() {
    local pair name root
    for pair in "${archive_pairs[@]}"; do
        name=${pair%%:*}; root=${pair#*:}
        printf '%s  %s-artifacts.sha256\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name"
    done
}
