#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
{ [ "$#" = 7 ] || [ "$#" = 9 ]; } || { echo "Usage : $0 MODE SDK ZLIB XZ ZSTD JPEG WEBP [LERC LIBDEFLATE]" >&2; exit 2; }
mode=$1 sdk=$(realpath -e "$2") zlib=$(realpath -e "$3") xz=$(realpath -e "$4") zstd=$(realpath -e "$5") jpeg=$(realpath -e "$6") webp=$(realpath -e "$7")
extra=()
if [ "$#" = 9 ]; then extra=("$(realpath -e "$8")" "$(realpath -e "$9")"); fi
toolchain=$(cd "$(dirname "$0")" && pwd)
case "$mode" in host|debug|release) ;; *) exit 2;; esac
case "${PS4_KIT_TIFF_CLOSURE:-historical}" in
active)
    [[ "$mode" == debug || "$mode" == release ]]
    test "${#extra[@]}" = 0
    test "$zlib" = "$sdk"
    python3 -B "$toolchain/tiff-active-providers.py" "$sdk" "$mode" "$xz" "$zstd" "$jpeg" "$webp"
    ;;
active-rich)
    [[ "$mode" == debug || "$mode" == release ]]
    test "${#extra[@]}" = 2
    test "$zlib" = "$sdk"
    python3 -B "$toolchain/tiff-active-providers.py" "$sdk" "$mode" "$xz" "$zstd" "$jpeg" "$webp" "${extra[@]}" --rich
    ;;
historical)
expected_sdk=$(python3 -B -c 'import json,sys; print(json.load(open(sys.argv[1]))["sdk_manifest_sha256"])' "$toolchain/libtiff.lock.json")
test "$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)" = "$expected_sdk"
if [ "$mode" != host ]; then test "$zlib" = "$sdk"; fi
identity=$("$toolchain/check-zlib-provider.sh" "$mode" "$zlib")
grep -Fx 'version 1.4' <<<"$identity" >/dev/null
test "$identity" = "$(cat "$jpeg/share/libjpeg-turbo-zlib.identity")"
printf '%s\n' "$identity"
python3 -B - "$toolchain/libtiff.lock.json" "$toolchain/wchar-sdk-compatibility.json" "$mode" "$xz" "$zstd" "$jpeg" "$webp" "${extra[@]}" <<'PY'
import hashlib,json,subprocess,sys
from pathlib import Path
lock=json.load(open(sys.argv[1])); compatibility=json.load(open(sys.argv[2])); mode=sys.argv[3]
for name,root in zip(("xz","zstd","libjpeg-turbo","libwebp","lerc","libdeflate"),sys.argv[4:]):
    p=Path(root); manifest=p/"share"/(name+"-artifacts.sha256")
    expected=lock["providers"][name][mode]
    if hashlib.sha256(manifest.read_bytes()).hexdigest()!=expected:
        raise SystemExit("Manifeste TIFF différent : "+name)
    if mode!="host" and name in ("xz","zstd") and expected not in compatibility["packages"].values():
        raise SystemExit("Compatibilité SDK absente : "+name)
    if (p/"share"/(name+"-profile")).read_text().strip()!=mode:
        raise SystemExit("Profil TIFF différent : "+name)
    subprocess.run(["sha256sum","--quiet","-c",str(manifest)],cwd=p,check=True)
    print(name,lock["providers"][name]["version"],expected)
PY
    ;;
*) echo "Fermeture TIFF inconnue" >&2; exit 2 ;;
esac
export PKG_CONFIG_LIBDIR="$zlib/lib/pkgconfig:$xz/lib/pkgconfig:$zstd/lib/pkgconfig:$jpeg/lib/pkgconfig:$webp/lib/pkgconfig"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
for name in 'liblzma 5.8.5' 'libzstd 1.6.0' 'libjpeg 3.2.2' 'libwebp 1.6.0' 'libsharpyuv 1.6.0'; do
 read -r pc version <<<"$name"; pkg-config --exact-version="$version" "$pc"
done
if [ "${#extra[@]}" = 2 ]; then
 export PKG_CONFIG_LIBDIR="$PKG_CONFIG_LIBDIR:${extra[0]}/lib/pkgconfig:${extra[1]}/lib/pkgconfig"
 pkg-config --exact-version=4.3.1 Lerc
 pkg-config --exact-version=1.27 libdeflate
fi
