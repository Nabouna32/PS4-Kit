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

static int verify_picture(FILE *file, const Picture *p, size_t capacity, unsigned index)
{
    size_t stride = p->stride ? p->stride : p->pitch;
    int logged = trace(file, "WIDTH", 0, p->width);
    logged &= trace(file, "PITCH", 0, p->pitch);
    logged &= trace(file, "RAW_STRIDE", 0, p->stride);
    logged &= trace(file, "HEIGHT", 0, p->height);
    logged &= trace(file, "STRIDE", 0, stride);
    logged &= trace(file, "FORMAT", p->format, p->bytes);
    if (!logged || p->size != sizeof(*p) || p->valid != 1 || p->error ||
        p->count != 1 || p->codec != 1 || p->format != 0 ||
        p->width != 320 || p->height != 240 || stride < 320 ||
        p->bytes > capacity || stride > p->bytes / 360)
        return 0;
    sync_lines(p->base, stride * 360);
    // Copie compacte indépendante avant toute nouvelle présentation au décodeur.
    static uint8_t pixels[320 * 360];
    for (unsigned row = 0; row < 360; ++row)
        memcpy(pixels + row * 320, (const uint8_t *)p->base + row * stride, 320);
    for (unsigned row = 0; row < 360; ++row) {
        for (unsigned x = 0; x < 320; ++x) {
            unsigned expected = row < 240 ? 32 + (row < 16 && x < 16 ? 8 * index : 0) + 8 * (x / 16) + row / 16 :
                                (x & 1) ? 192 - x / 16 : 64 + (row - 240) / 8;
            if (pixels[row * 320 + x] != expected) {
                trace(file, "PIXEL_MISMATCH", -1, row * 320 + x);
                return 0;
            }
        }
    }
    return trace(file, "NV12_PASS", 0, 115200);
}

typedef struct {
    uint64_t size;
    uint8_t valid, pad[7];
    uint64_t pts, dts, tag;
    uint8_t metadata[80];
} AvcInfo;

_Static_assert(sizeof(AvcInfo) == 120 && offsetof(AvcInfo, pts) == 16, "AVC PTS");
extern int sceVideodec2GetPictureInfo(const Picture *, AvcInfo *, AvcInfo *);

static int decode_sequence(FILE *file, void *decoder_handle, Block *pool, size_t frame_size)
{
    enum { COUNT = 7, SLOTS = 4, INPUT = 131072 };
    static const unsigned display_order[COUNT] = {0, 2, 1, 4, 3, 6, 5};
    _Static_assert(sizeof(lengths) / sizeof(*lengths) == COUNT, "AVC units");
    const size_t slot = (frame_size + 16383) & ~(size_t)16383;
    // Une page séparée après chaque surface pour les métadonnées AVC.
    const size_t spacing = slot + 16384;
    pool->bytes = COUNT * INPUT + SLOTS * spacing;
    if (!reserve(file, pool, 2))
        return 0;
    uint8_t *base = pool->base;
    memset(base, 0, pool->bytes);
    size_t cursor = 0;
    for (unsigned i = 0; i < COUNT; ++i) {
        if (lengths[i] > INPUT - 64 || lengths[i] > sizeof(idr) - cursor)
            return 0;
        memcpy(base + i * INPUT, idr + cursor, lengths[i]);
        cursor += lengths[i];
    }
    if (cursor != sizeof(idr))
        return 0;
    sync_lines(base, pool->bytes);
    unsigned seen = 0;
    if (!trace(file, "SLOT_BYTES", SLOTS, slot)) return 0;
    uint8_t *frames = base + COUNT * INPUT;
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
        if (state[selected] == RETURNED) {
            if (!trace(file, "REOFFER", i, selected)) return 0;
            ++reused;
        }
        next = (selected + 1) % SLOTS;
        Frame frame = {.size = sizeof(frame), .base = frames + selected * spacing, .bytes = slot};
        if (!trace(file, "OFFER", i, selected)) return 0;
        Picture p = {.size = sizeof(p)};
        int rc;
        if (i < COUNT) {
            Input input = {.size = sizeof(input), .data = base + i * INPUT, .bytes = lengths[i],
                           .pts = 90000 + display_order[i] * 3600, .dts = 86400 + i * 3600};
            if (!trace(file, "INPUT_PTS", i, input.pts) || !trace(file, "INPUT_DTS", i, input.dts)) return 0;
            rc = sceVideodec2Decode(decoder_handle, &input, &frame, &p);
        } else {
            rc = sceVideodec2Flush(decoder_handle, &frame, &p);
        }
        int logged = trace(file, i < COUNT ? "DECODE" : "FLUSH", rc, frame.accepted);
        logged &= trace(file, "PICTURE", p.error, p.valid);
        if (!logged || rc || p.error || frame.accepted > 1)
            return 0;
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
        if (!trace(file, "SURFACE", i, j)) return 0;
        if (!verify_picture(file, &p, slot, seen))
            return 0;
        sync_lines(p.base, spacing);
        AvcInfo info = {.size = sizeof(info)};
        rc = sceVideodec2GetPictureInfo(&p, &info, NULL);
        if (!trace(file, "PTS", rc, info.pts) || rc || info.size != sizeof(info) ||
            info.valid != 1 || info.pts != 90000 + seen * 3600)
            return 0;
        state[j] = RETURNED;
        if (!trace(file, "RETURNED", i, j)) return 0;
        ++seen;
    }
    if (!trace(file, "REOFFERS", reused ? 0 : -1, reused) || !reused) return 0;
    return trace(file, "FRAMES", seen == COUNT ? 0 : -1, seen) && seen == COUNT;
}
