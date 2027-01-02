// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { THREADS = 3, GENERATIONS = 2, INCREMENTS = 1000 };

static void check(int condition, const char *what)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", what);
        exit(EXIT_FAILURE);
    }
}

static void checked(int rc, const char *what)
{
    if (rc != 0)
    {
        fprintf(stderr, "FAIL: %s returned %d\n", what, rc);
        exit(EXIT_FAILURE);
    }
}

static int meet(pthread_barrier_t *barrier)
{
    const int rc = pthread_barrier_wait(barrier);
    if (rc != PTHREAD_BARRIER_SERIAL_THREAD)
        checked(rc, "pthread_barrier_wait");
    return rc == PTHREAD_BARRIER_SERIAL_THREAD;
}

/* Each generation has separate storage. Every participant writes its own
   slot before the barrier and reads all slots after it. */
struct barrier_case
{
    pthread_barrier_t barrier;
    int values[GENERATIONS][THREADS];
    int serial[GENERATIONS][THREADS];
};

struct participant
{
    struct barrier_case *state;
    int index;
};

static int marker(int generation, int thread)
{
    return (generation + 1) * 100 + thread + 1;
}

static void *barrier_worker(void *arg)
{
    const struct participant *p = arg;
    struct barrier_case *s = p->state;
    for (int generation = 0; generation < GENERATIONS; ++generation)
    {
        s->values[generation][p->index] = marker(generation, p->index);
        s->serial[generation][p->index] = meet(&s->barrier);
        for (int j = 0; j < THREADS; ++j)
            check(s->values[generation][j] == marker(generation, j),
                  "barrier visibility");
    }
    return NULL;
}

static void test_barrier(void)
{
    struct barrier_case s = {0};
    pthread_barrierattr_t attr;
    pthread_t threads[THREADS];
    struct participant parts[THREADS];
    checked(pthread_barrierattr_init(&attr), "barrierattr_init");
    checked(pthread_barrierattr_setpshared(&attr, PTHREAD_PROCESS_PRIVATE),
            "barrierattr_setpshared");
    int sharing = -1;
    checked(pthread_barrierattr_getpshared(&attr, &sharing), "barrierattr_getpshared");
    check(sharing == PTHREAD_PROCESS_PRIVATE, "private barrier");
    checked(pthread_barrier_init(&s.barrier, &attr, THREADS), "barrier_init");
    checked(pthread_barrierattr_destroy(&attr), "barrierattr_destroy");
    for (int i = 0; i < THREADS; ++i)
    {
        parts[i] = (struct participant){&s, i};
        checked(pthread_create(&threads[i], NULL, barrier_worker, &parts[i]), "create");
    }
    for (int i = 0; i < THREADS; ++i)
        checked(pthread_join(threads[i], NULL), "join");
    for (int generation = 0; generation < GENERATIONS; ++generation)
    {
        int count = 0;
        for (int j = 0; j < THREADS; ++j)
            count += s.serial[generation][j];
        check(count == 1, "one serial participant per generation");
    }
    checked(pthread_barrier_destroy(&s.barrier), "barrier_destroy");
    puts("PASS barrier: private, two generations, one serial return, visibility");
}

struct spin_case
{
    uint32_t before;
    pthread_spinlock_t lock;
    uint32_t after;
    pthread_barrier_t rendezvous;
    int value;
    int occupied;
};

static void increment(struct spin_case *s)
{
    for (int i = 0; i < INCREMENTS; ++i)
    {
        checked(pthread_spin_lock(&s->lock), "spin_lock");
        ++s->value;
        checked(pthread_spin_unlock(&s->lock), "spin_unlock");
    }
}

static void *spin_worker(void *arg)
{
    struct spin_case *s = arg;
    s->occupied = pthread_spin_trylock(&s->lock);
    check(s->occupied == EBUSY, "trylock on lock held by another thread");
    (void)meet(&s->rendezvous);
    increment(s);
    return NULL;
}

static void test_spin(void)
{
    struct spin_case s = {.before = UINT32_C(0x01234567),
                          .after = UINT32_C(0x89abcdef)};
    pthread_t thread;
    checked(pthread_spin_init(&s.lock, PTHREAD_PROCESS_PRIVATE), "spin_init");
    checked(pthread_barrier_init(&s.rendezvous, NULL, 2), "rendezvous_init");
    checked(pthread_spin_trylock(&s.lock), "spin_trylock free");
    checked(pthread_create(&thread, NULL, spin_worker, &s), "create");
    (void)meet(&s.rendezvous);
    checked(pthread_spin_unlock(&s.lock), "spin_unlock");
    increment(&s);
    checked(pthread_join(thread, NULL), "join");
    check(s.occupied == EBUSY, "worker EBUSY");
    check(s.value == 2 * INCREMENTS, "protected increments");
    checked(pthread_spin_trylock(&s.lock), "spin_trylock after joins");
    checked(pthread_spin_unlock(&s.lock), "spin_unlock");
    checked(pthread_spin_destroy(&s.lock), "spin_destroy");
    checked(pthread_barrier_destroy(&s.rendezvous), "rendezvous_destroy");
    check(s.before == UINT32_C(0x01234567) && s.after == UINT32_C(0x89abcdef),
          "spinlock adjacent sentinels");
    puts("PASS spin: EBUSY, reacquisition, 2000 increments, sentinels");
}

int main(void)
{
    test_barrier();
    test_spin();
    return EXIT_SUCCESS;
}
