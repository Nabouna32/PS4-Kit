// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>

// Tailles exprimées en échantillons, tous canaux confondus.
static inline int ps4_kit_pcm_buffers(const int16_t *s16, const float *f32, size_t count)
{
    if (!s16 || !f32 || !count || count > SIZE_MAX / sizeof(float)) return 0;
    uintptr_t a = (uintptr_t)s16, b = (uintptr_t)f32;
    size_t n = count * sizeof(*s16), m = count * sizeof(*f32);
    if (n - 1 > UINTPTR_MAX - a || m - 1 > UINTPTR_MAX - b) return 0;
    return a <= b ? b - a >= n : a - b >= m;
}

static inline int ps4_kit_s16_to_f32(const int16_t *src, size_t count, float *dst, size_t capacity)
{
    if (capacity < count || !ps4_kit_pcm_buffers(src, dst, count)) return 0;
    for (size_t i = 0; i < count; ++i)
        dst[i] = src[i] * (1.0f / 32768.0f);
    return 1;
}

static inline int ps4_kit_f32_to_s16(const float *src, size_t count, int16_t *dst, size_t capacity)
{
    if (capacity < count || !ps4_kit_pcm_buffers(dst, src, count)) return 0;
    for (size_t i = 0; i < count; ++i)
        if (!(src[i] >= -1.0f && src[i] <= 1.0f)) return 0;
    for (size_t i = 0; i < count; ++i) {
        // Le double préserve les valeurs float immédiatement sous un demi-pas.
        double scaled = (double)src[i] * 32768.0;
        int32_t rounded = (int32_t)(scaled + (scaled < 0 ? -0.5 : 0.5));
        dst[i] = (int16_t)(rounded > INT16_MAX ? INT16_MAX : rounded);
    }
    return 1;
}
