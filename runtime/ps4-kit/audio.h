// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <string.h>

// Compteurs PCM applicatifs. Les positions consommées doivent être observées,
// jamais déduites du simple retour de la soumission AudioOut.
typedef enum {
    PS4_KIT_PCM_S16 = 1, PS4_KIT_PCM_F32 = 2
} Ps4KitPcmFormat;

typedef enum {
    PS4_KIT_AUDIO_IDLE, PS4_KIT_AUDIO_ACTIVE, PS4_KIT_AUDIO_PAUSED, PS4_KIT_AUDIO_LOST
} Ps4KitAudioState;

typedef struct {
    Ps4KitAudioState state;
    uint32_t rate, capacity, queued, frame_bytes;
    uint64_t origin_us, last_us, elapsed_frames, missing_frames;
    int64_t drift_us;
    int32_t native_error;
} Ps4KitAudioClock;

// Seul profil proposé pour la qualification MAIN. Aucun rééchantillonnage.
static inline int ps4_kit_audio_start(Ps4KitAudioClock *c, Ps4KitPcmFormat format,
                                      uint32_t channels, uint32_t rate, uint32_t capacity,
                                      uint64_t now_us)
{
    if (!c || channels != 2 || rate != 48000 || !capacity ||
        (format != PS4_KIT_PCM_S16 && format != PS4_KIT_PCM_F32)) return 0;
    memset(c, 0, sizeof(*c));
    c->state = PS4_KIT_AUDIO_ACTIVE;
    c->rate = rate;
    c->frame_bytes = format == PS4_KIT_PCM_S16 ? 4 : 8;
    c->capacity = capacity;
    c->origin_us = c->last_us = now_us;
    return 1;
}

// Un état exposé au consommateur doit rester cohérent avant toute mesure.
static inline int ps4_kit_audio_clock_valid(const Ps4KitAudioClock *c)
{
    return c && c->rate == 48000 && c->capacity && c->queued <= c->capacity &&
           (c->frame_bytes == 4 || c->frame_bytes == 8) &&
           c->origin_us <= c->last_us && c->last_us - c->origin_us <= INT64_MAX &&
           c->elapsed_frames <= INT64_MAX / 1000000;
}

static inline int ps4_kit_audio_queue(Ps4KitAudioClock *c, uint32_t frames)
{
    if (!ps4_kit_audio_clock_valid(c) || c->state != PS4_KIT_AUDIO_ACTIVE ||
        frames > c->capacity - c->queued) return 0;
    c->queued += frames;
    return 1;
}

static inline int ps4_kit_audio_delay(const Ps4KitAudioClock *c, uint64_t *us)
{
    if (!us || !ps4_kit_audio_clock_valid(c) ||
        (c->state != PS4_KIT_AUDIO_ACTIVE && c->state != PS4_KIT_AUDIO_PAUSED)) return 0;
    *us = (uint64_t)c->queued * 1000000 / c->rate;
    return 1;
}

// La demande inclut les trames de silence nécessaires pendant une famine.
static inline int ps4_kit_audio_advance(Ps4KitAudioClock *c, uint32_t demand, uint64_t now_us)
{
    if (!ps4_kit_audio_clock_valid(c) || c->state != PS4_KIT_AUDIO_ACTIVE || now_us < c->last_us ||
        now_us - c->origin_us > INT64_MAX || c->elapsed_frames > INT64_MAX / 1000000 - demand)
        return 0;
    uint32_t missing = demand > c->queued ? demand - c->queued : 0;
    if (UINT64_MAX - c->missing_frames < missing) return 0;
    c->queued -= demand - missing;
    c->missing_frames += missing;
    c->elapsed_frames += demand;
    c->last_us = now_us;
    c->drift_us = (int64_t)(c->elapsed_frames * 1000000 / c->rate)
                  - (int64_t)(now_us - c->origin_us);
    return 1;
}

static inline int ps4_kit_audio_pause(Ps4KitAudioClock *c)
{
    if (!ps4_kit_audio_clock_valid(c) || c->state != PS4_KIT_AUDIO_ACTIVE) return 0;
    c->state = PS4_KIT_AUDIO_PAUSED;
    return 1;
}

static inline int ps4_kit_audio_resume(Ps4KitAudioClock *c, uint64_t now_us)
{
    if (!ps4_kit_audio_clock_valid(c) || c->state != PS4_KIT_AUDIO_PAUSED || now_us < c->last_us) return 0;
    c->origin_us = c->last_us = now_us;
    c->elapsed_frames = 0;
    c->drift_us = 0;
    c->state = PS4_KIT_AUDIO_ACTIVE;
    return 1;
}

static inline int ps4_kit_audio_lost(Ps4KitAudioClock *c, int32_t error)
{
    if (!c || (c->state != PS4_KIT_AUDIO_ACTIVE && c->state != PS4_KIT_AUDIO_PAUSED))
        return 0;
    c->state = PS4_KIT_AUDIO_LOST;
    c->native_error = error;
    c->queued = 0;
    return 1;
}
