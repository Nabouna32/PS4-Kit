// SPDX-License-Identifier: MIT
// Ordinary POSIX API probe; no platform-specific operations or privileges.
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "semaphore: %s : errno=%d\\n", #expr, errno); return 1; \
} } while (0)

struct guarded {
    uint32_t before;
    sem_t sem;
    uint32_t after;
};

static int ordinary(struct guarded *g)
{
    g->before = 0x12345678;
    g->after = 0xabcdef01;
    CHECK(sem_init(&g->sem, 0, 0) == 0);
    int val = -1;
    CHECK(sem_getvalue(&g->sem, &val) == 0 && val == 0);
    errno = 0;
    CHECK(sem_trywait(&g->sem) == -1 && errno == EAGAIN);
    CHECK(sem_post(&g->sem) == 0);
    CHECK(sem_getvalue(&g->sem, &val) == 0 && val == 1);
    CHECK(sem_wait(&g->sem) == 0);
    struct timespec deadline;
    CHECK(clock_gettime(CLOCK_REALTIME, &deadline) == 0);
    errno = 0;
    CHECK(sem_timedwait(&g->sem, &deadline) == -1 && errno == ETIMEDOUT);
    CHECK(sem_destroy(&g->sem) == 0);
    CHECK(g->before == 0x12345678 && g->after == 0xabcdef01);
    return 0;
}

static void *signal_worker(void *arg)
{
    return sem_post(arg) == 0 ? NULL : (void *)(uintptr_t)1;
}

static int across_threads(void)
{
    sem_t sem;
    pthread_t thread;
    CHECK(sem_init(&sem, 0, 0) == 0);
    CHECK(pthread_create(&thread, NULL, signal_worker, &sem) == 0);
    struct timespec deadline;
    CHECK(clock_gettime(CLOCK_REALTIME, &deadline) == 0);
    deadline.tv_sec += 2;
    CHECK(sem_timedwait(&sem, &deadline) == 0);
    void *result = (void *)(uintptr_t)1;
    CHECK(pthread_join(thread, &result) == 0 && result == NULL);
    CHECK(sem_destroy(&sem) == 0);
    return 0;
}

static int named(void)
{
    char name[64];
    CHECK(snprintf(name, sizeof(name), "/ps4-kit-sem-%ld", (long)getpid()) > 0);
    sem_t *a = sem_open(name, O_CREAT | O_EXCL, 0600, 0);
    CHECK(a != SEM_FAILED);
    // Unlink only the object just created; the handle remains valid.
    CHECK(sem_unlink(name) == 0);
    CHECK(sem_post(a) == 0);
    CHECK(sem_trywait(a) == 0);
    CHECK(sem_close(a) == 0);
    return 0;
}

int main(int argc, char **argv)
{
    (void)argv;
    struct guarded s;
    CHECK(ordinary(&s) == 0);
    struct guarded *h = malloc(sizeof(*h));
    CHECK(h != NULL);
    int rc = ordinary(h);
    free(h);
    CHECK(rc == 0);
    CHECK(across_threads() == 0);
    // Named operation is opt-in; the basic real-console probe is in-process.
    if (argc > 1)
        CHECK(named() == 0);
    puts("POSIX semaphore: stack/heap, timeout, thread signal OK");
    return 0;
}
