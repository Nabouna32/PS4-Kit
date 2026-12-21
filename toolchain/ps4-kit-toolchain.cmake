# The kit's CMake toolchain: love-ps4's (PacBrew ps4.cmake: ld.lld called directly, OpenOrbis CRT and
# C library) with clang 22 + libc++ 22 instead of clang 12 + libc++ 12. libc++ 22 is built by
# toolchain/build-libcxx.sh into PS4_SYSROOT together with the libc-overlay headers (FreeBSD values
# for the musl headers' clock ids, mmap flags and signals).
#
#   cmake -DCMAKE_TOOLCHAIN_FILE=~/ps4-kit/toolchain/ps4-kit-toolchain.cmake ...
#   include(~/ps4-kit/ps4-kit.cmake) in the project (or -DCMAKE_PROJECT_<name>_INCLUDE=...)
#
# The port's own libraries (Boost, SDL, FFmpeg, ...) are found in PS4_SYSROOT ahead of PacBrew's.

if (DEFINED ENV{OPENORBIS})
    set(OPENORBIS $ENV{OPENORBIS})
else ()
    set(OPENORBIS /opt/pacbrew/ps4/openorbis)
endif ()
include(${OPENORBIS}/cmake/ps4.cmake)

if (DEFINED ENV{PS4_SYSROOT})
    set(PS4_SYSROOT $ENV{PS4_SYSROOT})
elseif (NOT DEFINED PS4_SYSROOT)
    set(PS4_SYSROOT $ENV{HOME}/ps4kit-build/sysroot)
endif ()
# Keep the CMake choice in sync with env.sh and the runtime build scripts.
# A different compiler must use a separate build directory.
if (DEFINED ENV{CLANG_VER} AND NOT "$ENV{CLANG_VER}" STREQUAL "")
    if (DEFINED CLANG_VER AND NOT "${CLANG_VER}" STREQUAL "$ENV{CLANG_VER}")
        message(FATAL_ERROR "Conflicting CLANG_VER in CMake and the environment")
    endif ()
    set(CLANG_VER "$ENV{CLANG_VER}")
elseif (NOT DEFINED CLANG_VER)
    set(CLANG_VER 22)
endif ()
if (NOT "${CLANG_VER}" MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "CLANG_VER must be a positive LLVM major version")
endif ()
if (DEFINED PS4_KIT_CONFIGURED_CLANG_VER AND
        NOT "${PS4_KIT_CONFIGURED_CLANG_VER}" STREQUAL "${CLANG_VER}")
    message(FATAL_ERROR "CLANG_VER changed: use a new build directory")
endif ()

if (NOT "${CLANG_VER}" STREQUAL "22")
    message(FATAL_ERROR "PS4 Kit exige LLVM 22")
endif ()
if (NOT EXISTS "${PS4_SYSROOT}/libc-overlay/bits/stat.h")
    message(FATAL_ERROR "PS4 Kit exige un sysroot avec le bon agencement de struct stat")
endif ()
file(READ "${PS4_SYSROOT}/libc-overlay/bits/stat.h" _stat_header)
if (NOT _stat_header MATCHES "uint16_t st_mode;")
    message(FATAL_ERROR "PS4 Kit exige un sysroot avec le bon agencement de struct stat")
endif ()

find_program(PS4_MODERN_CC clang-${CLANG_VER} REQUIRED)
find_program(PS4_MODERN_CXX clang++-${CLANG_VER} REQUIRED)
# find_program reuses its cache, including in trees configured before this guard.
foreach (_lang IN ITEMS CC CXX)
    if (_lang STREQUAL "CC")
        set(_expected_name "clang-${CLANG_VER}")
    else ()
        set(_expected_name "clang++-${CLANG_VER}")
    endif ()
    get_filename_component(_actual_name "${PS4_MODERN_${_lang}}" NAME)
    if (NOT EXISTS "${PS4_MODERN_${_lang}}" OR NOT "${_actual_name}" STREQUAL "${_expected_name}")
        message(FATAL_ERROR "Cached compiler does not match CLANG_VER: use a new build directory")
    endif ()
endforeach ()
set(CLANG_VER "${CLANG_VER}" CACHE STRING "LLVM compiler major version" FORCE)
set(PS4_KIT_CONFIGURED_CLANG_VER "${CLANG_VER}" CACHE INTERNAL "Configured LLVM compiler major")
set(CMAKE_C_COMPILER ${PS4_MODERN_CC} CACHE PATH "" FORCE)
set(CMAKE_CXX_COMPILER ${PS4_MODERN_CXX} CACHE PATH "" FORCE)
set(CMAKE_ASM_COMPILER ${PS4_MODERN_CC} CACHE PATH "" FORCE)

# Same flags as ps4.cmake, plus the libc overlay ahead of the OpenOrbis C headers, and code for the
# PS4's CPU (AMD Jaguar: SSE4.2, AVX, BMI1, F16C, MOVBE; no AVX2) rather than baseline x86-64 (SSE2).
# No -I for PacBrew's port libraries (usr/include: old fmt, SDL2, ...): an -I is searched before every
# target's own include directories, so those headers would hide the versions a project builds itself.
set(_ps4_c_flags
  "-target x86_64-pc-freebsd12-elf \
   -D_GNU_SOURCE -D__PS4__ -D__OPENORBIS__ -D__ORBIS__ \
   -DPS4 -D__BSD_VISIBLE -D_BSD_SOURCE \
   -fPIC -fshort-wchar -funwind-tables -march=btver2 \
   -isysroot ${OPENORBIS} -isystem ${PS4_SYSROOT}/libc-overlay -isystem ${OPENORBIS}/include")
set(CMAKE_ASM_FLAGS_INIT "${_ps4_c_flags}")
set(CMAKE_C_FLAGS_INIT "${_ps4_c_flags}")
# libc++ 22 headers replace the OpenOrbis libc++ 12 ones and must come before the C headers.
set(CMAKE_CXX_FLAGS_INIT "-nostdinc++ -isystem ${PS4_SYSROOT}/include/c++/v1 ${_ps4_c_flags}")

set(CMAKE_CXX_STANDARD_LIBRARIES
    "${CMAKE_C_STANDARD_LIBRARIES} ${PS4_SYSROOT}/lib/libc++.a ${PS4_SYSROOT}/lib/libc++abi.a ${PS4_SYSROOT}/lib/libunwind.a")

list(PREPEND CMAKE_FIND_ROOT_PATH ${PS4_SYSROOT})
# pthreads are in libkernel, but CMake's probe programs don't link: FindThreads is told.
set(CMAKE_HAVE_LIBC_PTHREAD 1 CACHE INTERNAL "")
set(CMAKE_THREAD_LIBS_INIT "" CACHE INTERNAL "")
set(Threads_FOUND TRUE CACHE INTERNAL "")
set(CMAKE_TRY_COMPILE_PLATFORM_VARIABLES OPENORBIS PS4_SYSROOT CLANG_VER CMAKE_FIND_ROOT_PATH)
