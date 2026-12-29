#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Préparer CPython statique, sans exécuter de programme Orbis.
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
if [ "$#" != 13 ]; then
    echo "Usage : $0 MODE SDK ARCHIVE BUILD_PYTHON OUTPUT OPENSSL EXPAT SQLITE BZIP2 LZMA ZSTD LIBFFI ZLIB_PREFIX" >&2
    exit 2
fi
mode=$1 sdk=$2 archive=$3 build_python=$4 out=$5
openssl=$6 expat=$7 sqlite=$8 bzip2=$9 lzma=${10} zstd=${11} ffi=${12} zlib=${13}
case "$mode" in host|debug|release) ;; *) exit 2;; esac
for path in "$sdk" "$archive" "$build_python" "$out" "$openssl" "$expat" "$sqlite" "$bzip2" "$lzma" "$zstd" "$ffi" "$zlib"; do
    [[ "$path" =~ ^/[a-zA-Z0-9._/-]+$ ]] || { echo "Chemin absolu sans espace requis: $path" >&2; exit 2; }
done
[ ! -e "$out" ] || { echo "La sortie existe déjà" >&2; exit 2; }
toolchain=$(cd "$(dirname "$0")" && pwd)
runtime=$(cd "$toolchain/../runtime" && pwd)
export LC_ALL=C
unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS CONFIG_SITE CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH LIBRARY_PATH
unset PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR
unset PYTHONHOME PYTHONPATH PYTHON_FOR_BUILD
test "$("$build_python" -I -B -c 'import sys; print(sys.version.split()[0])')" = 3.14.11
printf '%s  %s\n' f5ef0f2eee3292c1f4bc08318f5325fa1fbb050d1f1182ec44f261492281a1c4 "$archive" | sha256sum -c -
if [ "$mode" = host ]; then
    unset PS4_KIT_MODE
else
    export PS4_KIT_MODE="$mode"
    "$sdk/bin/ps4-kit-cc" --verify-sdk
fi
mkdir -p "$out/build"
printf 'fd-contract %s\n' "$(sha256sum "$runtime/ps4-kit/fd.h" | cut -d' ' -f1)" >> "$out/dependencies.txt"
printf 'cpython-fd-patch %s\n' "$(sha256sum "$toolchain/cpython-3.14.11-fd-check.patch" | cut -d' ' -f1)" >> "$out/dependencies.txt"
printf 'cpython-path-patch %s\n' "$(sha256sum "$toolchain/cpython-3.14.11-explicit-path.patch" | cut -d' ' -f1)" >> "$out/dependencies.txt"
printf 'cpython-policy-patch %s\n' "$(sha256sum "$toolchain/cpython-3.14.11-orbis-fd-policy.patch" | cut -d' ' -f1)" >> "$out/dependencies.txt"
printf 'cpython-policy-header %s\n' "$(sha256sum "$runtime/ps4-kit/cpython-fd-policy.h" | cut -d' ' -f1)" >> "$out/dependencies.txt"
printf 'socket-contract %s\n' "$(sha256sum "$runtime/ps4-kit/socket.h" | cut -d' ' -f1)" >> "$out/dependencies.txt"

verify_dep() {
    local dep=$1 root=$2 version=$3 pc=$4
    local profile="$root/share/$dep-profile" manifest="$root/share/$dep-artifacts.sha256"
    grep -Fx "$mode" "$profile"
    (
        cd "$root"
        test -z "$(find . -type l -print -quit)"
        sha256sum --quiet -c "$manifest"
    )
    test "$(PKG_CONFIG_LIBDIR="$root/lib/pkgconfig" pkg-config --modversion "$pc")" = "$version"
    printf '%s %s %s\n' "$dep" "$version" "$(sha256sum "$manifest" | cut -d' ' -f1)" >> "$out/dependencies.txt"
}
verify_dep openssl "$openssl" 3.5.10 openssl
verify_dep expat "$expat" 2.11.0 expat
verify_dep sqlite "$sqlite" 3.55.0 sqlite3
verify_dep bzip2 "$bzip2" 1.0.8 bzip2
verify_dep xz "$lzma" 5.8.5 liblzma
verify_dep zstd "$zstd" 1.6.0 libzstd
verify_dep libffi "$ffi" 3.8.3 libffi
bash "$toolchain/check-zlib-provider.sh" "$mode" "$zlib" > "$out/zlib-identity"
grep -Fx 'version 1.4' "$out/zlib-identity"
cmp "$out/zlib-identity" "$openssl/share/openssl-zlib.identity"
if [ "$mode" != host ]; then test "$(realpath "$zlib")" = "$(realpath "$sdk")"; fi
grep -Fx orbis-vfs-identity-v1 "$sqlite/share/sqlite-vfs-contract"
if [ "$mode" = host ]; then
    grep -Fx callbacks-host "$ffi/share/libffi-capability"
