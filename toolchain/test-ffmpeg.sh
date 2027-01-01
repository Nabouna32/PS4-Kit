#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 9 ] || [ "$#" = 10 ] || [ "$#" = 11 ]; } || { echo "Usage : $0 MODE LICENSE_PROFILE SDK PREFIX OPENSSL DAV1D BZIP2 XZ CREATE_FSELF [FIXTURES [RICH_SPEC]]" >&2; exit 2; }
mode=$1 license=$2 sdk=$3 prefix=$4 openssl=$5 dav1d=$6 bzip2=$7 xz=$8 fself=$9 fixtures=${10:-} rich_spec=${11:-}
toolchain=$(cd "$(dirname "$0")" && pwd)
# Cibles : fermeture active la plus récente qualifiée ; le verrou historique
# reste la référence du paquet hôte, non requalifié ici.
case "$mode" in
    debug|release) rich_lock=ffmpeg-rich-target.lock.json ;;
    host) rich_lock=ffmpeg-rich.lock.json ;;
    *) exit 2 ;;
esac
rich_lock_path="$toolchain/$rich_lock"
if [ "$mode" != host ] && [ -n "${PS4_KIT_FFMPEG_TARGET_LOCK:-}" ]; then
    rich_lock_path="$PS4_KIT_FFMPEG_TARGET_LOCK"
fi
grep -Fx "$mode" "$prefix/share/ffmpeg-profile"
grep -Fx "$license" "$prefix/share/ffmpeg-license-profile"
(cd "$prefix"; sha256sum --quiet -c share/ffmpeg-artifacts.sha256)
for pair in "openssl:$openssl" "dav1d:$dav1d" "bzip2:$bzip2" "xz:$xz"; do
    name=${pair%%:*}; root=${pair#*:}
    grep -Fx "$mode" "$root/share/$name-profile"
    (cd "$root"; sha256sum --quiet -c "share/$name-artifacts.sha256")
    grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$prefix/share/ffmpeg-dependencies.sha256"
done
args=(-DCMAKE_TOOLCHAIN_FILE="$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}")
cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"
zlibpc="$sdk/lib/pkgconfig"; zliblib="$sdk/lib/libz.a"; zlibinc="$sdk/include"
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
    cc=clang-${llvm_major}; cxx=clang++-${llvm_major}
    zlibpc=/usr/lib/x86_64-linux-gnu/pkgconfig
    zliblib=/usr/lib/x86_64-linux-gnu/libz.a; zlibinc=/usr/include
else
    case "$mode" in debug|release) ;; *) exit 2;; esac
    export PS4_KIT_MODE="$mode"
