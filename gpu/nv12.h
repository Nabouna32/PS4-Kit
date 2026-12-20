/* SPDX-License-Identifier: MIT */
#ifndef PS4KIT_NV12_H
#define PS4KIT_NV12_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct ps4kit_nv12_plane {
    size_t row_bytes;
    size_t rows;
    size_t min_bytes;
};

struct ps4kit_nv12_layout {
    struct ps4kit_nv12_plane y;
    struct ps4kit_nv12_plane uv;
};

static inline bool ps4kit_nv12_measure_plane(size_t row_bytes, size_t rows,
                                              size_t pitch, struct ps4kit_nv12_plane *out)
{
    if (!out || !row_bytes || !rows || pitch < row_bytes ||
        rows - 1 > (SIZE_MAX - row_bytes) / pitch)
        return false;
    out->row_bytes = row_bytes;
    out->rows = rows;
    out->min_bytes = (rows - 1) * pitch + row_bytes;
    return true;
}

/* Independently pitched, forward, CPU-readable planes. min_bytes includes
 * only the visible bytes of the last row, not its trailing padding.
 * No plane placement, alignment, tiling or memory lifetime is implied.
 * On failure, *out is not modified. */
static inline bool ps4kit_nv12_measure(size_t width, size_t height,
                                       size_t y_pitch, size_t uv_pitch,
                                       struct ps4kit_nv12_layout *out)
{
    struct ps4kit_nv12_layout layout;
    if (!out || !width || width == SIZE_MAX || !height ||
        !ps4kit_nv12_measure_plane(width, height, y_pitch, &layout.y) ||
        !ps4kit_nv12_measure_plane(width + width % 2, height / 2 + height % 2,
                                   uv_pitch, &layout.uv))
        return false;
    *out = layout;
    return true;
}

#endif
