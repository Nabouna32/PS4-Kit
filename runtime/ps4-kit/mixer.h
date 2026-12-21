// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <emmintrin.h>

typedef struct {
    const float *samples;
    size_t frames;
    float left, right;
} Ps4KitMonoVoice;

// PCM normalisé, voix synchrones. Capacité de sortie en trames stéréo.
// Les descripteurs et les entrées restent en lecture seule pendant le calcul.
static inline int ps4_kit_mix_stereo(const Ps4KitMonoVoice *voices, size_t count,
                                      float *pcm, size_t capacity, size_t frames)
{
    if (!pcm || !frames || capacity < frames || frames > SIZE_MAX / (2 * sizeof(float)) ||
        (count && !voices) || count > SIZE_MAX / sizeof(*voices))
        return 0;
    uintptr_t out = (uintptr_t)pcm, descriptors = (uintptr_t)voices;
    size_t bytes = frames * sizeof(float);
    if (2 * bytes - 1 > UINTPTR_MAX - out ||
        (count && (count * sizeof(*voices) - 1 > UINTPTR_MAX - descriptors ||
                   (out <= descriptors ? descriptors - out < 2 * bytes :
                                         out - descriptors < count * sizeof(*voices)))))
        return 0;
    const __m128 low = _mm_set1_ps(-1), high = _mm_set1_ps(1);
    for (size_t v = 0; v < count; ++v) {
        const Ps4KitMonoVoice *voice = &voices[v];
        uintptr_t in = (uintptr_t)voice->samples;
        if (!voice->samples || voice->frames < frames || bytes - 1 > UINTPTR_MAX - in ||
            (out <= in ? in - out < 2 * bytes : out - in < bytes) ||
            !(voice->left >= -1 && voice->left <= 1 && voice->right >= -1 && voice->right <= 1))
            return 0;
        // Vérifier tout le bloc avant d’écrire, y compris les NaN.
        size_t k = 0;
        for (; k + 4 <= frames; k += 4) {
            __m128 x = _mm_loadu_ps(voice->samples + k);
            if (_mm_movemask_ps(_mm_and_ps(_mm_cmpge_ps(x, low), _mm_cmple_ps(x, high))) != 15)
                return 0;
        }
        for (; k < frames; ++k)
            if (!(voice->samples[k] >= -1 && voice->samples[k] <= 1))
                return 0;
    }
    size_t i = 0;
    for (; i + 4 <= frames; i += 4) {
        __m128 left = _mm_setzero_ps(), right = _mm_setzero_ps();
        for (size_t v = 0; v < count; ++v) {
            __m128 x = _mm_loadu_ps(voices[v].samples + i);
            left = _mm_add_ps(left, _mm_mul_ps(x, _mm_set1_ps(voices[v].left)));
            right = _mm_add_ps(right, _mm_mul_ps(x, _mm_set1_ps(voices[v].right)));
        }
        left = _mm_min_ps(high, _mm_max_ps(low, left));
        right = _mm_min_ps(high, _mm_max_ps(low, right));
        _mm_storeu_ps(pcm + 2*i, _mm_unpacklo_ps(left, right));
        _mm_storeu_ps(pcm + 2*i + 4, _mm_unpackhi_ps(left, right));
    }
    for (; i < frames; ++i) {
        float left = 0, right = 0;
        for (size_t v = 0; v < count; ++v) {
            left += voices[v].samples[i] * voices[v].left;
            right += voices[v].samples[i] * voices[v].right;
        }
        pcm[2*i] = left < -1 ? -1 : left > 1 ? 1 : left;
        pcm[2*i+1] = right < -1 ? -1 : right > 1 ? 1 : right;
    }
    return 1;
}
