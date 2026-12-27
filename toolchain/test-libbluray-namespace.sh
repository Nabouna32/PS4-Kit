#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
[ "$#" = 4 ] || { echo "Usage : $0 MODE SDK OLD_PREFIX NEW_PREFIX" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") old=$(realpath -e "$3") new=$(realpath -e "$4")
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for root in "$old" "$new"; do
    grep -Fx "$mode" "$root/share/libbluray-profile"
    (cd "$root"; sha256sum --quiet -c share/libbluray-artifacts.sha256)
done
diff -r "$old/include" "$new/include"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
names=(add_font decode_ts free init run)
for n in "${names[@]}"; do printf 'gc_%s\n' "$n"; done | sort > "$tmp/old-private"
for n in "${names[@]}"; do printf 'bd_gc_%s\n' "$n"; done | sort > "$tmp/new-private"
for label in old new; do
    archive="${!label}/lib/libbluray.a"
    llvm-nm-22 --defined-only --extern-only --format=posix "$archive" | awk '$2 ~ /^[A-Za-z]$/ {print $1}' | sort -u > "$tmp/$label-symbols"
    llvm-readelf-22 -sW "$archive" > "$tmp/$label-elf"
done
comm -23 "$tmp/old-symbols" "$tmp/new-symbols" | cmp - "$tmp/old-private"
comm -13 "$tmp/old-symbols" "$tmp/new-symbols" | cmp - "$tmp/new-private"
# Les nouveaux noms restent HIDDEN dans les symboles définis (pas une API publique).
for n in "${names[@]}"; do
    grep -E "FUNC +GLOBAL +HIDDEN +[0-9]+ +bd_gc_$n$" "$tmp/new-elf"
done
llvm-nm-22 --undefined-only --format=posix "$new/lib/libbluray.a" > "$tmp/new-undefined"
if grep -E '^gc_(add_font|decode_ts|free|init|run) ' "$tmp/new-undefined"; then exit 1; fi
if [ "$mode" != host ]; then
    # Inventaire complet SDK : seul gc_free devait collisionner dans le paquet antérieur.
    llvm-nm-22 --defined-only --extern-only --format=posix "$sdk"/lib/*.a | awk '$2 ~ /^[TDBCR]$/ {print $1}' | sort -u > "$tmp/sdk-symbols"
    for label in old new; do
        llvm-nm-22 --defined-only --extern-only --format=posix "${!label}/lib/libbluray.a" | awk '$2 ~ /^[TDBCR]$/ {print $1}' | sort -u > "$tmp/$label-strong"
    done
    comm -12 "$tmp/old-strong" "$tmp/sdk-symbols" | grep -Fx gc_free
    comm -12 "$tmp/new-strong" "$tmp/sdk-symbols" > "$tmp/new-intersection"
    test ! -s "$tmp/new-intersection"
    # Liaison relocatable de toutes les unités réelles des deux archives, pas une exécution.
    # Les références tierces non résolues sont permises par -r, les doubles définitions ne le sont pas.
    ld.lld-22 -r --whole-archive "$new/lib/libbluray.a" "$sdk/lib/libgallium-26.0.8.a" --no-whole-archive -o "$tmp/combined.o"
    llvm-nm-22 --defined-only --extern-only "$tmp/combined.o" > "$tmp/combined-symbols"
    grep -E ' T gc_free$' "$tmp/combined-symbols"
    grep -E ' T bd_gc_free$' "$tmp/combined-symbols"
fi
echo "libbluray $mode : 5 symboles privés renommés, ABI publique intacte, namespace PASS"