fi
declare -A rich_root=()
rich_pc=""; rich_args=(); rich_compile=(); rich_group=(); rich_end=(); rich_archives=()
if [ -n "$rich_spec" ]; then
    grep -Fx rich "$prefix/share/ffmpeg-feature-profile"
    cmp "$rich_lock_path" "$prefix/share/ffmpeg-rich.lock.json"
    resolved=$(python3 -B "$toolchain/resolve-ffmpeg-rich.py" "$mode" "$sdk" "$rich_spec")
    while read -r name root; do rich_root[$name]=$root; done <<<"$resolved"
    for pair in "openssl:$openssl" "dav1d:$dav1d" "bzip2:$bzip2" "xz:$xz"; do
        name=${pair%%:*}; root=${pair#*:}; test "$(realpath "$root")" = "${rich_root[$name]}"
    done
    zlibpc="${rich_root[zlib]}/lib/pkgconfig"; zliblib="${rich_root[zlib]}/lib/libz.a"; zlibinc="${rich_root[zlib]}/include"
    rich_args=(-DFFMPEG_FEATURE_PROFILE=rich)
    rich_compile=(-DPS4KIT_FFMPEG_RICH)
    rich_group=(-Wl,--start-group); rich_end=(-Wl,--end-group)
    for spec in "aom:AOM:libaom.a" "libvpx:VPX:libvpx.a" "soxr:SOXR:libsoxr.a" "opus:OPUS:libopus.a" "vorbis:VORBIS:libvorbisenc.a,libvorbis.a" "ogg:OGG:libogg.a" "libass:ASS:libass.a" "fontconfig:FONTCONFIG:libfontconfig.a" "freetype:FREETYPE:libfreetype.a" "harfbuzz:HARFBUZZ:libharfbuzz.a" "expat:EXPAT:libexpat.a" "fribidi:FRIBIDI:libfribidi.a" "libunibreak:UNIBREAK:libunibreak.a" "libpng:PNG:libpng16.a" "brotli:BROTLI:libbrotlidec.a,libbrotlicommon.a"; do
        IFS=: read -r name var archives <<<"$spec"
        root=${rich_root[$name]}
        grep -Fx "$(sha256sum "$root/share/$name-artifacts.sha256" | cut -d' ' -f1)  $name-artifacts.sha256" "$prefix/share/ffmpeg-dependencies.sha256"
        rich_pc+=":$root/lib/pkgconfig"
        rich_args+=("-DFFMPEG_${var}_ROOT=$root")
        IFS=, read -r -a names <<<"$archives"
        for a in "${names[@]}"; do rich_archives+=("$root/lib/$a"); done
    done
else
    test ! -e "$prefix/share/ffmpeg-feature-profile"
fi
sha256sum "$zliblib" "$zlibinc/zlib.h" | sed -E 's|  .*/|  |' | cmp - "$prefix/share/ffmpeg-zlib.sha256"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$openssl/lib/pkgconfig:$dav1d/lib/pkgconfig:$bzip2/lib/pkgconfig:$xz/lib/pkgconfig:$zlibpc$rich_pc"
modules=(libavfilter libavformat libavcodec libswscale libswresample libavutil)
for module in "${modules[@]}"; do
    test "$(realpath "$(pkg-config --path "$module")")" = "$(realpath "$prefix/lib/pkgconfig/$module.pc")"
done
for pair in "openssl:$openssl" "dav1d:$dav1d" "bzip2:$bzip2" "liblzma:$xz"; do
    name=${pair%%:*}; root=${pair#*:}
    test "$(realpath "$(pkg-config --path "$name")")" = "$(realpath "$root/lib/pkgconfig/$name.pc")"
done
test "$(realpath "$(pkg-config --path zlib)")" = "$(realpath "$zlibpc/zlib.pc")"
read -r -a cflags <<< "$(pkg-config --static --cflags "${modules[@]}")"
read -r -a libs <<< "$(pkg-config --static --libs "${modules[@]}")"
# En hôte, pkg-config peut indiquer -lz sans distinguer le .so ; fermeture statique exacte.
for i in "${!libs[@]}"; do
    if [ "${libs[i]}" = -lz ]; then libs[i]="$zliblib"; fi
done
paths=()
for module in "${modules[@]}"; do paths+=("$prefix/lib/$module.a"); done
paths+=("$openssl/lib/libssl.a" "$openssl/lib/libcrypto.a" "$dav1d/lib/libdav1d.a"
        "$bzip2/lib/libbz2.a" "$xz/lib/liblzma.a" "$zliblib" "${rich_archives[@]}")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
if [ -z "$fixtures" ]; then
    fixtures="$toolchain/fixtures"
    av1fixtures="$tmp/av1-fixtures"
    mkdir "$av1fixtures"
    python3 - "$toolchain/test-dav1d-fixtures.h" "$av1fixtures" <<'PY_AV1'
import pathlib, re, sys
source = pathlib.Path(sys.argv[1]).read_text()
output = pathlib.Path(sys.argv[2])
for depth in (8, 10):
    match = re.search(r"static const uint8_t av1_ivf" + str(depth) + r"\[\] = \{([^}]+)\};", source)
    if not match:
        raise SystemExit("Mire AV1 absente")
    data = bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", match.group(1)))
    (output / f"synthetic{depth}.ivf").write_bytes(data)
PY_AV1
else
    av1fixtures="$fixtures/av1-fixtures"
fi

printf '1\n00:00:01,000 --> 00:00:02,500\nPS4-Kit test\n\n' > "$tmp/synthetic.srt"
check_trace() {
    local trace=$1 archive selected
    for archive in "${paths[@]}"; do
        selected=$(grep -m1 -E "/$(basename "$archive")(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$archive")" || { echo "Archive non conforme $archive : $selected"; return 1; }
    done
    if [ "$mode" = host ]; then
        ! grep -F 'libSceNet' "$trace"
    else
        grep -F 'libSceNet' "$trace"
        ! grep -E '/usr/lib/.*lib(ssl|crypto|dav1d|bz2|lzma|z)\.(a|so)' "$trace"
    fi
}
check_binary() {
    local binary=$1
    if [ "$mode" = host ]; then
        local output="$tmp/$(basename "$binary")-output.txt" expected_license
        case "$license" in
            gpl3) expected_license="GPL version 3 or later";;
            lgpl3) expected_license="LGPL version 3 or later";;
            *) return 2;;
        esac
        timeout 30 "$binary" "$fixtures/ffmpeg-fixtures/h264.mp4" "$fixtures/ffmpeg-fixtures/vp9.webm" \
            "$fixtures/ffmpeg-fixtures/pcm.wav" "$fixtures/ffmpeg-fixtures/aac.m4a" \
            "$av1fixtures/synthetic8.ivf" "$av1fixtures/synthetic10.ivf" "$tmp/synthetic.srt" \
            > "$output" 2>&1 || { cat "$output"; return 1; }
        cat "$output"
        grep -Fx "$expected_license" "$output"
        grep -Fx '9.1' "$output"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
        sha256sum "$binary.oelf"
    fi
}
if [ "$mode" = host ]; then
    (cd "$fixtures/ffmpeg-fixtures"; printf '%s  %s\n' \
        52ed8bad0b86af836d80a22719a677493e5e24f396ffec0336d904dab9edcbe8 h264.mp4 \
        b345b9db429967a86362b17f902470f5f4195a332900ce60ce55af079173f09b vp9.webm \
        3c0174ea30f8a579ce49402de88254fb6078844833636777988bed43cc13a62c pcm.wav \
        8491e8f17dab6f44eaffe9b0fc58301c4c842075d6d4cf47d36f391e1e6ee474 aac.m4a | sha256sum -c -)
    (cd "$av1fixtures"; printf '%s  %s\n' \
        41ac6944e0b05a4e83a8118e100a5a8d40e6d32be90caaf4110d198c4cd56805 synthetic8.ivf \
        f081ce9ddc4772d732fb4149326dd7fa8f378f653f734cc4247c1ce8a6e208dd synthetic10.ivf | sha256sum -c -)
