/* SPDX-License-Identifier: MIT */
#include "p010.h"
#include <assert.h>

static void test_view(void)
{
    uint8_t frame[64] = {0};
    struct ps4kit_nv12_input planes[2] = {{frame, 9, 8}, {frame, 5, 6}};
    assert(!ps4kit_p010_view(3, 3, frame, sizeof(frame), 8, 20, 10, planes));
    assert(!ps4kit_p010_view(3, 3, frame, sizeof(frame), 8, 23, 10, planes));
    assert(!ps4kit_p010_view(3, 3, frame, 41, 8, 24, 10, planes));
    assert(!ps4kit_p010_view(3, 3, NULL, 42, 8, 24, 10, planes));
    assert(planes[0].data == frame && planes[0].bytes == 9 && planes[0].pitch == 8);
    assert(planes[1].data == frame && planes[1].bytes == 5 && planes[1].pitch == 6);
    assert(ps4kit_p010_view(3, 3, frame, sizeof(frame), 8, 24, 10, planes));
    assert(planes[0].data == frame && planes[0].bytes == 22 && planes[0].pitch == 8);
    assert(planes[1].data == frame + 24 && planes[1].bytes == 18 && planes[1].pitch == 10);
    assert(ps4kit_p010_view(3, 3, frame, 40, 8, 22, 10, planes));
    assert(planes[1].data == frame + 22);
}

int main(void)
{
    test_view();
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
