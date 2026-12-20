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

static int test_view(void)
{
    uint8_t allocation[64] = {0};
    struct ps4kit_nv12_input view[2] = {{NULL, 1, 2}, {NULL, 3, 4}};
    CHECK(!ps4kit_nv12_view(5, 3, allocation, 40, 8, 23, 12, view));
    CHECK(!ps4kit_nv12_view(5, 3, allocation, 64, 8, 20, 12, view));
    CHECK(!ps4kit_nv12_view(5, 3, allocation, 64, 8, 65, 12, view));
    CHECK(!ps4kit_nv12_view(5, 3, allocation, 64, 8, 23, 5, view));
    CHECK(!ps4kit_nv12_view(5, 3, NULL, 64, 8, 23, 12, view));
    CHECK(!ps4kit_nv12_view(5, 3, allocation, 64, 8, 23, 12, NULL));
    CHECK(!ps4kit_nv12_view(5, 3, allocation, SIZE_MAX, 8, SIZE_MAX - 17, 12, view));
    CHECK(!ps4kit_nv12_view(5, 3, allocation, SIZE_MAX, 8, SIZE_MAX - 18, 12, view));
    CHECK(view[0].data == NULL && view[0].bytes == 1 && view[0].pitch == 2);
    CHECK(view[1].data == NULL && view[1].bytes == 3 && view[1].pitch == 4);

    CHECK(ps4kit_nv12_view(5, 3, allocation, 41, 8, 23, 12, view));
    CHECK(view[0].data == allocation && view[0].bytes == 21 && view[0].pitch == 8);
    CHECK(view[1].data == allocation + 23 && view[1].bytes == 18 && view[1].pitch == 12);
    allocation[40] = 77;
    CHECK(view[1].data[view[1].bytes - 1] == 77);
    CHECK(ps4kit_nv12_view(5, 3, allocation, 39, 8, 21, 12, view));
    CHECK(view[1].data == allocation + 21 && view[1].bytes == 18);
    CHECK(ps4kit_nv12_view(1, 1, allocation, 3, 1, 1, 2, view));
    CHECK(view[0].bytes == 1 && view[1].bytes == 2);
    return EXIT_SUCCESS;
}

static int test_copy_matrix(void)
{
    size_t accepted = 0, rejected = 0;
    for (size_t w = 1; w <= 16; ++w) {
        for (size_t h = 1; h <= 16; ++h) {
            for (unsigned mode = 0; mode < 16; ++mode) {
                uint8_t input[2][512], output[2][512];
                const size_t visible[2] = {w, 2 * ((w + 1) / 2)};
                const size_t rows[2] = {h, (h + 1) / 2};
                const size_t pitches[4] = {
                    visible[0] + ((mode & 1u) ? 3 : 0),
                    visible[1] + ((mode & 2u) ? 5 : 0),
                    visible[0] + ((mode & 4u) ? 7 : 0),
                    visible[1] + ((mode & 8u) ? 9 : 0)
                };
                struct ps4kit_nv12_input in[2];
                struct ps4kit_nv12_output out[2];
                for (size_t plane = 0; plane < 2; ++plane) {
                    const size_t in_bytes = (rows[plane] - 1) * pitches[plane] + visible[plane];
                    const size_t out_bytes = (rows[plane] - 1) * pitches[plane + 2] + visible[plane];
                    CHECK(in_bytes <= sizeof(input[plane]) && out_bytes <= sizeof(output[plane]));
                    in[plane].data = input[plane];
                    in[plane].bytes = in_bytes;
                    in[plane].pitch = pitches[plane];
                    out[plane].data = output[plane];
                    out[plane].bytes = out_bytes;
                    out[plane].pitch = pitches[plane + 2];
                    for (size_t i = 0; i < sizeof(input[plane]); ++i)
                        input[plane][i] = (uint8_t)(17 * i + 37 * plane + w + h);
                }
                memset(output, 0xCC, sizeof(output));
                for (size_t truncated = 0; truncated < 4; ++truncated) {
                    size_t *bytes = truncated < 2 ? &in[truncated].bytes : &out[truncated - 2].bytes;
                    --*bytes;
                    CHECK(!ps4kit_nv12_copy(w, h, in, out));
                    ++*bytes;
                    for (size_t plane = 0; plane < 2; ++plane)
                        for (size_t i = 0; i < sizeof(output[plane]); ++i)
                            CHECK(output[plane][i] == 0xCC);
                    ++rejected;
                }
                CHECK(ps4kit_nv12_copy(w, h, in, out));
                for (size_t plane = 0; plane < 2; ++plane) {
                    for (size_t i = 0; i < sizeof(output[plane]); ++i) {
                        const size_t row = i / pitches[plane + 2], col = i % pitches[plane + 2];
                        CHECK(output[plane][i] == (row < rows[plane] && col < visible[plane]
                            ? input[plane][row * pitches[plane] + col] : 0xCC));
                    }
                }
                ++accepted;
            }
        }
    }
    printf("NV12 matrix: %zu exact copies, %zu undersized inputs/outputs rejected\n",
           accepted, rejected);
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
    CHECK(!ps4kit_nv12_measure_plane(1, 1, 1, NULL));
    uint8_t byte = 0;
    CHECK(!ps4kit_nv12_range_for(&byte, 1, 1, NULL));
    CHECK(test_view() == EXIT_SUCCESS);
    CHECK(test_copy() == EXIT_SUCCESS);
    CHECK(test_copy_matrix() == EXIT_SUCCESS);
    puts("NV12 linear layouts and copy PASS");
    return EXIT_SUCCESS;
}
