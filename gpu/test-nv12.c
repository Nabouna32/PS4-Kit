/* SPDX-License-Identifier: MIT */
#include "nv12-copy.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "NV12 check failed at %d: %s\n", __LINE__, #expr); \
    return EXIT_FAILURE; \
} } while (0)

static int test_copy(void)
{
    uint8_t y[21], uv[15], dy[34], duv[30];
    for (size_t i = 0; i < sizeof(y); ++i)
        y[i] = (uint8_t)(i + 1);
    for (size_t i = 0; i < sizeof(uv); ++i)
        uv[i] = (uint8_t)(i + 100);
    memset(dy, 0xCC, sizeof(dy));
    memset(duv, 0xCC, sizeof(duv));

    const struct ps4kit_nv12_input src[2] = {{y, sizeof(y), 8}, {uv, sizeof(uv), 9}};
    struct ps4kit_nv12_output dst[2] = {{dy, 29, 12}, {duv, 20, 14}};
    --dst[1].bytes;
    CHECK(!ps4kit_nv12_copy(5, 3, src, dst));
    ++dst[1].bytes;
    const struct ps4kit_nv12_input short_uv[2] = {{y, sizeof(y), 8}, {uv, sizeof(uv) - 1, 9}};
    CHECK(!ps4kit_nv12_copy(5, 3, short_uv, dst));
    const struct ps4kit_nv12_output overlap[2] = {{dy, sizeof(dy), 12}, {dy + 3, 31, 14}};
    CHECK(!ps4kit_nv12_copy(5, 3, src, overlap));
    const struct ps4kit_nv12_output source_alias[2] = {{dy, sizeof(dy), 12}, {y, sizeof(y), 14}};
    CHECK(!ps4kit_nv12_copy(5, 3, src, source_alias));
    CHECK(!ps4kit_nv12_copy(5, 3, NULL, dst));
    for (size_t i = 0; i < sizeof(dy); ++i)
        CHECK(dy[i] == 0xCC);
    for (size_t i = 0; i < sizeof(duv); ++i)
        CHECK(duv[i] == 0xCC);

    CHECK(ps4kit_nv12_copy(5, 3, src, dst));
    for (size_t i = 0; i < sizeof(dy); ++i) {
        const size_t row = i / 12, col = i % 12;
        CHECK(dy[i] == (row < 3 && col < 5 ? y[row * 8 + col] : 0xCC));
    }
    for (size_t i = 0; i < sizeof(duv); ++i) {
        const size_t row = i / 14, col = i % 14;
        CHECK(duv[i] == (row < 2 && col < 6 ? uv[row * 9 + col] : 0xCC));
    }
    return EXIT_SUCCESS;
}

int main(void)
{
    struct ps4kit_nv12_layout layout;
    CHECK(ps4kit_nv12_measure(1920, 1080, 1920, 1920, &layout));
    CHECK(layout.y.row_bytes == 1920 && layout.y.rows == 1080);
    CHECK(layout.y.min_bytes == 2073600 && layout.uv.min_bytes == 1036800);

    CHECK(ps4kit_nv12_measure(5, 3, 8, 12, &layout));
    CHECK(layout.y.row_bytes == 5 && layout.y.rows == 3 && layout.y.min_bytes == 21);
    CHECK(layout.uv.row_bytes == 6 && layout.uv.rows == 2 && layout.uv.min_bytes == 18);
    CHECK(!ps4kit_nv12_measure(5, 3, 4, 12, &layout));
    CHECK(!ps4kit_nv12_measure(5, 3, 8, 5, &layout));
    CHECK(!ps4kit_nv12_measure(0, 3, 8, 8, &layout));
    CHECK(!ps4kit_nv12_measure(5, 0, 8, 8, &layout));
    CHECK(!ps4kit_nv12_measure(5, 3, 8, 8, NULL));
    CHECK(!ps4kit_nv12_measure(SIZE_MAX, 1, SIZE_MAX, SIZE_MAX, &layout));
    CHECK(!ps4kit_nv12_measure(4, 2, SIZE_MAX, 4, &layout));
    CHECK(!ps4kit_nv12_measure(4, 3, 4, SIZE_MAX, &layout));
    CHECK(!ps4kit_nv12_measure(4, SIZE_MAX, 4, 4, &layout));
    CHECK(layout.y.min_bytes == 21 && layout.uv.min_bytes == 18);

    CHECK(ps4kit_nv12_measure(1, 1, SIZE_MAX, SIZE_MAX, &layout));
    CHECK(layout.y.min_bytes == 1 && layout.uv.min_bytes == 2);
    CHECK(test_copy() == EXIT_SUCCESS);
    puts("NV12 linear layouts and copy PASS");
    return EXIT_SUCCESS;
}
