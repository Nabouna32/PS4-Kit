#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Qualification d'appels ABI uniquement côté Orbis. Pas d'exécution cible.
set -euo pipefail
if (( $# != 2 )); then
    echo "Usage : $0 SDK ARCHIVE_LIBFFI" >&2
    exit 2
fi
cd "$(dirname "$0")/.."
sdk=$(realpath -e "$1")
archive=$(realpath -e "$2")
probe="$PWD/toolchain/test-libffi.c"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

printf '%s  %s\n' ec4eced49619165c5a18a66b00a0a501250e74eb1b0e7b6547c8beabf95a98e2 "$archive" | sha256sum -c
tar -xf "$archive" -C "$tmp"
src="$tmp/libffi-3.8.3"
printf '%s  %s\n' 17b64dc60f3b6897a60f971e288b973f655c2edcdf08b25f3c3dd5549857881c "$src/LICENSE" | sha256sum -c
command -v create-fself

unset PS4_KIT_MODE
# Le symbole libc importé n'est pas une déclaration de l'ABI Orbis.
# Un changement de ce contrat impose une requalification explicite.
printf '#include <sys/mman.h>\nvoid *test(void) { return mmap((void *)0, 0, 0, 0, -1, 0); }\n' |
    "$sdk/bin/ps4-kit-cc" -x c -Werror=implicit-function-declaration -fsyntax-only -
if printf '#include <sys/mman.h>\nint test(void) { return memfd_create("x", MFD_CLOEXEC); }\n' |
    "$sdk/bin/ps4-kit-cc" -x c -Werror=implicit-function-declaration -fsyntax-only - > "$tmp/memfd.log" 2>&1; then
    echo "Le contrat memfd a changé : requalification nécessaire" >&2
    exit 1
fi
grep -q "undeclared function 'memfd_create'" "$tmp/memfd.log"
grep -q "undeclared identifier 'MFD_CLOEXEC'" "$tmp/memfd.log"

mkdir "$tmp/host"
cd "$tmp/host"
CC=clang-22 CFLAGS="-O1 -g" "$src/configure" --disable-shared --enable-static --disable-docs
make -j2
clang-22 -std=c11 -Wall -Wextra -Werror -Iinclude "$probe" .libs/libffi.a -pthread -o "$tmp/probe-host"
"$tmp/probe-host"
clang-22 -std=c11 -Wall -Wextra -Werror -DPS4KIT_FFI_CALL_ONLY -Iinclude "$probe" \
    .libs/libffi.a -pthread -o "$tmp/probe-call-only"
"$tmp/probe-call-only"
rc=0
"$tmp/probe-call-only" --closure || rc=$?
test "$rc" = 6

for mode in debug release; do
    export PS4_KIT_MODE="$mode"
    mkdir "$tmp/$mode"
    cd "$tmp/$mode"
    flags="-O0 -g"
    if [ "$mode" = release ]; then flags="-O2 -DNDEBUG"; fi
    CC="$sdk/bin/ps4-kit-cc" CFLAGS="$flags" AR=llvm-ar-22 RANLIB=llvm-ranlib-22 \
        ac_cv_func_memfd_create=no "$src/configure" --build="$(gcc -dumpmachine)" \
        --host=x86_64-pc-freebsd12 --disable-shared --enable-static --disable-docs
    grep -F '/* #undef HAVE_MEMFD_CREATE */' fficonfig.h
    make -j2
    for lang in c cpp; do
        driver="$sdk/bin/ps4-kit-cc"; std=c11; xlang=c
        if [ "$lang" = cpp ]; then driver="$sdk/bin/ps4-kit-c++"; std=c++20; xlang=c++; fi
        name="$tmp/probe-$mode-$lang"
        "$driver" -std="$std" -DPS4KIT_FFI_CALL_ONLY -x "$xlang" -Iinclude -c "$probe" -o "$name.o"
        llvm-nm-22 --undefined-only "$name.o" > "$name.symbols"
        grep -q ' U ffi_call$' "$name.symbols"
        if grep -Eq ' U ffi_(closure_alloc|prep_closure_loc|closure_free)$' "$name.symbols"; then
            echo "Sonde Orbis : référence de closure inattendue" >&2
            exit 1
        fi
        "$driver" "$name.o" .libs/libffi.a -o "$name"
        OO_PS4_TOOLCHAIN="$sdk" create-fself -in="$name" -out="$name.oelf" \
            --eboot "$name.eboot" --paid 0x3800000000000055 >/dev/null
        cmake -DOELF="$name.oelf" -P "$sdk/cmake/check-oelf.cmake"
        sha256sum "$name.oelf"
    done
done
echo "libffi : appel ABI et callback hôtes, refus du callback en mode appel seul, quatre OELF conformes ; pas de test console."
