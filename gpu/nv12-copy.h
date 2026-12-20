/* SPDX-License-Identifier: MIT */
#ifndef PS4KIT_NV12_COPY_H
#define PS4KIT_NV12_COPY_H

#include "nv12.h"
#include <string.h>

struct ps4kit_nv12_input {
    const uint8_t *data;
    size_t bytes;
    size_t pitch;
};

struct ps4kit_nv12_output {
    uint8_t *data;
    size_t bytes;
    size_t pitch;
};

struct ps4kit_nv12_range {
    uintptr_t begin;
    uintptr_t end;
};

static inline bool ps4kit_nv12_range_for(const void *data, size_t capacity,
                                        size_t span, struct ps4kit_nv12_range *range)
{
    const uintptr_t start = (uintptr_t)data;
    if (!range || !data || span > capacity || span > UINTPTR_MAX - start)
        return false;
    range->begin = start;
    range->end = start + span;
    return true;
}

/* Internal view construction after validating the format's measured geometry. */
static inline bool ps4kit_yuv420_view_measured(const uint8_t *buffer, size_t bytes,
                                              size_t y_pitch, size_t uv_offset, size_t uv_pitch,
                                              const struct ps4kit_nv12_layout *layout,
                                              struct ps4kit_nv12_input out[2])
{
    struct ps4kit_nv12_range range;
    if (!out || uv_offset < layout->y.min_bytes || uv_offset > bytes ||
        layout->uv.min_bytes > bytes - uv_offset ||
        !ps4kit_nv12_range_for(buffer, bytes, uv_offset + layout->uv.min_bytes, &range))
        return false;
    const struct ps4kit_nv12_input y = {buffer, layout->y.min_bytes, y_pitch};
    const struct ps4kit_nv12_input uv = {buffer + uv_offset, layout->uv.min_bytes, uv_pitch};
    out[0] = y;
    out[1] = uv;
    return true;
}

/* Return two read-only views inside one forward linear CPU allocation.
 * Y starts at buffer; uv_offset, bytes and pitches are supplied in bytes.
 * Only the touched spans are returned. Failure leaves out unchanged.
 * The caller owns the allocation and synchronization. */
static inline bool ps4kit_nv12_view(size_t width, size_t height,
                                    const uint8_t *buffer, size_t bytes,
                                    size_t y_pitch, size_t uv_offset, size_t uv_pitch,
                                    struct ps4kit_nv12_input out[2])
{
    struct ps4kit_nv12_layout layout;
    return ps4kit_nv12_measure(width, height, y_pitch, uv_pitch, &layout) &&
           ps4kit_yuv420_view_measured(buffer, bytes, y_pitch, uv_offset, uv_pitch, &layout, out);
}

/* Internal common copy for the two byte-addressed planes of a measured 4:2:0
 * image. Validate every span before writing, even if only one plane is padded. */
static inline bool ps4kit_yuv420_copy_measured(const struct ps4kit_nv12_input in[2],
                                              const struct ps4kit_nv12_output out[2],
                                              const struct ps4kit_nv12_layout *src_layout,
                                              const struct ps4kit_nv12_layout *dst_layout)
{
    struct ps4kit_nv12_range ranges[4];
    if (!ps4kit_nv12_range_for(in[0].data, in[0].bytes, src_layout->y.min_bytes, &ranges[0]) ||
        !ps4kit_nv12_range_for(in[1].data, in[1].bytes, src_layout->uv.min_bytes, &ranges[1]) ||
        !ps4kit_nv12_range_for(out[0].data, out[0].bytes, dst_layout->y.min_bytes, &ranges[2]) ||
        !ps4kit_nv12_range_for(out[1].data, out[1].bytes, dst_layout->uv.min_bytes, &ranges[3]))
        return false;

    for (size_t i = 0; i < 4; ++i) {
        for (size_t j = i + 1; j < 4; ++j) {
            if (ranges[i].begin < ranges[j].end && ranges[j].begin < ranges[i].end)
                return false;
        }
    }

    const struct ps4kit_nv12_plane planes[2] = {src_layout->y, src_layout->uv};
    for (size_t i = 0; i < 2; ++i) {
        /* With equal visible pitches the validated span has no padding. */
        if (in[i].pitch == planes[i].row_bytes && out[i].pitch == planes[i].row_bytes) {
            memcpy(out[i].data, in[i].data, planes[i].min_bytes);
            continue;
        }
        for (size_t row = 0; row < planes[i].rows; ++row)
            memcpy(out[i].data + row * out[i].pitch, in[i].data + row * in[i].pitch,
                   planes[i].row_bytes);
    }
    return true;
}

/* CPU-accessible planes Y then UV. Allocations and synchronization remain
 * the caller's responsibility. The touched spans must be disjoint;
 * rejected calls do not modify either destination plane. */
static inline bool ps4kit_nv12_copy(size_t width, size_t height,
                                   const struct ps4kit_nv12_input source[2],
                                   const struct ps4kit_nv12_output dest[2])
{
    if (!source || !dest)
        return false;
    const struct ps4kit_nv12_input in[2] = {source[0], source[1]};
    const struct ps4kit_nv12_output out[2] = {dest[0], dest[1]};
    struct ps4kit_nv12_layout src_layout, dst_layout;
    return ps4kit_nv12_measure(width, height, in[0].pitch, in[1].pitch, &src_layout) &&
           ps4kit_nv12_measure(width, height, out[0].pitch, out[1].pitch, &dst_layout) &&
           ps4kit_yuv420_copy_measured(in, out, &src_layout, &dst_layout);
}

#endif
