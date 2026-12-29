# SPDX-License-Identifier: MIT
# Interne à la fabrication du runtime sur les entrées vérifiées par prepare-runtime.py.
: "${PSB:?workspace préparé}" "${OPENORBIS:?base vérifiée}" "${PS4_SYSROOT:?sortie interne}"
[[ "$OPENORBIS" == "$PSB/base" && "$PS4_SYSROOT" == "$PSB/sysroot" ]] || {
    echo "Workspace du runtime incohérent" >&2
    return 1
}
export PS4_TARGET="x86_64-pc-freebsd12-elf"
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
LLVM_MAJOR="${LLVM_VERSION%%.*}"
if [[ ${CLANG_VER-$LLVM_MAJOR} != "$LLVM_MAJOR" ]]; then
    echo "PS4 Kit exige LLVM $LLVM_VERSION" >&2
    return 1
fi
export CLANG_VER="$LLVM_MAJOR"
export PS4_CC="clang-$CLANG_VER"
export PS4_CXX="clang++-$CLANG_VER"
export PS4_LD="ld.lld-$CLANG_VER"
export PS4_AR="llvm-ar-$CLANG_VER"
export PS4_RANLIB="llvm-ranlib-$CLANG_VER"

# The OpenOrbis C library is musl; __PS4__ tells our patched libc++ not to take its FreeBSD code paths.
# -march=btver2: the PS4's CPU (AMD Jaguar: SSE4.2, AVX, BMI1, F16C, MOVBE; no AVX2).
export PS4_BASE_FLAGS="--target=$PS4_TARGET -D_GNU_SOURCE -D__PS4__ -D__ORBIS__ -D__OPENORBIS__ -fPIC -funwind-tables \
 -march=btver2 -fshort-wchar --sysroot=$OPENORBIS -isystem $PS4_SYSROOT/libc-overlay -isystem $OPENORBIS/include"
need() {
    for t in "$@"; do
        command -v "$t" >/dev/null 2>&1 || { echo "missing tool: $t (see README.md)" >&2; exit 1; }
    done
}
