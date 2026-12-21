// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <emmintrin.h>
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
    const __m128 low = _mm_set1_ps(-1), high = _mm_set1_ps(1);
    for (unsigned i = 0; i < FRAMES; i += 4) {
        __m128 left = _mm_setzero_ps(), right = _mm_setzero_ps();
        for (unsigned v = 0; v < INPUTS; ++v) {
            __m128 x = _mm_loadu_ps(b->source[v] + i);
            left = _mm_add_ps(left, _mm_mul_ps(x, _mm_set1_ps(b->gain[v][0])));
            right = _mm_add_ps(right, _mm_mul_ps(x, _mm_set1_ps(b->gain[v][1])));
        }
        left = _mm_min_ps(high, _mm_max_ps(low, left));
        right = _mm_min_ps(high, _mm_max_ps(low, right));
        _mm_storeu_ps(b->pcm + 2*i, _mm_unpacklo_ps(left, right));
        _mm_storeu_ps(b->pcm + 2*i + 4, _mm_unpackhi_ps(left, right));
    }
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
