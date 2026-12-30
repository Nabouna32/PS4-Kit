#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Préparer les ports CMake depuis un export vérifié, sans réutiliser un ancien sysroot.
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd -P)
root=${PSB:-$HOME/ps4kit-build}
: "${SEED_SYSROOT:?Indiquer la racine de l’export PS4 Kit}"
guard=()
if [[ -v PS4_KIT_DISK_GUARD && $PS4_KIT_DISK_GUARD != required ]]; then
    echo "PS4_KIT_DISK_GUARD invalide, valeur attendue required" >&2
    exit 75
fi
if [[ -v PS4_KIT_DISK_GUARD || -v PS4_KIT_DISK_FD || -e /var/lib/ps4-kit || -L /var/lib/ps4-kit ]]; then
    guard=(python3 -B "$repo/scripts/disk_guard.py" --dest "$root"
           --copy-tree "$SEED_SYSROOT" --margin-bytes 5000000000 --)
else
    echo "Attention, admission disque inactive (voir scripts/disk-guard.md)" >&2
fi
exec "${guard[@]}" bash -euo pipefail -c '
repo=$1
root=$2
if [[ -e "$root/sysroot" || -L "$root/sysroot" ]]; then
    echo "Sysroot déjà présent, utiliser un nouveau PSB" >&2
    exit 1
fi
case "$(realpath -m "$root")/" in
    "$(realpath -e "$SEED_SYSROOT")/"*) echo "Sortie imbriquée dans l’export" >&2; exit 1 ;;
esac
"$repo/ps4-kit" verify --output "$SEED_SYSROOT"
mkdir -p "$root"/{src,build,out,logs,oelf,host-tools/bin}
stage=$(mktemp -d "$root/.seed.XXXXXXXX")
cleanup() { rm -rf -- "$stage"; }
trap cleanup EXIT
cp -a "$SEED_SYSROOT/." "$stage/"
"$repo/ps4-kit" verify --output "$stage"
mv -T --no-clobber "$stage" "$root/sysroot"
[[ ! -e "$stage" ]] || { echo "Destination occupée" >&2; exit 1; }
' seed "$repo" "$root"