fi
for lang in c cpp; do
    driver=$cc; std=c17; xlang=c
    if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
    "$driver" -std="$std" -Wall -Wextra -Werror -Wno-missing-field-initializers -x "$xlang" "${cflags[@]}" "${rich_compile[@]}" -c "$toolchain/test-ffmpeg.c" -o "$tmp/$lang.o"
    "$driver" "$tmp/$lang.o" -Wl,-t "${rich_group[@]}" "${libs[@]}" "${rich_end[@]}" -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace" >&2; exit 1; }
    check_trace "$tmp/$lang.trace"
    check_binary "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-ffmpeg.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(ffmpeg_consumer C)
find_package(FFmpeg 9.1 EXACT CONFIG REQUIRED PATHS "${FFMPEG_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE FFmpeg::FFmpeg)
target_link_options(probe PRIVATE -Wl,-t)
if(FFMPEG_FEATURE_PROFILE STREQUAL rich)
 target_compile_definitions(probe PRIVATE PS4KIT_FFMPEG_RICH)
endif()
EOF
cmake -S "$tmp/consumer" -B "$tmp/build" -G Ninja "${args[@]}" "-DFFMPEG_PREFIX=$prefix" \
    "-DFFMPEG_LICENSE_PROFILE=$license" "-DFFMPEG_OPENSSL_ROOT=$openssl" "-DFFMPEG_DAV1D_ROOT=$dav1d" \
    "-DFFMPEG_BZIP2_ROOT=$bzip2" "-DFFMPEG_XZ_ROOT=$xz" "-DFFMPEG_ZLIB_LIBRARY=$zliblib" \
    "-DFFMPEG_ZLIB_HEADER_DIR=$zlibinc" "${rich_args[@]}"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace" >&2; exit 1; }
check_trace "$tmp/cmake.trace"
check_binary "$tmp/build/probe"
# Une licence de consommation différente doit échouer à la configuration,
# et non choisir silencieusement les archives d'une autre distribution.
other=gpl3
if [ "$license" = gpl3 ]; then other=lgpl3; fi
if cmake -S "$tmp/consumer" -B "$tmp/reject-license" -G Ninja "${args[@]}" \
    "-DFFMPEG_PREFIX=$prefix" "-DFFMPEG_LICENSE_PROFILE=$other" "${rich_args[@]}" > "$tmp/reject-license.log" 2>&1; then
    echo "Profil de licence incorrect accepté" >&2
    exit 1
fi
grep -F 'Profil de licence FFmpeg explicite requis' "$tmp/reject-license.log"
if [ -n "$rich_spec" ]; then
    if cmake -S "$tmp/consumer" -B "$tmp/reject-feature" -G Ninja "${args[@]}" \
        "-DFFMPEG_PREFIX=$prefix" "-DFFMPEG_LICENSE_PROFILE=$license" "-DFFMPEG_FEATURE_PROFILE=core" >"$tmp/reject-feature.log" 2>&1; then
        echo "Profil fonctionnel incorrect accepté" >&2; exit 1
    fi
    grep -F 'Profil fonctionnel FFmpeg explicite requis' "$tmp/reject-feature.log"
fi
echo "FFmpeg $mode $license : consommation ordinaire ; aucun test console"
