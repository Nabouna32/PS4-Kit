#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Validation commune aux trois étapes, sans découverte implicite des fournisseurs.
fontconfig_closure() {
    local mode=$1 ft=$2 expat=$3 name root selected pair
    shift 3
    if [ -f "$ft/share/freetype-feature-profile" ]; then
        fc_feature=$(cat "$ft/share/freetype-feature-profile")
    else
        # Le paquet autonome #382 antérieur au marqueur possède déjà ce contrat attesté.
        grep -Fx 'Internal zlib; no external PNG/Brotli/bzip2/HarfBuzz enabled.' "$ft/share/freetype-build-contract" >&2
        grep -E '  (./)?share/freetype-build-contract$' "$ft/share/freetype-artifacts.sha256" >&2
        fc_feature=autonomous
    fi
    fc_pkg_dirs=("$ft/lib/pkgconfig" "$expat/lib/pkgconfig")
    fc_pairs=("freetype:$ft" "expat:$expat")
    if [ "$fc_feature" = rich-final ]; then
        [ "$#" = 5 ] || { echo "Paire riche : HB ZLIB BZIP2 PNG BROTLI explicites requis" >&2; return 2; }
        fc_hb=$1 fc_zlib=$2 fc_bzip2=$3 fc_png=$4 fc_brotli=$5
        for root in "$@"; do [[ "$root" =~ ^/[a-zA-Z0-9._/-]+$ ]] || return 2; done
        fc_pkg_dirs+=("$fc_hb/lib/pkgconfig" "$fc_zlib/lib/pkgconfig" "$fc_bzip2/lib/pkgconfig" "$fc_png/lib/pkgconfig" "$fc_brotli/lib/pkgconfig")
        fc_pairs+=("harfbuzz:$fc_hb")
        bash "$(dirname "${BASH_SOURCE[0]}")/check-zlib-provider.sh" "$mode" "$fc_zlib" | cmp - "$ft/share/freetype-zlib.identity"
        cmp "$ft/share/freetype-zlib.identity" "$fc_hb/share/harfbuzz-zlib.identity"
        cmp "$ft/share/freetype-zlib.identity" "$fc_png/share/libpng-zlib.identity"
        for pair in "bzip2:$fc_bzip2" "libpng:$fc_png" "brotli:$fc_brotli" "harfbuzz:$fc_hb"; do
            name=${pair%%:*}; root=${pair#*:}
            grep -Fx "$mode" "$root/share/$name-profile" >&2
            (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
            selected="$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256"
            grep -Fx "$selected" "$ft/share/freetype-dependencies.sha256" >&2
            if [ "$name" != harfbuzz ]; then grep -Fx "$selected" "$fc_hb/share/harfbuzz-dependencies.sha256" >&2; fi
        done
        cmp "$ft/share/freetype-harfbuzz-headers.sha256" "$fc_hb/share/harfbuzz-ft-headers.sha256"
    elif [ "$fc_feature" = autonomous ]; then
        [ "$#" = 0 ] || return 2
    else
        echo "Profil FreeType non final ou inconnu" >&2; return 2
    fi
    for pair in "${fc_pairs[@]}"; do
        name=${pair%%:*}; root=${pair#*:}
        grep -Fx "$mode" "$root/share/$name-profile" >&2
        (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    done
    fc_pc_path=$(IFS=:; echo "${fc_pkg_dirs[*]}")
}
fontconfig_manifest() {
    local pair name root
    for pair in "${fc_pairs[@]}"; do
        name=${pair%%:*}; root=${pair#*:}
        printf '%s  %s-artifacts.sha256\n' "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)" "$name"
    done
}
