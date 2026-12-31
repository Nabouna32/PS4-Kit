// SPDX-License-Identifier: MIT
#pragma once
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

// Layout of the visible plane and a possibly padded destination texture.
// This is arithmetic validation, not a proof of the caller's allocation.
// A negative stride starts at the first visible row and walks backwards.
typedef struct {
    size_t pixel_bytes, row_bytes, packed_bytes, right_bytes;
    unsigned right_rows;
    int unpack_pixels;
    int repack;
} Ps4KitPlaneUpload;

static inline unsigned ps4_kit_chroma_extent(unsigned value, unsigned shift)
{
    if (shift >= sizeof(unsigned) * CHAR_BIT) return value != 0;
    const unsigned divisor_mask = (1u << shift) - 1u;
    return (value >> shift) + ((value & divisor_mask) != 0);
}

// If success, plan tells the consumer whether the source must be repacked
// or may be uploaded directly with GL_UNPACK_ROW_LENGTH. No GL call here.
// Result remains intact if geometry/stride cannot be represented.
static inline int ps4_kit_plane_upload_plan(unsigned width, unsigned height,
                                            unsigned texture_width, unsigned texture_height,
                                            int stride, int pixel_bytes, int row_length_available,
                                            Ps4KitPlaneUpload *plan)
{
    if (!plan || !width || !height || !stride || pixel_bytes <= 0 ||
        width > texture_width || height > texture_height ||
        texture_width > INT_MAX || texture_height > INT_MAX)
        return 0;
    const size_t max_offset = (size_t)PTRDIFF_MAX;
    const size_t bytes = (size_t)pixel_bytes;
    if (width > max_offset / bytes) return 0;
    const size_t row = (size_t)width * bytes;
    const uint64_t pitch = stride < 0 ? (uint64_t)-(int64_t)stride : (uint64_t)stride;
    if (pitch < row || height - 1u > (max_offset - row) / pitch ||
        height > max_offset / row)
        return 0;
    const int tight = stride > 0 && pitch == row;
    const int direct = !tight && row_length_available && stride > 0 && stride % pixel_bytes == 0;
    const unsigned right_rows = width < texture_width ? height + (height < texture_height) : 0;
    if (right_rows > max_offset / bytes) return 0;
    const Ps4KitPlaneUpload result = {
        bytes, row, row * height, (size_t)right_rows * bytes, right_rows,
        direct ? stride / pixel_bytes : 0, !tight && !direct
    };
    *plan = result;
    return 1;
}

// GL state must not depend on the previously uploaded texture. The RGB
// padding flag is explicit, for source rows that are padded to four bytes.
static inline int ps4_kit_plane_unpack_alignment(unsigned pixel_bytes, int pads_to_four)
{
    if (!pixel_bytes) return 0;
    if (pads_to_four || pixel_bytes % 4u == 0) return 4;
    return pixel_bytes % 2u == 0 ? 2 : 1;
}
