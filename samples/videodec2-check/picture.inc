// SPDX-License-Identifier: MIT
#include "idr.inc"
#include "sequence.inc"

typedef struct {
    uint64_t size;
    void *data;
    uint64_t bytes, pts, dts, tag;
} Input;
typedef struct {
    uint64_t size;
    void *base;
    uint64_t bytes;
    uint8_t accepted, reserved[7];
} Frame;
typedef struct {
    uint64_t size;
    uint8_t valid, error, count, padding;
    uint32_t codec, width, pitch, height, reserved;
    void *base;
    uint64_t bytes;
    uint32_t format, stride;
} Picture;

_Static_assert(sizeof(Input) == 48 && sizeof(Frame) == 32, "AVC input");
_Static_assert(sizeof(Picture) == 56 && offsetof(Picture, base) == 32, "AVC output");
extern int sceVideodec2Decode(void *, Input *, Frame *, Picture *);
extern int sceVideodec2Flush(void *, Frame *, Picture *);

static void sync_lines(void *base, size_t bytes)
{
#ifdef __ORBIS__
    __asm__ volatile("mfence" ::: "memory");
    for (size_t i = 0; i < bytes; i += 64)
        __asm__ volatile("clflush (%0)" :: "r"((char *)base + i) : "memory");
    __asm__ volatile("mfence" ::: "memory");
#else
    (void)base;
    (void)bytes;
#endif
}

enum { WIDTH = 1920, HEIGHT = 1080, CODED = 1088, ROWS = HEIGHT * 3 / 2, COUNT = 510, SLOTS = 4 };
enum { FRAME_BYTES = ROWS * WIDTH, DEPTH = CHECK_PIXELS ? 4 : 1 };
static uint8_t copies_nv12[DEPTH][FRAME_BYTES];
#if CHECK_PIXELS
#include "blake2s.inc"
#endif

typedef struct {
    uint64_t gap, decode, flush, read_sync, copy, wait, hash, release_sync, info;
    unsigned calls, slot, pitch, stride, height;
} Timings;

#if MEASURE
// Écriture différée sur le fichier uniquement, hors intervalle mesuré.
static int write_samples(FILE *file, const Timings *samples)
{
    for (unsigned i = 0; i < COUNT; ++i) {
        const Timings *t = &samples[i];
        uint64_t parts = t->decode + t->flush + t->read_sync + t->copy + t->wait + t->release_sync +
                         t->info;
        if (parts > t->gap) return 0;
        if (fprintf(file, "A14 %u %u %u %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu\n",
                    i + 1, t->calls, t->slot, (unsigned long long)t->gap,
                    (unsigned long long)t->decode, (unsigned long long)t->flush, (unsigned long long)t->read_sync,
                    (unsigned long long)t->copy, (unsigned long long)t->wait, (unsigned long long)t->hash,
                    (unsigned long long)t->release_sync, (unsigned long long)t->info,
                    (unsigned long long)(t->gap - parts)) < 0) return 0;
    }
    return fflush(file) == 0;
}

static uint64_t time_us(void);
#if CHECK_PIXELS
#include "worker.inc"
#endif

