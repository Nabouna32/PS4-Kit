// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PS4_KIT_GRAY8 = 1, PS4_KIT_RGB8, PS4_KIT_RGBA8, PS4_KIT_BGRA8
} Ps4KitPixelFormat;

typedef struct {
    uint32_t width, height;
    size_t stride, capacity;
    Ps4KitPixelFormat format;
} Ps4KitPixelLayout;

typedef enum {
    PS4_KIT_PIXELS_OK, PS4_KIT_PIXELS_INVALID, PS4_KIT_PIXELS_RANGE,
    PS4_KIT_PIXELS_OVERLAP
} Ps4KitPixelResult;

static inline size_t ps4_kit_pixel_bytes(Ps4KitPixelFormat format)
{
    switch (format) {
    case PS4_KIT_GRAY8: return 1;
    case PS4_KIT_RGB8: return 3;
    case PS4_KIT_RGBA8:
    case PS4_KIT_BGRA8: return 4;
    default: return 0;
    }
}

// La dernière ligne ne nécessite aucun remplissage.
static inline Ps4KitPixelResult ps4_kit_pixel_span(Ps4KitPixelLayout layout, size_t *span)
{
    size_t bytes = ps4_kit_pixel_bytes(layout.format);
    if (!span || !bytes || !layout.width || !layout.height)
        return PS4_KIT_PIXELS_INVALID;
    if (layout.width > SIZE_MAX / bytes)
        return PS4_KIT_PIXELS_RANGE;
    size_t row = layout.width * bytes;
    if (layout.stride < row || layout.capacity < row ||
        layout.height - 1 > (layout.capacity - row) / layout.stride)
        return PS4_KIT_PIXELS_RANGE;
    *span = (layout.height - 1) * layout.stride + row;
    return PS4_KIT_PIXELS_OK;
}


static inline Ps4KitPixelResult ps4_kit_pixels_blit(const void *source, Ps4KitPixelLayout src,
                                                     void *target, Ps4KitPixelLayout dst)
{
    if (!source || !target)
        return PS4_KIT_PIXELS_INVALID;
    size_t n, m;
    Ps4KitPixelResult status = ps4_kit_pixel_span(src, &n);
    if (status != PS4_KIT_PIXELS_OK) return status;
    status = ps4_kit_pixel_span(dst, &m);
    if (status != PS4_KIT_PIXELS_OK) return status;
    uintptr_t a = (uintptr_t)source, b = (uintptr_t)target;
    if (n - 1 > UINTPTR_MAX - a || m - 1 > UINTPTR_MAX - b)
        return PS4_KIT_PIXELS_RANGE;
    if (a <= b ? b - a < n : a - b < m)
        return PS4_KIT_PIXELS_OVERLAP;

    size_t in = ps4_kit_pixel_bytes(src.format), out = ps4_kit_pixel_bytes(dst.format);
    for (uint32_t y = 0; y < dst.height; ++y) {
        size_t sy = ((uint64_t)y * src.height + src.height / 2) / dst.height;
        const uint8_t *row = (const uint8_t *)source + sy * src.stride;
        uint8_t *line = (uint8_t *)target + y * dst.stride;
        for (uint32_t x = 0; x < dst.width; ++x) {
            size_t sx = ((uint64_t)x * src.width + src.width / 2) / dst.width;
            const uint8_t *p = row + in * sx;
            uint8_t *q = line + out * x;
            uint8_t r = p[src.format == PS4_KIT_BGRA8 ? 2 : 0];
            uint8_t g = in == 1 ? r : p[1];
            uint8_t blue = in == 1 ? r : p[src.format == PS4_KIT_BGRA8 ? 0 : 2];
            if (out == 1) {
                q[0] = (uint8_t)((77 * r + 150 * g + 29 * blue + 128) >> 8);
                continue;
            }
            q[dst.format == PS4_KIT_BGRA8 ? 2 : 0] = r;
            q[1] = g;
            q[dst.format == PS4_KIT_BGRA8 ? 0 : 2] = blue;
            if (out == 4) q[3] = in == 4 ? p[3] : 255;
        }
    }
    return PS4_KIT_PIXELS_OK;
}
