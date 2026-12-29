#!/usr/bin/env bash
# Offline candidate only. Supply the original GPL-2.0-or-later shadPS4 header:
# https://raw.githubusercontent.com/shadps4-emu/shadPS4/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec.h
# No firmware calls, SDK exports or linked objects.
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/orbis-runtime.lock"
llvm_major="${LLVM_VERSION%%.*}"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp -- "${1:?path to videodec.h}" "$tmp/videodec.h"
cd "$tmp"
echo '193c13a5021d228ae8b14591f9f677a2af3defa9657482b3e8c27de2e117e872  videodec.h' | sha256sum -c -
mkdir common
cat >common/types.h <<'TYPES'
using u8 = __UINT8_TYPE__;
using u16 = __UINT16_TYPE__;
using u32 = __UINT32_TYPE__;
using s32 = __INT32_TYPE__;
using u64 = __UINT64_TYPE__;
#define PS4_SYSV_ABI __attribute__((sysv_abi))
TYPES
cat >check.cpp <<'CPP'
#include "videodec.h"
using namespace Libraries::Videodec;
using Config = OrbisVideodecConfigInfo;
using Resources = OrbisVideodecResourceInfo;
using Decoder = OrbisVideodecCtrl;
using Input = OrbisVideodecInputData;
using Frame = OrbisVideodecFrameBuffer;
using Picture = OrbisVideodecPictureInfo;
static_assert(sizeof(void*) == 8 && sizeof(wchar_t) == 2);
#define LAYOUT(T, bytes, field, offset) static_assert(sizeof(T) == bytes && alignof(T) == 8 && __builtin_offsetof(T, field) == offset)
LAYOUT(Config, 40, videodecFlags, 32);
LAYOUT(Resources, 56, frameBufferAlignment, 48);
LAYOUT(Decoder, 24, handle, 8);
LAYOUT(Input, 48, ptsData, 24);
LAYOUT(Frame, 24, frameBufferSize, 16);
LAYOUT(Picture, 112, codec, 48);
// Output metadata needed to distinguish a valid picture from an error and to
// interpret its visible dimensions independently from the pitch.
#define FIELD(T, field, type, offset) \
    static_assert(__is_same(decltype(T::field), type) && __builtin_offsetof(T, field) == offset, \
                  #T "." #field " ABI")
FIELD(Frame, pFrameBuffer, void*, 8);
FIELD(Frame, frameBufferSize, __UINT64_TYPE__, 16);
FIELD(Picture, isValid, __UINT32_TYPE__, 8);
FIELD(Picture, frameWidth, __UINT32_TYPE__, 16);
FIELD(Picture, framePitch, __UINT32_TYPE__, 20);
FIELD(Picture, frameHeight, __UINT32_TYPE__, 24);
FIELD(Picture, isErrorPic, __UINT32_TYPE__, 28);
FIELD(Picture, ptsData, __UINT64_TYPE__, 32);
FIELD(Picture, attachedData, __UINT64_TYPE__, 40);
#define API(name, ...) static_assert(__is_same(decltype(&sceVideodec##name), int (*)(__VA_ARGS__)))
API(QueryResourceInfo, const Config*, Resources*);
API(CreateDecoder, const Config*, const Resources*, Decoder*);
API(Decode, Decoder*, const Input*, Frame*, Picture*);
API(Flush, Decoder*, Frame*, Picture*);
API(Reset, Decoder*);
API(DeleteDecoder, Decoder*);
// MapMemory is a stub in this reference: no firmware contract inferred.
CPP
flags=(--target=x86_64-pc-freebsd12-elf -fshort-wchar -std=c++17 -Werror -fsyntax-only)
clang++-${llvm_major} "${flags[@]}" check.cpp
# A packed layout must fail specifically on a layout assertion.
if clang++-${llvm_major} "${flags[@]}" -fpack-struct=1 check.cpp 2>negative.log; then
    echo 'Unexpected packed ABI acceptance' >&2
    exit 1
fi
grep -q 'static assertion failed' negative.log
# Change a field type without affecting its size, alignment or offset.
mv videodec.h original-videodec.h
sed 's/u32 frameHeight;/s32 frameHeight;/' original-videodec.h >videodec.h
if clang++-${llvm_major} "${flags[@]}" check.cpp 2>negative.log; then
    echo 'Unexpected signed height acceptance' >&2
    exit 1
fi
grep -q 'Picture.frameHeight ABI' negative.log
echo 'Videodec candidate layout, metadata and signatures PASS; packed layout and signed height rejected. Firmware untested.'
