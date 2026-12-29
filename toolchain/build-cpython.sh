#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
[ "$#" = 3 ] || [ "$#" = 4 ] || { echo "Usage : $0 MODE CONFIGURED_OUTPUT BUILD_PYTHON [PREFIX]" >&2; exit 2; }
mode=$1 out=$(realpath -e "$2") build_python=$(realpath -e "$3")
case "$mode" in host) unset PS4_KIT_MODE;; debug|release) export PS4_KIT_MODE="$mode";; *) exit 2;; esac
toolchain=$(cd "$(dirname "$0")" && pwd)
runtime=$(cd "$toolchain/../runtime" && pwd)
source="$out/Python-3.14.11"
build="$out/build"
prefix=${4:-"$out/prefix"}
[[ "$prefix" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis" >&2; exit 2; }
test ! -e "$prefix"
test "$("$build_python" -I -B -c 'import sys; print(sys.version.split()[0])')" = 3.14.11
test -s "$out/dependencies.txt"
grep -Fx "fd-contract $(sha256sum "$runtime/ps4-kit/fd.h" | cut -d' ' -f1)" "$out/dependencies.txt"
grep -Fx "cpython-fd-patch $(sha256sum "$toolchain/cpython-3.14.11-fd-check.patch" | cut -d' ' -f1)" "$out/dependencies.txt"
grep -Fx "cpython-path-patch $(sha256sum "$toolchain/cpython-3.14.11-explicit-path.patch" | cut -d' ' -f1)" "$out/dependencies.txt"
grep -Fx "cpython-policy-patch $(sha256sum "$toolchain/cpython-3.14.11-orbis-fd-policy.patch" | cut -d' ' -f1)" "$out/dependencies.txt"
grep -Fx "cpython-policy-header $(sha256sum "$runtime/ps4-kit/cpython-fd-policy.h" | cut -d' ' -f1)" "$out/dependencies.txt"
grep -Fx "socket-contract $(sha256sum "$runtime/ps4-kit/socket.h" | cut -d' ' -f1)" "$out/dependencies.txt"

cd "$build"
grep -Fx 'MODULE__CTYPES_STATE=n/a' Makefile
grep -E '^DYNLOADFILE=[[:space:]]*dynload_stub.o$' Makefile
grep -E '^MODSHARED_NAMES=[[:space:]]*$' Makefile
if [ "$mode" = host ]; then
    grep -Eq '^MACHDEP=[[:space:]]*linux' Makefile
else
    grep -Eq '^MACHDEP=[[:space:]]*orbis' Makefile
    grep -Fx "cpython-orbis-semaphore-patch $(sha256sum "$toolchain/cpython-3.14.11-orbis-semaphore.patch" | cut -d' ' -f1)" "$out/dependencies.txt"
    "$build_python" -I -B "$toolchain/test-cpython-parking-lot.py" "$source" --cc "clang-${llvm_major}"
fi
libs=(libpython3.14.a Modules/_decimal/libmpdec/libmpdec.a
      Modules/_hacl/libHacl_HMAC.a Modules/_hacl/libHacl_Hash_{MD5,SHA1,SHA2,SHA3,BLAKE2}.a)
make -j"${JOBS:-3}" "${libs[@]}" pybuilddir.txt
mkdir -p "$prefix/lib/pkgconfig" "$prefix/lib/cmake/PS4KitPython" "$prefix/share/licenses"
{
    printf 'CREATE %s\n' "$prefix/lib/libpython3.14.a"
    for lib in "${libs[@]}"; do
        test -s "$lib"
        printf 'ADDLIB %s\n' "$lib"
    done
    echo SAVE
    echo END
} | llvm-ar-${llvm_major} -M
# Le profil Release conserve tous les symboles de liaison mais pas DWARF.
if [ "$mode" = release ]; then
    llvm-strip-${llvm_major} --strip-debug "$prefix/lib/libpython3.14.a"
fi
llvm-ranlib-${llvm_major} "$prefix/lib/libpython3.14.a"
llvm-nm-${llvm_major} --defined-only --extern-only "$prefix/lib/libpython3.14.a" > "$out/python-symbols.txt"
for symbol in Py_InitializeFromConfig Py_FinalizeEx PyPS4Kit_SetFdCompatibilityPolicy PyInit__sqlite3 PyInit__ssl PyInit__hashlib PyInit_pyexpat PyInit__elementtree PyInit__bz2 PyInit__lzma PyInit__zstd PyInit_zlib; do
    grep -E " [Tt] $symbol$" "$out/python-symbols.txt"
done
if grep -E ' [Tt] (PyInit__ctypes|PyInit__remote_debugging|PyInit__uuid|SSL_CTX_new|sqlite3_open|XML_ParserCreate_MM|BZ2_bzCompress|lzma_easy_buffer_encode|ZSTD_compress|deflate)$' "$out/python-symbols.txt"; then
    echo "Symbole externe incorporé ou module non qualifié" >&2; exit 1
fi
if [ "$mode" != host ]; then
    grep -Fx 'uname-contract unavailable-orbis' "$out/dependencies.txt"
    # Le parking lot ne doit pas référencer les sémaphores POSIX Orbis refusés.
    llvm-nm-${llvm_major} --undefined-only Python/parking_lot.o > "$out/python-parking-lot-undefined.txt"
    if grep -Eq ' U sem_(clockwait|timedwait|wait|init|post|destroy)$' "$out/python-parking-lot-undefined.txt"; then
        echo "Backend semaphore Orbis encore sélectionné" >&2; exit 1
    fi
    grep -Eq ' U pthread_cond_timedwait(_relative_np)?$' "$out/python-parking-lot-undefined.txt"
    grep -Fx '/* #undef HAVE_UNAME */' pyconfig.h
    llvm-nm-${llvm_major} --undefined-only "$prefix/lib/libpython3.14.a" > "$out/python-undefined.txt"
    if grep -E ' U uname$' "$out/python-undefined.txt"; then
        echo "Primitive uname Orbis non qualifiée encore référencée" >&2; exit 1
    fi
fi
make DESTDIR="$prefix" inclinstall
test -s "$prefix/include/python3.14/Python.h"
test -s "$prefix/include/python3.14/pyconfig.h"
test -s "$prefix/include/python3.14/ps4kit_fd_policy.h"
mkdir -p "$prefix/include/python3.14/ps4-kit"
cp "$runtime/ps4-kit/cpython-fd-policy.h" "$prefix/include/python3.14/ps4-kit/"

"$build_python" -I -B "$toolchain/stage-cpython.py" "$source" "$build" "$prefix/lib/python314.zip"
cp "$source/LICENSE" "$prefix/share/licenses/CPython-LICENSE"
cp "$source/Doc/license.rst" "$prefix/share/licenses/CPython-incorporated-notices.rst"
# Les notices des composants internes HACL* et mpdecimal sont dans leurs sources.
"$build_python" -I -B - "$source" "$prefix/share/licenses" <<'PY'
from pathlib import Path
import sys
source, dest = map(Path, sys.argv[1:])
for name, root in (("HACL", source/"Modules/_hacl"), ("mpdecimal", source/"Modules/_decimal/libmpdec")):
    notices = set()
    for path in root.rglob("*"):
        if path.suffix not in (".c", ".h") or not path.is_file():
            continue
        text = path.read_text(errors="replace").lstrip()
        if text.startswith("/*") and "*/" in text:
            header = text.split("*/", 1)[0] + "*/"
            if "Copyright" in header and ("Permission" in header or "Redistribution" in header):
                notices.add(header)
    if not notices:
        raise SystemExit(f"Notice interne absente : {name}")
    (dest/f"{name}-notices.txt").write_text("\n\n".join(sorted(notices)) + "\n")
PY
cp "$out/dependencies.txt" "$prefix/share/cpython-dependencies.txt"
printf 'cpython-getpath-frozen %s\n' "$(sha256sum "$build/Python/frozen_modules/getpath.h" | cut -d' ' -f1)" >> "$prefix/share/cpython-dependencies.txt"
cp "$out/zlib-identity" "$prefix/share/cpython-zlib.identity"
cp "$runtime/ps4-kit/fd.h" "$prefix/share/ps4-kit-fd.h"
cp "$toolchain/cpython-3.14.11-fd-check.patch" "$prefix/share/"
cp "$toolchain/cpython-3.14.11-explicit-path.patch" "$prefix/share/"
cp "$toolchain/cpython-3.14.11-orbis-fd-policy.patch" "$prefix/share/"
cp "$runtime/ps4-kit/socket.h" "$prefix/share/ps4-kit-socket.h"

printf '%s\n' "$mode" > "$prefix/share/cpython-profile"
printf '%s\n' 'static-gil-no-dynamic-extensions' > "$prefix/share/cpython-capability"
grep -E '^MODULE_[A-Z0-9_]+_STATE=' Makefile | sort > "$prefix/share/cpython-modules.txt"
if [ "$mode" != host ]; then
    cp "$toolchain/cpython-3.14.11-orbis.patch" "$prefix/share/"
    cp "$toolchain/cpython-3.14.11-orbis-semaphore.patch" "$prefix/share/"
fi
cat > "$prefix/share/cpython-source.sha256" <<'EOF'
# https://www.python.org/downloads/release/python-31411/
f5ef0f2eee3292c1f4bc08318f5325fa1fbb050d1f1182ec44f261492281a1c4  Python-3.14.11.tar.gz
EOF
cat > "$prefix/lib/pkgconfig/ps4kit-python.pc" <<'EOF'
prefix=${pcfiledir}/../..
libdir=${prefix}/lib
includedir=${prefix}/include/python3.14
Name: PS4 Kit CPython
Description: CPython statique, integration embarquee
Version: 3.14.11
Libs: -L${libdir} -lpython3.14
Cflags: -I${includedir}
EOF
if [ "$mode" = host ]; then
    printf '%s\n' 'Requires.private: sqlite3 = 3.55.0, openssl = 3.5.10, expat = 2.11.0, bzip2 = 1.0.8, liblzma = 5.8.5, libzstd = 1.6.0, zlib = 1.4' 'Libs.private: -pthread -lm -ldl' >> "$prefix/lib/pkgconfig/ps4kit-python.pc"
else
    printf '%s\n' 'Requires.private: sqlite3 = 3.55.0, openssl = 3.5.10, expat = 2.11.0, bzip2 = 1.0.8, liblzma = 5.8.5, libzstd = 1.6.0, zlib = 1.4' 'Libs.private: -pthread -lm -lSceNet' >> "$prefix/lib/pkgconfig/ps4kit-python.pc"
fi
cp "$toolchain/PS4KitPythonConfig.cmake" "$prefix/lib/cmake/PS4KitPython/"
cp "$toolchain/ps4-kit-sdk-compatibility.cmake" "$toolchain/verify-sdk-additive.py" "$prefix/lib/cmake/PS4KitPython/"
cat > "$out/cpython-version.cmake" <<EOF
set(CMAKE_SIZEOF_VOID_P 8)
include(CMakePackageConfigHelpers)
write_basic_package_version_file("$prefix/lib/cmake/PS4KitPython/PS4KitPythonConfigVersion.cmake" VERSION 3.14.11 COMPATIBILITY ExactVersion)
EOF
cmake -P "$out/cpython-version.cmake"
(
    cd "$prefix"
    test -z "$(find . -type l -print -quit)"
    find . -type f ! -path './share/cpython-artifacts.sha256' -print0 | sort -z | xargs -0 sha256sum > share/cpython-artifacts.sha256
)
printf 'Préfixe autonome CPython : %s\n' "$prefix"
