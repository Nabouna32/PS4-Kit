/* SPDX-License-Identifier: MIT */
#ifndef PS4KIT_P010_H
#define PS4KIT_P010_H

#include "nv12-copy.h"

/* P010LE forward linear planes: 16-bit little-endian words, UV interleaved.
 * Width and height count luma samples; pitches and measured spans are bytes.
 * Byte copies preserve words as given (no color conversion, endian swap or masking).
 * No GPU format, firmware support or ownership is implied. */
static inline bool ps4kit_p010_measure(size_t width, size_t height,
                                       size_t y_pitch, size_t uv_pitch,
                                       struct ps4kit_nv12_layout *out)
{
    if (!out || !width || !height || width > SIZE_MAX / 2 || y_pitch % 2 || uv_pitch % 2)
        return false;
    const size_t uv_samples = width + width % 2;
    if (uv_samples > SIZE_MAX / 2)
        return false;
    struct ps4kit_nv12_layout layout;
    if (!ps4kit_nv12_measure_plane(width * 2, height, y_pitch, &layout.y) ||
        !ps4kit_nv12_measure_plane(uv_samples * 2, height / 2 + height % 2,
                                   uv_pitch, &layout.uv))
        return false;
    *out = layout;
    return true;
}

/* Views into one CPU allocation, with explicit chroma offset in bytes.
 * Leave both output views unchanged on failure. Return only the bytes
 * needed for the touched rows, not unrelated padding at the end of the allocation. */
static inline bool ps4kit_p010_view(size_t width, size_t height,
                                    const uint8_t *buffer, size_t bytes,
                                    size_t y_pitch, size_t uv_offset, size_t uv_pitch,
                                    struct ps4kit_nv12_input out[2])
{
    struct ps4kit_nv12_layout layout;
    struct ps4kit_nv12_range range;
    if (!out || !ps4kit_p010_measure(width, height, y_pitch, uv_pitch, &layout) ||
        uv_offset % 2 || uv_offset < layout.y.min_bytes || uv_offset > bytes ||
        layout.uv.min_bytes > bytes - uv_offset ||
        !ps4kit_nv12_range_for(buffer, bytes, uv_offset + layout.uv.min_bytes, &range))
        return false;
    const struct ps4kit_nv12_input y = {buffer, layout.y.min_bytes, y_pitch};
    const struct ps4kit_nv12_input uv = {buffer + uv_offset, layout.uv.min_bytes, uv_pitch};
    out[0] = y;
    out[1] = uv;
    return true;
}

/* Reuses the same byte-view structures as NV12; data is P010LE, not NV12. */
static inline bool ps4kit_p010_copy(size_t width, size_t height,
                                   const struct ps4kit_nv12_input source[2],
                                   const struct ps4kit_nv12_output dest[2])
{
    if (!source || !dest)
        return false;
    const struct ps4kit_nv12_input in[2] = {source[0], source[1]};
    const struct ps4kit_nv12_output out[2] = {dest[0], dest[1]};
    struct ps4kit_nv12_layout src_layout, dst_layout;
    return ps4kit_p010_measure(width, height, in[0].pitch, in[1].pitch, &src_layout) &&
           ps4kit_p010_measure(width, height, out[0].pitch, out[1].pitch, &dst_layout) &&
           ps4kit_yuv420_copy_measured(in, out, &src_layout, &dst_layout);
}
#endif