#endif
static int verify_picture(FILE *file, const Picture *p, size_t capacity, unsigned index, Timings *times)
{
    size_t stride = p->stride ? p->stride : p->pitch;
    if (p->size != sizeof(*p) || p->valid != 1 || p->error || p->count != 1 ||
        p->codec != 1 || p->format != 0 || p->width != WIDTH || (p->height != HEIGHT && p->height != CODED) ||
        stride < WIDTH || p->bytes > capacity || stride > p->bytes / (CODED * 3 / 2)) {
        trace(file, "INVALID_PICTURE", p->format, index);
        trace(file, "INVALID_LAYOUT", p->width, p->height);
        return 0;
    }
#if MEASURE
#if CHECK_PIXELS
    if (!reserve_copy(file, index, times)) return 0;
#endif
    uint64_t syncing = time_us();
#endif
    uint8_t *pixels = copies_nv12[index % DEPTH];
    times->pitch = p->pitch;
    times->stride = p->stride;
    times->height = p->height;
    sync_lines(p->base, stride * CODED * 3 / 2);
#if MEASURE
    uint64_t before = time_us();
#endif
    // Le SPS retire huit lignes en bas. Le plan UV suit les 1088 lignes codées.
    for (unsigned row = 0; row < ROWS; ++row) {
        size_t source = row < HEIGHT ? row : row + CODED - HEIGHT;
        memcpy(pixels + row * WIDTH, (const uint8_t *)p->base + source * stride, WIDTH);
    }
#if MEASURE
    uint64_t copied = time_us();
    if (!syncing || before < syncing || copied < before) return 0;
    times->read_sync = before - syncing;
    times->copy = copied - before;
#endif
#if !CHECK_PIXELS
    // En l’absence d’affichage, conserver la copie observable par le compilateur.
    __asm__ volatile("" : : "m"(copies_nv12) : "memory");
#endif
    return 1;
}

#if MEASURE
#ifdef __ORBIS__
extern uint64_t sceKernelGetProcessTime(void);
#endif
static uint64_t time_us(void)
{
#ifdef __ORBIS__
    return sceKernelGetProcessTime();
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
#endif
}

#endif
typedef struct {
    uint64_t size;
    uint8_t valid, pad[7];
    uint64_t pts, dts, tag;
    uint8_t metadata[80];
} AvcInfo;

_Static_assert(sizeof(AvcInfo) == 120 && offsetof(AvcInfo, pts) == 16, "AVC PTS");
extern int sceVideodec2GetPictureInfo(const Picture *, AvcInfo *, AvcInfo *);

