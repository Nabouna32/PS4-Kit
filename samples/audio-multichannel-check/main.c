// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { CHANNELS = 8, FRAMES = 256, RATE = 48000, AMPLITUDE = 1536 };
static int16_t block[FRAMES * CHANNELS];

// Signal original de qualification, à niveau faible. L'index de slot reste
// distinct d'un nom de haut-parleur tant que le routage réel n'est pas observé.
static int fill_slot(unsigned slot, unsigned start, unsigned period)
{
    memset(block, 0, sizeof(block));
    if (slot >= CHANNELS || period < 4 || period % 4)
        return 0;
    const unsigned half = period / 2;
    const unsigned quarter = period / 4;
    for (unsigned frame = 0; frame < FRAMES; ++frame) {
        const unsigned phase = (start + frame) % period;
        const int distance = (int)(phase < half ? phase : period - phase) - (int)quarter;
        block[frame * CHANNELS + slot] = (int16_t)(distance * AMPLITUDE / (int)quarter);
    }
    return 1;
}

#ifdef __ORBIS__
#include <orbis/AudioOut.h>
#include <orbis/libkernel.h>
#include <stdarg.h>

#ifndef BUILD_ID
#error BUILD_ID required
#endif
#ifndef PROBE_FORMAT
#error PROBE_FORMAT required
#endif
#if PROBE_FORMAT != 2 && PROBE_FORMAT != 6
#error Only candidate S16 eight-channel formats 2 or 6 are admissible
#endif

static void report(const char *fmt, ...)
{
    char line[160];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n >= 0 && (size_t)n < sizeof(line))
        sceKernelDebugOutText(0, line);
}

int main(void)
{
    report("AUDIO8 BEGIN build=%s format=%u frames=%u rate=%u\n",
           BUILD_ID, (unsigned)PROBE_FORMAT, (unsigned)FRAMES, (unsigned)RATE);
    int32_t rc = sceAudioOutInit();
    report("AUDIO8 INIT rc=%d\n", rc);
    if (rc < 0 && (uint32_t)rc != ORBIS_AUDIO_OUT_ERROR_ALREADY_INIT)
        goto fail;
    // Format candidat déduit de sources publiques concordantes, pas encore
    // déclaré/qualifié dans le SDK. Un seul port, aucune réouverture automatique.
    const int32_t handle = sceAudioOutOpen(ORBIS_USER_SERVICE_USER_ID_SYSTEM,
        ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0, FRAMES, RATE, PROBE_FORMAT);
    report("AUDIO8 OPEN rc=%d\n", handle);
    if (handle < 0)
        goto fail;

    int failed = 0;
    unsigned submitted = 0;
    for (unsigned slot = 0; slot < CHANNELS && !failed; ++slot) {
        report("AUDIO8 SLOT slot=%u\n", slot);
        // Deux fréquences séparées (400 et 80 Hz), puis un bref silence.
        for (unsigned part = 0; part < 3 && !failed; ++part) {
            const unsigned count = part == 2 ? 16 : 32;
            for (unsigned i = 0; i < count; ++i) {
                if (part == 2)
                    memset(block, 0, sizeof(block));
                else
                    fill_slot(slot, i * FRAMES, part == 0 ? 120 : 600);
                rc = sceAudioOutOutput(handle, block);
                if (rc < 0) {
                    report("AUDIO8 OUTPUT_FAIL slot=%u rc=%d\n", slot, rc);
                    failed = 1;
                    break;
                }
                ++submitted;
            }
        }
    }
    rc = sceAudioOutClose(handle);
    report("AUDIO8 CLOSE rc=%d submitted=%u\n", rc, submitted);
    if (!failed && rc >= 0 && submitted == CHANNELS * 80) {
        report("AUDIO8 END SUBMITTED_ONLY\n");
        return 0;
    }
fail:
    report("AUDIO8 END FAIL\n");
    return 1;
}
#else
#include <assert.h>

int main(void)
{
    for (unsigned slot = 0; slot < CHANNELS; ++slot)
        for (unsigned pass = 0; pass < 2; ++pass) {
            assert(fill_slot(slot, FRAMES, pass == 0 ? 120 : 600));
            unsigned nonzero = 0;
            for (unsigned frame = 0; frame < FRAMES; ++frame)
                for (unsigned ch = 0; ch < CHANNELS; ++ch) {
                    const int value = block[frame * CHANNELS + ch];
                    assert(value >= -AMPLITUDE && value <= AMPLITUDE);
                    if (ch != slot)
                        assert(value == 0);
                    else
                        nonzero += value != 0;
                }
            assert(nonzero != 0);
        }
    assert(!fill_slot(CHANNELS, 0, 120));
    for (unsigned i = 0; i < FRAMES * CHANNELS; ++i)
        assert(block[i] == 0);
    puts("AUDIO8 host: 8 slots x 2 frequencies PASS");
    return 0;
}
#endif
