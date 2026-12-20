#!/usr/bin/env bash
# Host-only assertions against the real D3D9 layer; accepts a directory containing Vulkan headers.
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
include=${1:-/usr/include}
test -r "$include/vulkan/vulkan.h"
# Expose Vulkan alone, not unrelated libc headers when using an exported SDK.
mkdir "$tmp/headers"
ln -s "$(realpath "$include/vulkan")" "$tmp/headers/vulkan"
if test -d "$include/vk_video"; then ln -s "$(realpath "$include/vk_video")" "$tmp/headers/vk_video"; fi
for shader in rhw.vert solid.frag rhw_tex.vert textured.frag; do
    "${GLSLANG:-glslangValidator}" -V --quiet --vn "${shader//./_}" -o "$tmp/$shader.h" "$root/gpu/d3d9-shaders/$shader"
done
"${HOST_CXX:-c++}" -std=c++20 -ffunction-sections -fdata-sections -fsanitize=undefined \
    -I"$root/runtime" -I"$tmp" -isystem "$tmp/headers" \
    "$root/gpu/test-d3d9-present.cpp" -Wl,--gc-sections -o "$tmp/test"
"$tmp/test"
echo 'Contrat de présentation D3D9 vérifié sur hôte (appels Vulkan simulés).'
