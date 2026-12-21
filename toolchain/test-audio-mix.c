// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <ps4-kit/mixer.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Erreur ligne %d : %s\n", __LINE__, #x); exit(1); } } while (0)
enum { FRAMES = 256, INPUTS = 4, RUNS = 101, BATCH = 512 };
typedef struct {
    float source[INPUTS][FRAMES];
    float gain[INPUTS][2];
    float pcm[FRAMES * 2];
} Block;
typedef void (*Mixer)(Block *);

static float limit(float x)
{
    return x < -1 ? -1 : x > 1 ? 1 : x;
}

static void scalar(Block *b)
{
    for (unsigned i = 0; i < FRAMES; ++i)
        for (unsigned side = 0; side < 2; ++side) {
            float sum = 0;
            for (unsigned v = 0; v < INPUTS; ++v)
                sum += b->source[v][i] * b->gain[v][side];
            b->pcm[2*i+side] = limit(sum);
        }
}

static void simd(Block *b)
{
    Ps4KitMonoVoice voices[INPUTS];
    for (unsigned v = 0; v < INPUTS; ++v) {
        Ps4KitMonoVoice voice = {b->source[v], FRAMES, b->gain[v][0], b->gain[v][1]};
        voices[v] = voice;
    }
    CHECK(ps4_kit_mix_stereo(voices, INPUTS, b->pcm, FRAMES, FRAMES));
}

static void partial(void)
{
    float input[7] = {1, -1, 0, .5f, -.5f, 1, -1};
    float out[15];
    Ps4KitMonoVoice voices[] = {{input, 7, 1, -.5f}, {input, 7, 1, 0}};
    for (size_t n = 1; n <= 7; ++n) {
        out[2*n] = 9;
        CHECK(ps4_kit_mix_stereo(voices, 2, out, n, n));
        for (size_t i = 0; i < n; ++i) {
            CHECK(out[2*i] == limit(2 * input[i]));
            CHECK(out[2*i+1] == -.5f * input[i]);
        }
        CHECK(out[2*n] == 9);
        CHECK(ps4_kit_mix_stereo(NULL, 0, out, n, n));
        for (size_t i = 0; i < 2*n; ++i) CHECK(out[i] == 0);
    }
    out[0] = 9;
    CHECK(!ps4_kit_mix_stereo(voices, 2, out, 6, 7));
    CHECK(!ps4_kit_mix_stereo(voices, 2, input, 3, 3));
    CHECK(!ps4_kit_mix_stereo(voices, 2, out, SIZE_MAX, SIZE_MAX));
    CHECK(!ps4_kit_mix_stereo(NULL, 1, out, 7, 7));
    voices[1].frames = 6;
    CHECK(!ps4_kit_mix_stereo(voices, 2, out, 7, 7));
    voices[1].frames = 7;
    voices[1].left = 2;
    CHECK(!ps4_kit_mix_stereo(voices, 2, out, 7, 7));
    voices[1].left = __builtin_nanf("");
    CHECK(!ps4_kit_mix_stereo(voices, 2, out, 7, 7));
    voices[1].left = 1;
    input[1] = __builtin_nanf("");
    CHECK(!ps4_kit_mix_stereo(voices, 2, out, 7, 7));
    input[1] = 0;
    input[6] = __builtin_inff();
    CHECK(!ps4_kit_mix_stereo(voices, 2, out, 7, 7));
    CHECK(out[0] == 9 && input[0] == 1);
}

static void validate(Block *b)
{
    float expected[FRAMES * 2];
    scalar(b);
    memcpy(expected, b->pcm, sizeof(expected));
    simd(b);
    for (unsigned i = 0; i < FRAMES * 2; ++i) {
        CHECK(expected[i] == b->pcm[i]);
        CHECK(b->pcm[i] >= -1 && b->pcm[i] <= 1);
    }
}

#ifndef __ORBIS__
static uint64_t nanos(void)
{
    struct timespec time;
    CHECK(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time) == 0);
    return (uint64_t)time.tv_sec * 1000000000 + time.tv_nsec;
}

static int compare(const void *a, const void *b)
{
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static void benchmark(Block *b)
{
    Mixer volatile mix[2] = {scalar, simd};
    uint64_t cpu[2][RUNS];
    for (int k = -4; k < RUNS; ++k)
        for (int j = 0; j < 2; ++j) {
            int path = j ^ ((k + 4) % 2);
            uint64_t start = nanos();
            for (int i = 0; i < BATCH; ++i) mix[path](b);
            uint64_t elapsed = nanos() - start;
            if (k >= 0) cpu[path][k] = elapsed / BATCH;
        }
    for (int path = 0; path < 2; ++path) {
        qsort(cpu[path], RUNS, sizeof(uint64_t), compare);
        printf("%s block_bytes=%zu thread_ns_per_block median=%llu p95=%llu\n",
               path ? "SIMD" : "scalar", sizeof(*b),
               (unsigned long long)cpu[path][50], (unsigned long long)cpu[path][95]);
    }
}
#endif

int main(void)
{
    partial();
    Block b;
    memset(&b, 0, sizeof(b));
    validate(&b);
    for (unsigned v = 0; v < INPUTS; ++v) {
        b.gain[v][0] = (3-v) / 3.f;
        b.gain[v][1] = v / 3.f;
    }
    b.source[0][0] = 1;
    b.source[3][255] = -1;
    validate(&b);
    CHECK(b.pcm[0] == 1 && b.pcm[1] == 0 && b.pcm[510] == 0 && b.pcm[511] == -1);
    for (unsigned v = 0; v < INPUTS; ++v)
        for (unsigned i = 0; i < FRAMES; ++i)
            b.source[v][i] = (i & 1) ? -1.f : 1.f;
    validate(&b);
    CHECK(b.pcm[0] == 1 && b.pcm[3] == -1);
    uint32_t seed = 41;
    for (unsigned k = 0; k < 128; ++k) {
        for (unsigned v = 0; v < INPUTS; ++v)
            for (unsigned i = 0; i < FRAMES; ++i) {
                seed = seed * 1664525u + 1013904223u;
                b.source[v][i] = (float)(seed >> 8) / 8388608.f - 1.f;
            }
        validate(&b);
    }
    puts("PASS mixage stéréo, 131 blocs de 256 trames");
#ifndef __ORBIS__
    benchmark(&b);
#endif
    return 0;
}
