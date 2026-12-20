#ifndef PS4_D3D9_CAPS_H
#define PS4_D3D9_CAPS_H

#include "ps4_d3d9.h"

namespace ps4kit::d3d9_caps {

constexpr bool clear_flags(uint32_t flags)
{
    return flags == D3DCLEAR_TARGET;
}

// Both Vulkan pipelines are currently screen-space, opaque and double-sided.
constexpr bool render_state(uint32_t state, uint32_t value)
{
    switch (state) {
    case D3DRS_ZENABLE:
    case D3DRS_ALPHABLENDENABLE:
        return value == 0;
    case D3DRS_CULLMODE:
        return value == D3DCULL_NONE;
    default:
        return false;
    }
}

constexpr bool vertex_format(uint32_t format)
{
    constexpr auto base = D3DFVF_XYZRHW | D3DFVF_DIFFUSE;
    return format == base || format == (base | D3DFVF_TEX1);
}

}  // namespace ps4kit::d3d9_caps
#endif