else
    grep -Fx call-only "$ffi/share/libffi-capability"
fi
# libffi appel-only ne peut pas satisfaire les closures exigées par _ctypes.
export py_cv_module__ctypes=n/a
# Pas de création de processus, d'interface de terminal ou GUI sans contrat cible.
export py_cv_module__multiprocessing=n/a py_cv_module__posixshmem=n/a py_cv_module__posixsubprocess=n/a
export py_cv_module__curses=n/a py_cv_module__curses_panel=n/a py_cv_module__dbm=n/a py_cv_module__gdbm=n/a
export py_cv_module_readline=n/a py_cv_module__tkinter=n/a py_cv_module__uuid=n/a
# Le contrat de lecture de mémoire d'un autre processus n'est pas qualifié.
# Désactivation explicite du profil, pas une affirmation d'absence de symbole.
export py_cv_module__remote_debugging=n/a ac_cv_func_process_vm_readv=no
# Aucun module natif dynamique : l'ABI de chargement Orbis n'est pas qualifiée.
export ac_cv_func_dlopen=no ac_cv_lib_dl_dlopen=no DYNLOADFILE=dynload_stub.o
if [ "$mode" = host ]; then
    export CC=clang-${llvm_major} CXX=clang++-${llvm_major} AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major}
    export CFLAGS="-O2 -g"
    export CPPFLAGS="-DPS4KIT_CPYTHON_FD_CHECK -I$runtime"
    zlibpc="$zlib/lib/pkgconfig"
else
    export ac_cv_file__dev_ptmx=no ac_cv_file__dev_ptc=no
    # libc Orbis déclare uname, mais son implémentation verrouillée retourne
    # ENOSYS sans remplir utsname (#554). Ne pas exposer une API inutilisable.
    # L'hôte conserve la détection amont ; une future primitive cible exige
    # une qualification séparée, pas de valeur de remplacement.
    export ac_cv_func_uname=no
    printf 'uname-contract unavailable-orbis\n' >> "$out/dependencies.txt"
    export ac_cv_wchar_t_signed=no
    export CC="$sdk/bin/ps4-kit-cc" CXX="$sdk/bin/ps4-kit-c++" AR=llvm-ar-${llvm_major} RANLIB=llvm-ranlib-${llvm_major}
    export CFLAGS="-O0 -g"
    [ "$mode" != release ] || export CFLAGS="-O2 -DNDEBUG"
    # ABI wchar_t 16 bits non signé et implémentation pthread des verrous.
    export CPPFLAGS="-DHAVE_BROKEN_POSIX_SEMAPHORES=1 -DPS4KIT_CPYTHON_FD_CHECK -I$runtime"
    export LIBS="-lSceNet"
    zlibpc="$zlib/lib/pkgconfig"
fi
# Les métadonnées des seuls paquets vérifiés sont disponibles, jamais celles de l'hôte.
export PKG_CONFIG_LIBDIR="$openssl/lib/pkgconfig:$expat/lib/pkgconfig:$sqlite/lib/pkgconfig:$bzip2/lib/pkgconfig:$lzma/lib/pkgconfig:$zstd/lib/pkgconfig:$zlibpc"
cat > "$out/pkg-config" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
exec pkg-config --static "$@"
EOF
chmod +x "$out/pkg-config"
export PKG_CONFIG="$out/pkg-config"
test "$(realpath "$("$PKG_CONFIG" --path zlib)")" = "$zlibpc/zlib.pc"
if [ "$mode" = host ]; then
    host_zlib_a="$("$PKG_CONFIG" --variable=libdir zlib)/libz.a"
    test -s "$host_zlib_a"
    test "$(realpath "$host_zlib_a")" = "$(realpath "$zlib/lib/libz.a")"
    test "$("$PKG_CONFIG" --modversion zlib)" = 1.4
    printf 'zlib-host %s %s\n' "$("$PKG_CONFIG" --modversion zlib)" "$(sha256sum "$host_zlib_a" | cut -d' ' -f1)" >> "$out/dependencies.txt"
else
    test "$("$PKG_CONFIG" --modversion zlib)" = 1.4
    test -s "$sdk/lib/libz.a"
    printf 'zlib 1.4 %s\n' "$(sha256sum "$sdk/lib/libz.a" | cut -d' ' -f1)" >> "$out/dependencies.txt"
    printf 'sdk %s\n' "$(sha256sum "$sdk/sdk-manifest.json" | cut -d' ' -f1)" >> "$out/dependencies.txt"
