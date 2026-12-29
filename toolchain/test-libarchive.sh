#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -Eeuo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
{ [ "$#" = 10 ] || [ "$#" = 11 ]; } || { echo "Usage : $0 MODE SDK PREFIX CREATE_FSELF ZLIB BZIP2 XZ ZSTD EXPAT OPENSSL [LZ4]" >&2; exit 2; }
mode=$1 sdk=$2 prefix=$(realpath -e "$3") fself=$4; shift 4
zlib=$1 bz=$2 xz=$3 zstd=$4 expat=$5 ssl=$6
toolchain=$(cd "$(dirname "$0")" && pwd)
source "$toolchain/libarchive-closure.sh"
archive_closure "$mode" "$@"
archive_manifest | cmp - "$prefix/share/libarchive-dependencies.sha256"
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" | cmp - "$prefix/share/libarchive-zlib.identity"
grep -Fx "$mode" "$prefix/share/libarchive-profile"
(cd "$prefix"; sha256sum --quiet -c share/libarchive-artifacts.sha256)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig:$archive_pc_path"
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
pkg-config --exact-version=3.8.12 libarchive
read -r -a cflags <<< "$(pkg-config --static --cflags libarchive)"
read -r -a libs <<< "$(pkg-config --static --libs libarchive)"
if [ -f "$prefix/share/libarchive-feature-profile" ]; then
 test "$(cat "$prefix/share/libarchive-feature-profile")" = "$archive_feature"
else
 test "$archive_feature" = core
fi
extra_args=(); fixture_args=(); extra_archives=()
if [ "$archive_feature" = lz4 ]; then
 cflags+=(-DPS4_KIT_ARCHIVE_TEST_LZ4=1)
 extra_args+=("-DLIBARCHIVE_LZ4_ROOT=$archive_lz4" -DTEST_LZ4=ON)
 extra_archives+=("$archive_lz4/lib/liblz4.a")
fi
for i in "${!libs[@]}"; do if [ "${libs[i]}" = -lz ]; then libs[i]="$zlib/lib/libz.a"; fi; done
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
case "$mode" in
 host)
  unset PS4_KIT_MODE; cc=clang-${llvm_major}; cxx=clang++-${llvm_major}; args=(-DCMAKE_C_COMPILER=clang-${llvm_major})
  python3 -B - "$tmp/sample.tar.gz" "$tmp/sample.xar" "$tmp/sample.tar" <<'PY'
import io, tarfile, sys, struct, hashlib, zlib
payload = "Archive synthétique originale : texte Unicode café.\n".encode()
entry = tarfile.TarInfo("sample.txt")
entry.size=len(payload)
entry.mtime=0
with tarfile.open(sys.argv[1],"w:gz") as archive:
    archive.addfile(entry,io.BytesIO(payload))
with tarfile.open(sys.argv[3],"w") as archive:
    archive.addfile(entry,io.BytesIO(payload))
digest = hashlib.sha256(payload).hexdigest()
xml = f"""<?xml version="1.0" encoding="UTF-8"?>
<xar><toc><checksum style="sha256"><offset>0</offset><size>32</size></checksum>
<file id="1"><name>sample.txt</name><type>file</type><mode>0644</mode>
<data><offset>32</offset><length>{len(payload)}</length><size>{len(payload)}</size>
<encoding style="application/octet-stream"/><archived-checksum style="sha256">{digest}</archived-checksum>
<extracted-checksum style="sha256">{digest}</extracted-checksum></data></file></toc></xar>""".encode()
compressed = zlib.compress(xml)
with open(sys.argv[2],"wb") as stream:
    stream.write(struct.pack(">IHHQQI",0x78617221,28,1,len(compressed),len(xml),3))
    stream.write(compressed)
    stream.write(hashlib.sha256(compressed).digest())
    stream.write(payload)
