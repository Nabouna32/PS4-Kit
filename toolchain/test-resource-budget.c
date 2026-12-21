// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#ifdef KIT_NATIVE
#include <orbis/libkernel.h>
static uint64_t ticks(void) { return sceKernelGetProcessTime(); }
#else
static uint64_t ticks(void) {
    struct timespec t;
    assert(clock_gettime(CLOCK_MONOTONIC, &t) == 0);
    return (uint64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}
#endif

// Arène synthétique de huit pages, utilisée par un seul thread à la fois.
static unsigned char pages[8];
static int reserve(unsigned count) {
    if (!count || count > sizeof pages) return -1;
    for (unsigned i = 0; i <= sizeof pages - count; ++i) {
        unsigned j = 0;
        while (j < count && !pages[i + j]) ++j;
        if (j == count) {
            while (j) pages[i + --j] = 1;
            return (int)i;
        }
    }
    return -1;
}

static atomic_int ready, stop;
static void *worker(void *unused) {
    (void)unused;
    assert(reserve(8) == 0 && reserve(1) == -1);
    for (int i = 0; i < 8; i += 2) pages[i] = 0;
    assert(reserve(2) == -1);
    atomic_store(&ready, 1);
    while (!atomic_load(&stop)) sched_yield();
    for (int i = 1; i < 8; i += 2) pages[i] = 0;
    return NULL;
}

int main(void) {
    pthread_t thread;
    assert(!pthread_create(&thread, NULL, worker, NULL));
    while (!atomic_load(&ready)) sched_yield();
    uint64_t start = ticks();
    atomic_store(&stop, 1);
    assert(!pthread_join(thread, NULL));
    uint64_t end = ticks();
    assert(end >= start && reserve(8) == 0);
    printf("join_us=%llu\n", (unsigned long long)(end - start));
#ifndef KIT_NATIVE
    FILE *file = tmpfile();
    assert(file);
    unsigned char data[4096] = {0};
    for (int i = 0; i < 256; ++i) {
        data[0] = (unsigned char)i;
        assert(fwrite(data, 1, sizeof data, file) == sizeof data);
    }
    assert(!fflush(file));
    for (int step = 1; step <= 73; step += 72) {
        start = ticks();
        for (int i = 0; i < 256; ++i) {
            int block = i * step % 256;
            assert(pread(fileno(file), data, sizeof data, block * 4096) == sizeof data);
            assert(data[0] == block);
        }
        printf("step=%d MiB=1 duration_us=%llu\n", step, (unsigned long long)(ticks()-start));
    }
    assert(!fclose(file));
#endif
}
