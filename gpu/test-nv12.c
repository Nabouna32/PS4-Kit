/* SPDX-License-Identifier: MIT */
#include "nv12.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "NV12 check failed at %d: %s\n", __LINE__, #expr); \
    return EXIT_FAILURE; \
} } while (0)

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
    puts("NV12 linear layouts PASS");
    return EXIT_SUCCESS;
}
