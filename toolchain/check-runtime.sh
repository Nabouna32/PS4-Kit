#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
cd "$(dirname "$0")/.."
if (( $# > 1 )); then echo 'Usage: check-runtime.sh [SDK]' >&2; exit 2; fi
for action in prepare inputs mesa export verify runtime; do ./ps4-kit "$action" --help >/dev/null; done
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
"${HOST_CXX:-clang++-${llvm_major}}" -std=c++17 -Wall -Wextra -Werror \
    toolchain/test-app0-path.cpp -o "$tmp/app0-path"
"$tmp/app0-path"
echo "PASS app0 logical-to-physical path mapping"
for lang in c c++; do
    compiler="${HOST_CC:-clang-${llvm_major}}"
    standard=c11
    if [[ $lang == c++ ]]; then compiler="${HOST_CXX:-clang++-${llvm_major}}"; standard=c++17; fi
    for api in pixels pcm pad pad-sensors pad-haptics audio-port; do
        "$compiler" -x "$lang" -std="$standard" -Wall -Wextra -Werror -Iruntime \
            -fsanitize=address,undefined -fno-sanitize-recover=all "toolchain/test-$api.c" -o "$tmp/$api"
        "$tmp/$api"
        echo "PASS $api $lang"
    done
    for api in pad-sensors pad-haptics; do
        "$compiler" -x "$lang" -std="$standard" -Wall -Wextra -Werror -Iruntime \
            -ffast-math -fsanitize=address,undefined -fno-sanitize-recover=all "toolchain/test-$api.c" -o "$tmp/$api-fast"
        "$tmp/$api-fast"
        echo "PASS $api $lang fast-math"
    done
done
python3 -B toolchain/test-thread-dtors.py --host-cc "${HOST_CC:-clang-${llvm_major}}"
"${HOST_CXX:-clang++-${llvm_major}}" -std=c++20 -Wall -Wextra -Werror \
    runtime/ps4_statvfs.cpp toolchain/test-statvfs.cpp -o "$tmp/statvfs"
mkfifo "$tmp/statvfs-fifo"
timeout 10 "$tmp/statvfs" "$tmp/statvfs-fifo"
echo "PASS statvfs (dont tube nommé sans écrivain)"
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime toolchain/test-videodec2.c -o "$tmp/vd2"
"$tmp/vd2"
echo "PASS Videodec2 NV12 1080p, 1088 lignes et pas de 2048"
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime toolchain/test-capabilities.c -o "$tmp/caps"
"$tmp/caps"
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-mdns.c -o "$tmp/mdns"
timeout 10 "$tmp/mdns"
echo "PASS mDNS ponctuel et UDP unicast en boucle locale"
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-mdns-transport.c -o "$tmp/mdns-transport"
timeout 10 "$tmp/mdns-transport"
echo "PASS transport mDNS ponctuel : états, provenance, fermeture"

"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-keyboard.c -o "$tmp/keyboard"
"$tmp/keyboard"
echo "PASS clavier simulé, perte de focus et reconnexion"
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-lifecycle.c -o "$tmp/lifecycle"
timeout 10 "$tmp/lifecycle"
echo "PASS lifecycle"
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-audio.c -o "$tmp/audio"
timeout 10 "$tmp/audio"
echo "PASS audio"
python3 -B toolchain/test-sdl2-audio-glue.py --cc "${HOST_CC:-clang-${llvm_major}}"
python3 -B toolchain/test-sdl2-pad-glue.py --cc "${HOST_CC:-clang-${llvm_major}}"
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-sanitize-recover=all -Itoolchain toolchain/test-sdl2-egl-teardown.c -o "$tmp/sdl2-egl-teardown"
timeout 10 "$tmp/sdl2-egl-teardown"
echo "PASS SDL2 EGL teardown : résultats natifs simulés et quarantaine"

"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-volumes.c -o "$tmp/volumes"
mkdir "$tmp/clé"
timeout 10 "$tmp/volumes" "$tmp/clé"
echo "PASS volumes"
"${HOST_CXX:-clang++-${llvm_major}}" -std=c++20 -Wall -Wextra -Werror \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    -Dpthread_once=ps4_test_pthread_once \
    -Dpthread_mutexattr_init=ps4_test_pthread_mutexattr_init \
    -Dpthread_mutexattr_settype=ps4_test_pthread_mutexattr_settype \
    -Dpthread_mutex_init=ps4_test_pthread_mutex_init \
    -Dpthread_mutexattr_destroy=ps4_test_pthread_mutexattr_destroy \
    -Dpthread_mutex_lock=ps4_test_pthread_mutex_lock \
    -Dpthread_mutex_unlock=ps4_test_pthread_mutex_unlock \
    -c runtime/ps4_stdio.cpp -o "$tmp/stdio-lock.o"
"${HOST_CXX:-clang++-${llvm_major}}" -std=c++20 -Wall -Wextra -Werror \
    -fsanitize=address,undefined -fno-sanitize-recover=all \
    toolchain/test-stdio-lock.cpp "$tmp/stdio-lock.o" -pthread -o "$tmp/stdio-lock"
for scenario in normal recursive concurrent private once attr type init destroy lock unlock; do
    ASAN_OPTIONS=detect_stack_use_after_return=0 timeout 10 "$tmp/stdio-lock" "$scenario"
done
echo "PASS stdio lock errors and recursion"
"${HOST_CXX:-clang++-${llvm_major}}" -std=c++20 -Wall -Wextra -Werror -Iruntime \
    -fsanitize=address,undefined -fno-sanitize-recover=all toolchain/test-clock-fast.cpp -o "$tmp/clock-fast"
python3 -B toolchain/test-clock-wrapper.py
"$tmp/clock-fast"
# Pointer-compare à O0 : à O2 LLVM peut transformer une comparaison
# d'adresses entières valide en comparaison de pointeurs LLVM instrumentée.
# Conserver aussi une exécution optimisée ASan/UBSan, sans ce faux positif.
for opt in 0 2; do
    sanitizers=address,undefined
    pairs=0
    if [[ $opt == 0 ]]; then sanitizers+=,pointer-compare; pairs=2; fi
    "${HOST_CC:-clang-${llvm_major}}" -std=c11 -O"$opt" -Wall -Wextra -Werror -fno-builtin \
        -fsanitize="$sanitizers" -fno-sanitize-recover=all \
        -Dmemcmp=ps4_test_memcmp -Dbcmp=ps4_test_bcmp -Dmemcpy=ps4_test_memcpy \
        -Dmemmove=ps4_test_memmove -Dmemset=ps4_test_memset \
        -c runtime/ps4_string.c -o "$tmp/string-simd.o"
    "${HOST_CC:-clang-${llvm_major}}" -std=c11 -O"$opt" -Wall -Wextra -Werror \
        -fsanitize="$sanitizers" -fno-sanitize-recover=all \
        toolchain/test-string-simd.c "$tmp/string-simd.o" -o "$tmp/string-simd"
    ASAN_OPTIONS=detect_invalid_pointer_pairs="$pairs" "$tmp/string-simd"
done
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -Iruntime -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-volumes-partial.c -o "$tmp/volumes-partial"
"$tmp/volumes-partial"
"${HOST_CXX:-clang++-${llvm_major}}" -x c++ -std=c++20 -Wall -Wextra -Werror -Iruntime -fsanitize=address,undefined \
    -fno-sanitize-recover=all toolchain/test-volumes-partial.c -o "$tmp/volumes-partial-cpp"
"$tmp/volumes-partial-cpp"
bash toolchain/test-fd-contract.sh "$@"
bash toolchain/test-network-info.sh "$@"
for lang in c cpp; do
    compiler="${HOST_CC:-clang-${llvm_major}}"; std=c11; xlang=c
    if [ "$lang" = cpp ]; then compiler="${HOST_CXX:-clang++-${llvm_major}}"; std=c++20; xlang=c++; fi
    for witness in firmware memory-info mouse mouse-phase audio-port; do
        "$compiler" -std="$std" -Wall -Wextra -Werror -Iruntime -x "$xlang" \
          -fsanitize=address,undefined -fno-sanitize-recover=all "toolchain/test-$witness.c" -o "$tmp/$witness-$lang"
        timeout 10 "$tmp/$witness-$lang"
    done
done
if [ "$#" -ge 1 ]; then bash toolchain/test-cpython-fd-policy.sh "$1"; else bash toolchain/test-cpython-fd-policy.sh; fi
"${HOST_CXX:-clang++-${llvm_major}}" -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all gpu/test-display.cpp -o "$tmp/display"
"$tmp/display"
"${HOST_CC:-clang-${llvm_major}}" -Iruntime -std=c11 -O1 -Wall -Wextra -Werror -ffp-contract=off -fsanitize=address,undefined -fno-sanitize-recover=all toolchain/test-audio-mix.c -o "$tmp/mix"
timeout 15 "$tmp/mix"
python3 -B toolchain/test-diff-orbis-sdk.py
python3 -B toolchain/test-sdk-additive.py
python3 -B toolchain/test-openorbis-coverage.py
python3 -B toolchain/test-orbis-memory-abi.py
python3 -B toolchain/test-network-contract.py
python3 -B toolchain/test-save-contract.py
python3 -B toolchain/test-dialog-contract.py
"${HOST_CC:-clang-${llvm_major}}" -std=c11 -Wall -Wextra -Werror -pthread -fsanitize=address,undefined -fno-sanitize-recover=all toolchain/test-resource-budget.c -o "$tmp/resources"
timeout 10 "$tmp/resources"
if (( $# )); then
    PS4_KIT_MODE=debug "$1/bin/ps4-kit-cc" -DKIT_NATIVE toolchain/test-resource-budget.c -o "$tmp/native-resources"
    python3 -B toolchain/test-compiler-selection.py "$1"
    python3 -B toolchain/test-orbis-abi.py "$1"
    python3 -B toolchain/test-sdk-wchar-limits.py "$1"
    bash toolchain/test-unified-sdk.sh "$1"
    python3 -B toolchain/test-local-runtime.py --sdk "$1"
    bash toolchain/test-llvm-app.sh "$1"
    bash toolchain/test-app-modes.sh "$1"
fi
if (( $# )); then
    for mode in debug release; do
        for driver in ps4-kit-cc ps4-kit-c++; do
            lang=c
            if [[ $driver == ps4-kit-c++ ]]; then lang=c++; fi
            PS4_KIT_MODE=$mode "$1/bin/$driver" -x "$lang" toolchain/test-openorbis-media.c -x none \
                -lSDL2 -lSDL2_image -lSDL2main -lSceFreeType -lSceUserService -lSceVideoOut \
                -lSceAudioOut -lScePad -lSceSysmodule -lcrypt -lresolv -lrt -lutil -lxnet \
                -o "$tmp/media-$mode-$lang"
        done
    done
    echo "PASS OpenOrbis SDL2, SDL2_image, FreeType, stb, C/C++ Debug/Release"
    for mode in debug release; do
        PS4_KIT_MODE=$mode "$1/bin/ps4-kit-c++" -std=c++17 -Wall -Wextra -Werror \
            -c toolchain/test-gles-unpack.cpp -o "$tmp/gles-unpack-$mode.o"
    done
    echo "PASS GLES unpack scope, en-têtes SDK Debug/Release"
fi

# Un seul pilote cible. Les deux normes sont des modes du même compilateur.
printf media >"$tmp/standard-media"
for standard in c++17 c++20; do
    flags=(-std="$standard" -Wall -Wextra -Werror)
    "${HOST_CXX:-clang++-${llvm_major}}" "${flags[@]}" -fsanitize=address,undefined \
        -fno-sanitize-recover=all toolchain/test-standard-cxx.cpp -o "$tmp/standard-host"
    timeout 10 "$tmp/standard-host" "$tmp/standard-media"
    if "$tmp/standard-host" "$tmp/absent"; then
        echo "Échec : fichier absent accepté" >&2
        exit 1
    else
        test "$?" -eq 7
    fi
    echo "PASS hôte $standard, ressources mémoire, recherche et fichiers"
    if (( $# )); then
        for mode in debug release; do
            PS4_KIT_MODE=$mode "$1/bin/ps4-kit-c++" "${flags[@]}" \
                toolchain/test-standard-cxx.cpp -o "$tmp/standard-$mode"
        done
        echo "PASS liaison Orbis $standard Debug/Release"
    fi
done