static int run_sequence(FILE *file, void *decoder_handle, Block *pool, size_t frame_size)
{
    _Static_assert(sizeof(lengths) / sizeof(*lengths) == COUNT, "AVC units");
    const size_t slot = (frame_size + 16383) & ~(size_t)16383;
    const size_t spacing = slot + 16384;
    // Unités immuables, alignées séparément et conservées jusqu’à AVC_DELETE.
    size_t offsets[COUNT], total = 0, cursor = 0;
    for (unsigned i = 0; i < COUNT; ++i) {
        if (!lengths[i] || lengths[i] > sizeof(idr) - cursor) return 0;
        offsets[i] = total;
        total += (lengths[i] + 64u + 16383u) & ~(size_t)16383;
        cursor += lengths[i];
    }
    if (cursor != sizeof(idr) || total > 32 * 1024 * 1024) return 0;
    pool->bytes = total + SLOTS * spacing;
    if (!reserve(file, pool, 2)) return 0;
    uint8_t *base = pool->base;
    memset(base, 0, pool->bytes);
    cursor = 0;
    for (unsigned i = 0; i < COUNT; ++i) {
        memcpy(base + offsets[i], idr + cursor, lengths[i]);
        cursor += lengths[i];
    }
    sync_lines(base, pool->bytes);
#if MEASURE
    static Timings samples[COUNT];
    memset(samples, 0, sizeof samples);
    if (!trace(file, "SAMPLE_BYTES", 0, sizeof samples)) return 0;
    uint64_t copies = 0, hashes = 0;
    _Static_assert(sizeof expected == COUNT * 32 && sizeof positions == sizeof lengths, "A14");
    if (!trace(file, "STREAM_BYTES", 0, sizeof idr)) return 0;
    if (!trace(file, "SLOT_BYTES", SLOTS, slot) || !trace(file, "INPUT_BYTES", 0, total) ||
        !trace(file, "CPU_COPY_AND_REFERENCE", 0, sizeof copies_nv12 + (CHECK_PIXELS ? sizeof expected : 0))) return 0;
#endif
    uint8_t *frames = base + total;
    unsigned seen = 0, returns[SLOTS] = {0};
    Timings layout = {0};
#if MEASURE
    unsigned flushes = 0, over = 0;
    uint64_t decode = 0, flush = 0, checks = 0, worst = 0;
#if CHECK_PIXELS
    if (!start_worker(file)) return 0;
#endif
    uint64_t start = time_us(), previous = start;
    if (!start) return 0;
#endif
    enum State { FRESH, PENDING, UNUSED, RETURNED };
    enum State state[SLOTS] = {FRESH};
    unsigned next = 0, reused = 0;
    for (unsigned i = 0; i < 2 * COUNT && seen < COUNT; ++i) {
        unsigned selected = next;
        for (unsigned n = 0; n < SLOTS; ++n) {
            if (state[selected] == FRESH || state[selected] == RETURNED) break;
            selected = (selected + 1) % SLOTS;
        }
        if (state[selected] != FRESH && state[selected] != RETURNED) {
            trace(file, "POOL_EXHAUSTED", -1, i);
            return 0;
        }
        if (state[selected] == RETURNED) ++reused;
        next = (selected + 1) % SLOTS;
        Frame frame = {.size = sizeof(frame), .base = frames + selected * spacing, .bytes = slot};
        Picture p = {.size = sizeof(p)};
        int rc;
#if MEASURE
        uint64_t before = time_us();
#endif
        if (i < COUNT) {
            unsigned position = positions[i];
            Input input = {.size = sizeof(input), .data = base + offsets[i], .bytes = lengths[i],
                           .pts = 90000 + position * 3600, .dts = 86400 + i * 3600};
            rc = sceVideodec2Decode(decoder_handle, &input, &frame, &p);
        } else {
#if MEASURE
            ++flushes;
#endif
            rc = sceVideodec2Flush(decoder_handle, &frame, &p);
        }
#if MEASURE
        uint64_t after = time_us();
        if (before < previous || after < before) return 0;
#endif
        if (rc || p.error || frame.accepted > 1) {
            trace(file, i < COUNT ? "DECODE_ERROR" : "FLUSH_ERROR", rc, i);
            trace(file, "PICTURE_ERROR", p.error, frame.accepted);
            return 0;
        }
#if MEASURE
        Timings *t = &samples[seen];
        ++t->calls;
        if (i < COUNT) {
            t->decode += after - before;
            decode += after - before;
        } else {
            t->flush += after - before;
            flush += after - before;
        }
#else
        Timings current = {0};
        Timings *t = &current;
#endif
        // Par prudence, conserver aussi les offres non acceptées jusqu’à AVC_DELETE.
        state[selected] = frame.accepted ? PENDING : UNUSED;
        if (!p.valid) {
            if (i >= COUNT)
                break;
            continue;
        }
        unsigned j = 0;
        while (j < SLOTS && p.base != frames + j * spacing)
            ++j;
        if (j == SLOTS || state[j] != PENDING || seen > i) {
            trace(file, "UNKNOWN_FRAME", -1, 0);
            return 0;
        }
        if (!verify_picture(file, &p, slot, seen, t))
            return 0;
        if (!seen) layout = *t;
        if (t->stride != layout.stride || t->pitch != layout.pitch || t->height != layout.height) {
            trace(file, "LAYOUT_CHANGED", -1, seen);
            return 0;
        }
#if MEASURE
        copies += t->copy;
        uint64_t syncing = time_us();
#endif
        sync_lines(p.base, spacing);
#if MEASURE
        uint64_t synced = time_us();
#endif
        AvcInfo info = {.size = sizeof(info)};
        rc = sceVideodec2GetPictureInfo(&p, &info, NULL);
#if MEASURE
        uint64_t got_info = time_us();
        if (syncing < after || synced < syncing || got_info < synced) return 0;
        t->release_sync = synced - syncing;
        t->info = got_info - synced;
        t->slot = j;
#endif
        if (rc || info.size != sizeof(info) || info.valid != 1 || info.pts != 90000 + seen * 3600) {
            trace(file, "PTS_ERROR", rc, info.pts);
            return 0;
        }
#if CHECK_PIXELS
        atomic_store_explicit(&queue.published, seen + 1, memory_order_release);
#endif
        state[j] = RETURNED;
        ++returns[j];
        ++seen;
#if MEASURE
        uint64_t now = time_us();
        if (now < got_info) return 0;
        checks += now - after;
        uint64_t gap = now - previous;
        t->gap = gap;
        if (gap > worst) worst = gap;
        if (gap > 40000) ++over;
        previous = now;
#endif
    }
    if (seen != COUNT) {
        trace(file, "INCOMPLETE", -1, seen);
        return 0;
    }
    unsigned recycled = 0;
    for (unsigned j = 0; j < SLOTS; ++j)
        if (returns[j]) recycled += returns[j] - 1;
    if (!recycled || !reused) return 0;
#if MEASURE
    uint64_t drain = 0, waits = 0;
#if CHECK_PIXELS
    if (!join_worker(file, 0)) return 0;
    uint64_t end = time_us();
    if (end < previous) return 0;
    drain = end - previous;
    for (unsigned n = 0; n < COUNT; ++n) {
        samples[n].hash = queue.hash_us[n];
        hashes += samples[n].hash;
        waits += samples[n].wait;
    }
    if (!trace(file, "QUEUE_PEAK", 0, queue.peak) ||
        !trace(file, "QUEUE_STALLS", 0, queue.stalls) ||
        !trace(file, "VALIDATED", 0, atomic_load(&queue.consumed))) return 0;
#endif
    uint64_t elapsed = previous - start + drain;
    if (!elapsed) return 0;
    if (!trace(file, "PITCH", 0, samples[0].pitch) ||
        !trace(file, "STRIDE", 0, samples[0].stride) ||
        !trace(file, "HEIGHT", 0, samples[0].height) ||
        !trace(file, "UV_ROW", 0, CODED)) return 0;
    uint64_t progress = 0;
    for (unsigned n = 0; n < COUNT; ++n) {
        progress += samples[n].gap;
        if ((n == 0 || (n + 1) % 50 == 0 || n + 1 == COUNT) &&
            (!trace(file, "PTS", n + 1, 90000 + n * 3600) ||
             !trace(file, "PROGRESS_US", n + 1, progress))) return 0;
    }
    for (unsigned j = 0; j < SLOTS; ++j) {
        if (!trace(file, "SLOT_RETURNS", j, returns[j])) return 0;
    }
    if (!write_samples(file, samples)) return 0;
    if (checks < copies + waits) return 0;
    return trace(file, "WAIT_US", 0, waits) && trace(file, "DRAIN_US", 0, drain) &&
           trace(file, "COPY_US", 0, copies) && trace(file, "HASH_US", 0, hashes) &&
           trace(file, "SYNC_AND_INFO_US", 0, checks - copies - waits) &&
           trace(file, "FRAMES", 0, seen) && trace(file, "FLUSHES", 0, flushes) &&
           trace(file, "NV12_BYTES", 0, FRAME_BYTES * (uint64_t)seen) &&
           trace(file, "REOFFERS", 0, reused) && trace(file, "RECYCLED", 0, recycled) &&
           trace(file, "DECODE_US", 0, decode) && trace(file, "FLUSH_US", 0, flush) && trace(file, "OUTPUT_US", 0, checks) &&
           trace(file, "ELAPSED_US", 0, elapsed) && trace(file, "MAX_GAP_US", 0, worst) &&
           trace(file, "GAPS_OVER_40MS", 0, over) &&
           trace(file, "MILLI_FPS", 0, 1000000000ULL * seen / elapsed);
#else
    return 1;
#endif
}


static int decode_sequence(FILE *file, void *decoder_handle, Block *pool, size_t frame_size)
{
    int ok = run_sequence(file, decoder_handle, pool, frame_size);
#if CHECK_PIXELS
    if (queue.running) {
        join_worker(file, 1);
        return 0;
    }
#endif
    return ok;
}
