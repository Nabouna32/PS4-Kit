#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 4 ]; then
    echo "Usage: $0 MODE SDK ARCHIVE OUTPUT" >&2
    exit 2
fi
mode=$1 sdk=$2 archive=$3 out=$4
case "$mode" in host|debug|release) ;; *) echo "Mode inconnu" >&2; exit 2;; esac
for path in "$sdk" "$archive" "$out"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
toolchain=$(cd "$(dirname "$0")" && pwd)
printf '%s  %s\n' ec4eced49619165c5a18a66b00a0a501250e74eb1b0e7b6547c8beabf95a98e2 "$archive" | sha256sum -c -
export LC_ALL=C
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
mkdir -p "$out/build"
tar -xf "$archive" -C "$out"
source="$out/libffi-3.8.3"
stage="$out/install"
prefix="$out/prefix"
args=()
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
    export CC=clang-${llvm_major} CFLAGS="-O1 -g"
else
    export PS4_KIT_MODE="$mode" CC="$sdk/bin/ps4-kit-cc" AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major}
    export CFLAGS="-O0 -g"
    [ "$mode" != release ] || export CFLAGS="-O2 -DNDEBUG"
    # Contrat memfd préqualifié : un changement nécessite une réévaluation, pas un cache aveugle.
    printf '#include <sys/mman.h>\nvoid *test(void) { return mmap((void *)0, 0, 0, 0, -1, 0); }\n' |
        "$CC" -x c -Werror=implicit-function-declaration -fsyntax-only -
    if printf '#include <sys/mman.h>\nint test(void) { return memfd_create("x", MFD_CLOEXEC); }\n' |
        "$CC" -x c -Werror=implicit-function-declaration -fsyntax-only - > "$out/memfd.log" 2>&1; then
        echo "Le contrat memfd a changé : requalification nécessaire" >&2
        exit 1
    fi
    grep -q "undeclared function 'memfd_create'" "$out/memfd.log"
    grep -q "undeclared identifier 'MFD_CLOEXEC'" "$out/memfd.log"
    export ac_cv_func_memfd_create=no
    patch --fuzz=0 -p1 -d "$source" < "$toolchain/libffi-3.8.3-orbis-call-only.patch"
    args+=(--build="$(gcc -dumpmachine)" --host=x86_64-pc-freebsd12 --disable-exec-static-tramp --disable-pax_emutramp)
fi
(
    cd "$out/build"
    "$source/configure" "${args[@]}" --prefix="$stage" --libdir="$stage/lib" --disable-shared --enable-static --disable-docs
    if [ "$mode" != host ]; then
        grep -F '/* #undef HAVE_MEMFD_CREATE */' fficonfig.h
        grep -F '/* #undef FFI_EXEC_STATIC_TRAMP */' fficonfig.h
    fi
    make -j"${JOBS:-3}"
    make install
)
mkdir -p "$prefix/lib/pkgconfig" "$prefix/include"
cp "$stage/lib/libffi.a" "$prefix/lib/"
cp "$stage/include/ffi.h" "$stage/include/ffitarget.h" "$prefix/include/"
cp "$stage/lib/pkgconfig/libffi.pc" "$prefix/lib/pkgconfig/"
test -s "$prefix/lib/libffi.a"
test -s "$prefix/include/ffi.h"
test -s "$prefix/include/ffitarget.h"
pc="$prefix/lib/pkgconfig/libffi.pc"
grep -Fx "prefix=$stage" "$pc"
sed -i -e 's|^prefix=.*$|prefix=${pcfiledir}/../..|' -e 's|^libdir=.*$|libdir=${prefix}/lib|' "$pc"
if [ "$mode" != host ]; then
    grep -Fx '#define FFI_CLOSURES 0' "$prefix/include/ffitarget.h"
    if grep -E '^#define FFI_GO_CLOSURES' "$prefix/include/ffitarget.h"; then exit 1; fi
    llvm-nm-${llvm_major} --defined-only "$prefix/lib/libffi.a" > "$out/ffi-defined.txt"
    llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libffi.a" > "$out/ffi-undefined.txt"
    if grep -Ei '[[:space:]](ffi_[^[:space:]]*closure[^[:space:]]*|ffi_tramp_[^[:space:]]*|ffi_call_go[^[:space:]]*|ffi_data_to_code_pointer|trampoline_code_table|mmap|mprotect|memfd_create)$' "$out/ffi-defined.txt" "$out/ffi-undefined.txt"; then
        echo "Capacité de closure ou de mapping inattendue : export refusé" >&2
        exit 1
    fi
fi
mkdir -p "$prefix/lib/cmake/libffi" "$prefix/share/licenses"
cat > "$prefix/lib/cmake/libffi/libffi-config.cmake" <<'EOF'
# SPDX-License-Identifier: MIT
get_filename_component(_ffi_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
if(TARGET libffi::libffi)
  get_target_property(_ffi_location libffi::libffi IMPORTED_LOCATION)
  if(NOT _ffi_location STREQUAL "${_ffi_prefix}/lib/libffi.a")
    message(FATAL_ERROR "Fournisseur libffi concurrent")
  endif()
else()
  add_library(libffi::libffi STATIC IMPORTED)
  set_target_properties(libffi::libffi PROPERTIES
    IMPORTED_LOCATION "${_ffi_prefix}/lib/libffi.a"
    INTERFACE_INCLUDE_DIRECTORIES "${_ffi_prefix}/include")
endif()
unset(_ffi_prefix)
EOF
if [ "$mode" = host ]; then
    cat >> "$prefix/lib/cmake/libffi/libffi-config.cmake" <<'EOF'
include(CMakeFindDependencyMacro)
find_dependency(Threads)
set_property(TARGET libffi::libffi PROPERTY INTERFACE_LINK_LIBRARIES Threads::Threads)
EOF
    if grep -q '^Libs.private:' "$pc"; then
        grep -F 'Libs.private: -pthread' "$pc" || { echo "Fermeture hôte libffi inattendue" >&2; exit 1; }
    else
        printf '%s\n' 'Libs.private: -pthread' >> "$pc"
    fi
fi
cat > "$out/version.cmake" <<EOF
set(CMAKE_SIZEOF_VOID_P 8)
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/libffi/libffi-config-version.cmake" VERSION 3.8.3 COMPATIBILITY ExactVersion)
EOF
cmake -P "$out/version.cmake"
printf '%s  %s\n' 17b64dc60f3b6897a60f971e288b973f655c2edcdf08b25f3c3dd5549857881c "$source/LICENSE" | sha256sum -c -
cp "$source/LICENSE" "$prefix/share/licenses/libffi-LICENSE"
printf '%s\n' "$mode" > "$prefix/share/libffi-profile"
if [ "$mode" = host ]; then
    printf '%s\n' callbacks-host > "$prefix/share/libffi-capability"
else
    printf '%s\n' call-only > "$prefix/share/libffi-capability"
    cp "$toolchain/libffi-3.8.3-orbis-call-only.patch" "$prefix/share/"
fi
cat > "$prefix/share/libffi-source.sha256" <<'EOF'
# https://github.com/libffi/libffi/releases/tag/v3.8.3
ec4eced49619165c5a18a66b00a0a501250e74eb1b0e7b6547c8beabf95a98e2  libffi-3.8.3.tar.gz
EOF
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/libffi-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/libffi-artifacts.sha256
)
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
pkg-config --exact-version=3.8.3 libffi
pkg-config --static --cflags --libs libffi
printf 'Préfixe autonome libffi : %s\n' "$prefix"
