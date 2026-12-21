// SPDX-License-Identifier: MIT
#include <pthread.h>
#include <stdatomic.h>

// Un producteur et un consommateur. Chaque compteur est monotone sur un essai.
// Publication après copie et validation des PTS, restitution après comparaison.
static struct {
    pthread_t thread;
    atomic_uint published, consumed;
    atomic_int stop, failed;
    uint64_t hash_us[COUNT];
    unsigned peak, stalls, bad_index;
    uint32_t actual;
    int running;
} queue;

static void *validate_copies(void *unused)
{
    (void)unused;
    for (unsigned i = 0; i < COUNT; ++i) {
        while (atomic_load_explicit(&queue.published, memory_order_acquire) <= i) {
            if (atomic_load(&queue.stop)) return NULL;
            if (usleep(200) != 0) {
                atomic_store(&queue.failed, 1);
                return NULL;
            }
        }
        uint32_t digest[8];
        uint64_t begin = time_us();
        hash_pixels(copies_nv12[i % DEPTH], digest);
        uint64_t end = time_us();
        if (!begin || end < begin) {
            atomic_store(&queue.failed, 2);
            return NULL;
        }
        queue.hash_us[i] = end - begin;
        if (memcmp(digest, expected[i], sizeof digest)) {
            queue.bad_index = i;
            queue.actual = digest[0];
            atomic_store(&queue.failed, 3);
            return NULL;
        }
        atomic_store_explicit(&queue.consumed, i + 1, memory_order_release);
    }
    return NULL;
}

static int start_worker(FILE *file)
{
    if (queue.running) return 0;
    atomic_store(&queue.published, 0);
    atomic_store(&queue.consumed, 0);
    atomic_store(&queue.failed, 0);
    atomic_store(&queue.stop, 0);
    queue.peak = queue.stalls = 0;
    int rc = pthread_create(&queue.thread, NULL, validate_copies, NULL);
    if (rc) {
        trace(file, "WORKER_CREATE_ERROR", rc, 0);
        return 0;
    }
    queue.running = 1;
    return 1;
}

static int reserve_copy(FILE *file, unsigned index, Timings *sample)
{
    uint64_t start = time_us();
    if (!start) return 0;
    unsigned done = atomic_load_explicit(&queue.consumed, memory_order_acquire);
    if (index - done >= DEPTH) ++queue.stalls;
    while (index - done >= DEPTH) {
        if (atomic_load(&queue.failed)) return 0;
        uint64_t now = time_us();
        if (now < start || now - start > 5000000 || usleep(200) != 0) {
            trace(file, "QUEUE_WAIT_ERROR", -1, index);
            return 0;
        }
        done = atomic_load_explicit(&queue.consumed, memory_order_acquire);
    }
    uint64_t end = time_us();
    if (end < start || atomic_load(&queue.failed)) return 0;
    sample->wait = end - start;
    unsigned occupied = index + 1 - done;
    if (occupied > queue.peak) queue.peak = occupied;
    return 1;
}

static int join_worker(FILE *file, int cancel)
{
    if (cancel) atomic_store(&queue.stop, 1);
    int rc = pthread_join(queue.thread, NULL);
    if (rc) {
        trace(file, "WORKER_JOIN_ERROR", rc, 0);
        return 0;
    }
    queue.running = 0;
    int failure = atomic_load(&queue.failed);
    if (failure == 3)
        trace(file, "PIXEL_MISMATCH", queue.bad_index, queue.actual);
    else if (failure)
        trace(file, "WORKER_ERROR", failure, atomic_load(&queue.consumed));
    return !failure && !cancel && atomic_load(&queue.consumed) == COUNT;
}