PY
  if [ "$archive_feature" = lz4 ]; then fixture_args+=("$tmp/sample.tar" "$tmp/sample.tar.lz4"); fi
  ;;
 debug|release) export PS4_KIT_MODE="$mode"; cc="$sdk/bin/ps4-kit-cc"; cxx="$sdk/bin/ps4-kit-c++"; args=("-DCMAKE_TOOLCHAIN_FILE=$sdk/cmake/ps4-kit.cmake" "-DCMAKE_BUILD_TYPE=${mode^}");;
 *) exit 2;;
esac
check() {
    local trace=$1 binary=$2 a selected
    for a in "$prefix/lib/libarchive.a" "$zlib/lib/libz.a" "$bz/lib/libbz2.a" "$xz/lib/liblzma.a" "$zstd/lib/libzstd.a" "$expat/lib/libexpat.a" "$ssl/lib/libcrypto.a" "${extra_archives[@]}"; do
        selected=$(grep -m1 -E "/${a##*/}(\\(|$)" "$trace" | sed 's/(.*$//')
        test "$(realpath "$selected")" = "$(realpath "$a")"
    done
    if [ "$mode" = host ]; then timeout 15 "$binary" "$tmp/sample.tar.gz" "$tmp/sample.xar" "${fixture_args[@]}"
    else
        OO_PS4_TOOLCHAIN="$sdk" "$fself" -in="$binary" -out="$binary.oelf" --eboot "$binary.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$binary.oelf" -P "$sdk/cmake/check-oelf.cmake"
        python3 -B "$toolchain/check-oelf-dynamic.py" "$binary.oelf"
    fi
}
for lang in c cpp; do
 driver=$cc; std=c17; xlang=c
 if [ "$lang" = cpp ]; then driver=$cxx; std=c++20; xlang=c++; fi
 "$driver" -std="$std" -Wall -Wextra -Werror -x "$xlang" "${cflags[@]}" -c "$toolchain/test-libarchive.c" -o "$tmp/$lang.o"
 "$driver" "$tmp/$lang.o" -Wl,-t -Wl,--start-group "${libs[@]}" -Wl,--end-group -o "$tmp/$lang" > "$tmp/$lang.trace" 2>&1 || { cat "$tmp/$lang.trace"; exit 1; }
 check "$tmp/$lang.trace" "$tmp/$lang"
done
mkdir "$tmp/consumer"
cp "$toolchain/test-libarchive.c" "$tmp/consumer/probe.c"
cat > "$tmp/consumer/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(archive_consumer C)
find_package(LibArchive 3.8.12 EXACT CONFIG REQUIRED PATHS "${LIBARCHIVE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(probe probe.c)
target_link_libraries(probe PRIVATE LibArchive::LibArchive)
target_link_options(probe PRIVATE -Wl,-t)
if(TEST_LZ4)
  target_compile_definitions(probe PRIVATE PS4_KIT_ARCHIVE_TEST_LZ4=1)
  target_include_directories(probe PRIVATE "${LIBARCHIVE_LZ4_ROOT}/include")
endif()
CMAKE
cmake -G Ninja -S "$tmp/consumer" -B "$tmp/build" "${args[@]}" "-DLIBARCHIVE_PREFIX=$prefix" \
    "-DLIBARCHIVE_ZLIB_ROOT=$zlib" "-DLIBARCHIVE_BZIP2_ROOT=$bz" "-DLIBARCHIVE_XZ_ROOT=$xz" \
    "-DLIBARCHIVE_ZSTD_ROOT=$zstd" "-DLIBARCHIVE_EXPAT_ROOT=$expat" "-DLIBARCHIVE_OPENSSL_ROOT=$ssl" "${extra_args[@]}"
cmake --build "$tmp/build" > "$tmp/cmake.trace" 2>&1 || { cat "$tmp/cmake.trace"; exit 1; }
check "$tmp/cmake.trace" "$tmp/build/probe"
echo "libarchive $mode C/C++/CMake : PASS"
