#!/usr/bin/env bash
# Offline candidate only. Supply the original GPL-2.0-or-later shadPS4 header:
# https://raw.githubusercontent.com/shadps4-emu/shadPS4/620a7e1348746cca129265ced1e489e5c127bc5a/src/core/libraries/videodec/videodec.h
# No firmware calls, SDK exports or linked objects.
set -euo pipefail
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
static_assert(__builtin_offsetof(Picture, framePitch) == 20);
static_assert(__builtin_offsetof(Picture, ptsData) == 32);
#define API(name, ...) static_assert(__is_same(decltype(&sceVideodec##name), int (*)(__VA_ARGS__)))
API(QueryResourceInfo, const Config*, Resources*);
API(CreateDecoder, const Config*, const Resources*, Decoder*);
API(Decode, Decoder*, const Input*, Frame*, Picture*);
API(Flush, Decoder*, Frame*, Picture*);
API(Reset, Decoder*);
API(DeleteDecoder, Decoder*);
CPP
flags=(--target=x86_64-pc-freebsd12-elf -fshort-wchar -std=c++17 -Werror -fsyntax-only)
clang++-22 "${flags[@]}" check.cpp
# A packed layout must fail specifically on a layout assertion.
if clang++-22 "${flags[@]}" -fpack-struct=1 check.cpp 2>negative.log; then
    echo 'Unexpected packed ABI acceptance' >&2
    exit 1
fi
grep -q 'static assertion failed' negative.log
echo 'Videodec candidate layout and signatures PASS, packed layout rejected. Firmware untested.'
