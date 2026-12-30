// SPDX-License-Identifier: MIT
#include <ps4-kit/audio.h>
#include <assert.h>

#ifdef __ORBIS__
#include <orbis/AudioOut.h>
int32_t (*volatile open_audio)(OrbisUserServiceUserId, enum OrbisAudioOutPort, int32_t,
                              uint32_t, uint32_t, uint32_t) = sceAudioOutOpen;
int32_t (*volatile write_audio)(int32_t, const void *) = sceAudioOutOutput;
int32_t (*volatile clock_audio)(int32_t, uint64_t *) = sceAudioOutGetLastOutputTime;
int32_t (*volatile close_audio)(int32_t) = sceAudioOutClose;
#endif

int main(void)
{
    Ps4KitAudioClock c;
    uint64_t us = 0;
    assert(!ps4_kit_audio_start(&c, PS4_KIT_PCM_S16, 6, 48000, 512, 0));
    assert(!ps4_kit_audio_start(&c, PS4_KIT_PCM_S16, 2, 44100, 512, 0));
    assert(ps4_kit_audio_start(&c, PS4_KIT_PCM_S16, 2, 48000, 512, 0));
    assert(c.frame_bytes == 4 && ps4_kit_audio_queue(&c, 512));
    assert(!ps4_kit_audio_queue(&c, 1));
    assert(ps4_kit_audio_delay(&c, &us) && us == 10666);
    assert(ps4_kit_audio_advance(&c, 256, 5333) && c.drift_us == 0);
    assert(ps4_kit_audio_delay(&c, &us) && us == 5333);
    assert(!ps4_kit_audio_advance(&c, 1, 5332) && c.queued == 256);
    assert(ps4_kit_audio_pause(&c));
    assert(!ps4_kit_audio_advance(&c, 256, 15000));
    assert(!ps4_kit_audio_queue(&c, 256));
    assert(ps4_kit_audio_resume(&c, 1000000));
    assert(ps4_kit_audio_advance(&c, 300, 1006350));
    assert(c.missing_frames == 44 && !c.queued && c.drift_us == -100);
    assert(ps4_kit_audio_lost(&c, -29) && c.native_error == -29);
    assert(!ps4_kit_audio_resume(&c, 2000000) && !ps4_kit_audio_delay(&c, &us));
    assert(ps4_kit_audio_start(&c, PS4_KIT_PCM_F32, 2, 48000, 512, 0));
    assert(c.frame_bytes == 8 && !c.native_error && !c.missing_frames);
    for (uint64_t i = 1; i <= 60000; ++i) {
        assert(ps4_kit_audio_queue(&c, 480));
        assert(ps4_kit_audio_advance(&c, 480, i * 9999));
    }
    assert(c.drift_us == 60000 && !c.missing_frames);
    // Une file réutilisée ou incohérente ne doit ni produire un délai
    // plausible ni avancer silencieusement les compteurs.
    Ps4KitAudioClock valid = c;
    for (unsigned scenario = 0; scenario < 7; ++scenario) {
        c = valid;
        switch (scenario) {
        case 0: c.queued = c.capacity + 1; break;
        case 1: c.capacity = 0; break;
        case 2: c.rate = 44100; break;
        case 3: c.frame_bytes = 12; break;
        case 4: c.origin_us = UINT64_MAX; c.last_us = 0; break;
        case 5: c.elapsed_frames = UINT64_MAX; break;
        case 6: c.origin_us = 4; c.last_us = 3; break;
        }
        Ps4KitAudioClock before;
        memcpy(&before, &c, sizeof(c));
        us = 123456;
        assert(!ps4_kit_audio_delay(&c, &us) && us == 123456);
        assert(!ps4_kit_audio_queue(&c, 1));
        assert(!ps4_kit_audio_advance(&c, 1, c.last_us));
        assert(!ps4_kit_audio_pause(&c));
        assert(!memcmp(&c, &before, sizeof(c)));
        c.state = PS4_KIT_AUDIO_PAUSED;
        memcpy(&before, &c, sizeof(c));
        assert(!ps4_kit_audio_resume(&c, c.last_us));
        assert(!memcmp(&c, &before, sizeof(c)));
    }
    // Limites de temps et de demande : pas de mutation en cas de refus.
    assert(ps4_kit_audio_start(&c, PS4_KIT_PCM_F32, 2, 48000, 512, 0));
    c.elapsed_frames = INT64_MAX / 1000000;
    assert(!ps4_kit_audio_advance(&c, 1, 0));
    assert(c.elapsed_frames == INT64_MAX / 1000000);
    c.elapsed_frames = 0;
    assert(!ps4_kit_audio_advance(&c, 1, (uint64_t)INT64_MAX + 1));
    assert(c.last_us == 0 && c.elapsed_frames == 0);
    return 0;
}
