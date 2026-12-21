// SPDX-License-Identifier: MIT
#include "idr.inc"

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

static int verify_picture(FILE *file, const Picture *p, size_t capacity)
{
    size_t stride = p->stride ? p->stride : p->pitch;
    int logged = trace(file, "WIDTH", 0, p->width);
    logged &= trace(file, "HEIGHT", 0, p->height);
    logged &= trace(file, "STRIDE", 0, stride);
    logged &= trace(file, "FORMAT", p->format, p->bytes);
    if (!logged || p->size != sizeof(*p) || p->valid != 1 || p->error ||
        p->count != 1 || p->codec != 1 || p->format != 0 ||
        p->width != 320 || p->height != 240 || stride < 320 ||
        p->bytes > capacity || stride > p->bytes / 360)
        return 0;
    sync_lines(p->base, stride * 360);
    const uint8_t *pixels = p->base;
    for (unsigned row = 0; row < 360; ++row) {
        for (unsigned x = 0; x < 320; ++x) {
            unsigned expected = row < 240 ? 32 + 8 * (x / 16) + row / 16 :
                                (x & 1) ? 192 - x / 16 : 64 + (row - 240) / 8;
            if (pixels[row * stride + x] != expected) {
                trace(file, "PIXEL_MISMATCH", -1, row * 320 + x);
                return 0;
            }
        }
    }
    return trace(file, "NV12_PASS", 0, 115200);
}

static int decode_idr(FILE *file, void *decoder_handle, Block *pool, size_t frame_size)
{
    const size_t input_size = (sizeof(idr) + 64 + 16383) & ~(size_t)16383;
    const size_t slot = (frame_size + 16383) & ~(size_t)16383;
    pool->bytes = input_size + 2 * slot;
    if (!reserve(file, pool, 2))
        return 0;
    uint8_t *base = pool->base;
    memset(base, 0, pool->bytes);
    memcpy(base, idr, sizeof(idr));
    sync_lines(base, pool->bytes);
    Input input = {.size = sizeof(input), .data = base, .bytes = sizeof(idr), .dts = UINT64_MAX};
    void *first = base + input_size;
    void *second = base + input_size + slot;
    for (int attempt = 0; attempt < 2; ++attempt) {
        Frame frame = {.size = sizeof(frame), .base = attempt ? second : first, .bytes = slot};
        Picture picture = {.size = sizeof(picture)};
        int rc = attempt ? sceVideodec2Flush(decoder_handle, &frame, &picture) :
                           sceVideodec2Decode(decoder_handle, &input, &frame, &picture);
        int logged = trace(file, attempt ? "FLUSH" : "DECODE", rc, frame.accepted);
        logged &= trace(file, "PICTURE", picture.error, picture.valid);
        if (!logged || rc || picture.error)
            return 0;
        if (!picture.valid)
            continue;
        if (picture.base != first && (!attempt || picture.base != second)) {
            trace(file, "UNKNOWN_FRAME", -1, 0);
            return 0;
        }
        return verify_picture(file, &picture, slot);
    }
    trace(file, "NO_PICTURE", -1, 0);
    return 0;
}