fi
for spec in "openssl:$openssl" "expat:$expat" "sqlite3:$sqlite" "bzip2:$bzip2" "liblzma:$lzma" "libzstd:$zstd"; do
    pc=${spec%%:*}; provider=${spec#*:}
    test "$(realpath "$("$PKG_CONFIG" --path "$pc")")" = "$provider/lib/pkgconfig/$pc.pc"
done
export LIBEXPAT_CFLAGS="$("$PKG_CONFIG" --cflags expat)"
export LIBEXPAT_LDFLAGS="$expat/lib/libexpat.a"
# Les tests de lien Autoconf ne prouvent pas que les API de libc sont déclarées.
probe() {
    local key=$1 source=$2
    if ! printf '%b\n' "$source" | "$CC" -Werror=implicit-function-declaration -x c -fsyntax-only - > "$out/$key.log" 2>&1; then
        printf 'API déclarée absente : %s\n' "$key"
        export "$key=no"
    fi
}
if [ "$mode" != host ]; then
    printf '#include <wchar.h>\n_Static_assert(sizeof(wchar_t)==2 && (wchar_t)-1>0, "ABI Orbis");\n' |
        "$CC" -x c -fsyntax-only -
    probe ac_cv_func_pthread_getname_np '#include <pthread.h>\nvoid f(void){ (void)&pthread_getname_np; }'
    probe ac_cv_func_mremap '#include <sys/mman.h>\nvoid f(void){ (void)&mremap; }'
    probe ac_cv_have_chflags '#include <sys/stat.h>\n#include <unistd.h>\nvoid f(void){ (void)&chflags; }'
    probe ac_cv_header_stropts_h '#include <sys/ioctl.h>\n#include <stropts.h>'
    probe ac_cv_func_kqueue '#include <sys/types.h>\n#include <sys/event.h>\nint flags = NOTE_PCTRLMASK | NOTE_PDATAMASK | NOTE_TRACK | NOTE_CHILD | NOTE_TRACKERR;'
fi
tar -xf "$archive" -C "$out"
source="$out/Python-3.14.11"
printf '%s  %s\n' b0e25a78cffb43f4d92de8b61ccfa1f1f98ecbc22330b54b5251e7b6ba010231 "$source/LICENSE" | sha256sum -c -
patch --fuzz=0 -p1 -d "$source" < "$toolchain/cpython-3.14.11-fd-check.patch"
patch --fuzz=0 -p1 -d "$source" < "$toolchain/cpython-3.14.11-orbis-fd-policy.patch"
patch --fuzz=0 -p1 -d "$source" < "$toolchain/cpython-3.14.11-explicit-path.patch"
"$build_python" -I -B "$toolchain/test-cpython-path-config.py" "$source"
args=()
if [ "$mode" != host ]; then
    patch --fuzz=0 -p1 -d "$source" < "$toolchain/cpython-3.14.11-orbis.patch"
    patch --fuzz=0 -p1 -d "$source" < "$toolchain/cpython-3.14.11-orbis-semaphore.patch"
    printf 'cpython-orbis-semaphore-patch %s\n' "$(sha256sum "$toolchain/cpython-3.14.11-orbis-semaphore.patch" | cut -d' ' -f1)" >> "$out/dependencies.txt"
    args=(--build="$("$source/config.guess")" --host=x86_64-pc-orbis --with-build-python="$build_python")
fi
cd "$out/build"
export MODULE_BUILDTYPE=static
"$source/configure" "${args[@]}" --prefix=/ \
    --with-system-expat=yes --without-mimalloc \
    --disable-shared --without-ensurepip --disable-test-modules --without-readline \
    --with-openssl-rpath=no --enable-ipv6 --with-pkg-config=yes
for module in _SQLITE3 _SSL _HASHLIB PYEXPAT _ELEMENTTREE _BZ2 _LZMA _ZSTD ZLIB; do
    grep -Fx "MODULE_${module}_STATE=yes" Makefile
done
grep -Fx 'MODULE__CTYPES_STATE=n/a' Makefile
grep -Fx 'MODULE__REMOTE_DEBUGGING_STATE=n/a' Makefile
grep -Fx 'MODULE__UUID_STATE=n/a' Makefile
if grep -E '^#define HAVE_PROCESS_VM_READV 1$' pyconfig.h; then exit 1; fi
if [ "$mode" != host ]; then
    grep -Fx '/* #undef HAVE_UNAME */' pyconfig.h
fi
grep -Fx 'DYNLOADFILE=\tdynload_stub.o' Makefile || grep -E '^DYNLOADFILE=[[:space:]]*dynload_stub.o$' Makefile
grep -Fx "MODULE_PYEXPAT_LDFLAGS=$expat/lib/libexpat.a" Makefile
printf 'Configuration CPython statique : %s\n' "$PWD"
