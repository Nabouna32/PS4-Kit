#include "ps4_d3d9_caps.h"

using namespace ps4kit::d3d9_caps;

constexpr bool check_masks()
{
    for (uint32_t flag = 0; flag < 256; ++flag) {
        if (clear_flags(flag) != (flag == D3DCLEAR_TARGET))
            return false;
    }
    for (uint32_t flag = 0; flag < 1024; ++flag) {
        if (vertex_format(flag) != (flag == 0x044 || flag == 0x144))
            return false;
    }
    return true;
}

constexpr bool check_render_states()
{
    for (uint32_t state = 0; state < 256; ++state) {
        for (uint32_t value = 0; value < 32; ++value) {
            const bool expected =
                ((state == D3DRS_ZENABLE || state == D3DRS_ALPHABLENDENABLE) && value == 0) ||
                (state == D3DRS_CULLMODE && value == D3DCULL_NONE);
            if (render_state(state, value) != expected)
                return false;
        }
    }
    return true;
}

static_assert(check_masks());
static_assert(check_render_states());
static_assert(!clear_flags(UINT32_MAX));
static_assert(!vertex_format(0x80000144));
static_assert(!render_state(UINT32_MAX, 0));
static_assert(!render_state(D3DRS_CULLMODE, UINT32_MAX));
