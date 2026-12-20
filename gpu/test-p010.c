/* SPDX-License-Identifier: MIT */
#include "p010.h"
#include <assert.h>

int main(void)
{
    struct ps4kit_nv12_layout layout;
    assert(ps4kit_p010_measure(3, 3, 8, 10, &layout));
    assert(layout.y.row_bytes == 6 && layout.y.rows == 3 && layout.y.min_bytes == 22);
    assert(layout.uv.row_bytes == 8 && layout.uv.rows == 2 && layout.uv.min_bytes == 18);
    assert(!ps4kit_p010_measure(3, 3, 7, 10, &layout));
    assert(!ps4kit_p010_measure(3, 3, 8, 9, &layout));
    assert(!ps4kit_p010_measure(SIZE_MAX / 2, 1, SIZE_MAX - 1, SIZE_MAX - 1, &layout));
    assert(!ps4kit_p010_measure(2, SIZE_MAX, 8, 8, &layout));
    assert(layout.y.row_bytes == 6 && layout.uv.min_bytes == 18);

    uint8_t y[22], uv[18], dst_y[18], dst_uv[16];
    for (size_t i = 0; i < sizeof(y); ++i) y[i] = (uint8_t)(3 * i);
    for (size_t i = 0; i < sizeof(uv); ++i) uv[i] = (uint8_t)(77 + i);
    memset(dst_y, 0xA5, sizeof(dst_y));
    memset(dst_uv, 0xA5, sizeof(dst_uv));
    const struct ps4kit_nv12_input inputs[2] = {{y, sizeof(y), 8}, {uv, sizeof(uv), 10}};
    struct ps4kit_nv12_output outputs[2] = {{dst_y, sizeof(dst_y), 6}, {dst_uv, sizeof(dst_uv)-1, 8}};
    assert(!ps4kit_p010_copy(3, 3, inputs, outputs));
    for (size_t i = 0; i < sizeof(dst_y); ++i) assert(dst_y[i] == 0xA5);
    for (size_t i = 0; i < sizeof(dst_uv); ++i) assert(dst_uv[i] == 0xA5);
    outputs[1].bytes = sizeof(dst_uv);
    assert(ps4kit_p010_copy(3, 3, inputs, outputs));
    for (size_t i = 0; i < 3; ++i) assert(!memcmp(y+i*8, dst_y+i*6, 6));
    for (size_t i = 0; i < 2; ++i) assert(!memcmp(uv+i*10, dst_uv+i*8, 8));
    outputs[1].data = y;
    assert(!ps4kit_p010_copy(3, 3, inputs, outputs));
    for (size_t i = 0; i < 3; ++i) assert(!memcmp(y+i*8, dst_y+i*6, 6));
}
