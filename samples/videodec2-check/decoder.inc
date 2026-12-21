// SPDX-License-Identifier: MIT
// Contrat expérimental limité à la sonde, sources dans README.md.
typedef struct {
    uint64_t size;
    uint32_t resource, codec, profile, level;
    int32_t width, height, references;
    uint32_t depth;
    void *queue;
    uint64_t affinity;
    int32_t priority;
    uint8_t progressive, check, reserved[2];
    void *extra;
} DecoderConfig;

typedef struct {
    uint64_t size, cpu_bytes;
    void *cpu;
    uint64_t gpu_bytes;
    void *gpu;
    uint64_t shared_bytes;
    void *shared;
    uint64_t frame;
    uint32_t alignment, reserved;
} DecoderMemory;

_Static_assert(sizeof(DecoderConfig) == 72 && offsetof(DecoderConfig, queue) == 40, "config");
_Static_assert(sizeof(DecoderMemory) == 72 && offsetof(DecoderMemory, frame) == 56, "memory");
extern int sceVideodec2QueryDecoderMemoryInfo(const DecoderConfig *, DecoderMemory *);
extern int sceVideodec2CreateDecoder(const DecoderConfig *, const DecoderMemory *, void **);
extern int sceVideodec2DeleteDecoder(void *);
extern int sceKernelMapNamedFlexibleMemory(void **, size_t, int, int, const char *);

typedef struct {
    size_t bytes;
    void *base;
    off_t offset;
    int direct;
} Block;

static int reserve(FILE *file, Block *block, int kind)
{
    if (!block->bytes)
        return 1;
    int rc;
    if (kind == 0) {
        rc = sceKernelMapNamedFlexibleMemory(&block->base, block->bytes, 3, 0, "KitAvc");
    } else {
        size_t limit = sceKernelGetDirectMemorySize();
        if (limit > INT64_MAX || limit < block->bytes)
            return 0;
        rc = sceKernelAllocateDirectMemory(0, limit, block->bytes, 16384,
                                           kind == 1 ? 3 : 0, &block->offset);
        int logged = trace(file, "AVC_ALLOC", rc, block->bytes);
        if (rc || block->offset < 0 || block->offset % 16384 ||
            (uint64_t)block->offset > limit - block->bytes)
            return 0;
        block->direct = 1;
        if (!logged)
            return 0;
        rc = sceKernelMapDirectMemory(&block->base, block->bytes, kind == 1 ? 0x32 : 0x33,
                                      0, block->offset, 16384);
    }
    if (rc)
        block->base = NULL;
    return trace(file, "AVC_MAP", rc, block->bytes) && !rc && block->base &&
           (uintptr_t)block->base % 16384 == 0;
}

static int dispose(FILE *file, Block *block)
{
    int ok = 1;
    if (block->base) {
        int rc = sceKernelMunmap(block->base, block->bytes);
        ok = trace(file, "AVC_UNMAP", rc, block->bytes);
        if (rc)
            return 0;
    }
    if (block->direct) {
        int rc = sceKernelReleaseDirectMemory(block->offset, block->bytes);
        ok &= trace(file, "AVC_FREE", rc, block->bytes) && !rc;
    }
    return ok;
}

// Une propriété incertaine interdit de restituer la file et ses dépendances.
#include "picture.inc"

enum Outcome { UNKNOWN = -1, FAILED, PASSED };

static enum Outcome decoder(FILE *file, void *queue)
{
    const DecoderConfig config = {
        .size = sizeof(config), .resource = 1, .codec = 1, .profile = 100, .level = 51,
        .width = WIDTH, .height = HEIGHT, .references = 4, .depth = 1,
        .queue = queue, .affinity = 0x3f, .priority = 490, .progressive = 1
    };
    DecoderMemory memory = {.size = sizeof(memory)};
    int rc = sceVideodec2QueryDecoderMemoryInfo(&config, &memory);
    if (!trace(file, "AVC_QUERY", rc, memory.frame) || rc)
        return FAILED;
    uint64_t sizes[] = {memory.cpu_bytes, memory.gpu_bytes, memory.shared_bytes};
    const char *names[] = {"AVC_CPU", "AVC_GPU", "AVC_SHARED"};
    Block blocks[3] = {0};
    for (int i = 0; i < 3; ++i) {
        if (!trace(file, names[i], 0, sizes[i]) || sizes[i] > 64 * 1024 * 1024)
            return FAILED;
        blocks[i].bytes = (sizes[i] + 16383) & ~(size_t)16383;
    }
    if (!trace(file, "AVC_ALIGN", 0, memory.alignment) || memory.size != sizeof(memory) ||
        memory.cpu || memory.gpu || memory.shared || !memory.alignment ||
        (memory.alignment & (memory.alignment - 1)) || memory.alignment > 16384 || memory.frame > 8 * 1024 * 1024 ||
        memory.frame < WIDTH * CODED * 3 / 2)
        return FAILED;
    Block pool = {0};
    int ok = 0;
    void *handle = NULL;
    for (int i = 0; i < 3; ++i)
        if (!reserve(file, &blocks[i], i))
            goto cleanup;
    memory.cpu = blocks[0].base;
    memory.cpu_bytes = blocks[0].bytes;
    memory.gpu = blocks[1].base;
    memory.gpu_bytes = blocks[1].bytes;
    memory.shared = blocks[2].base;
    memory.shared_bytes = blocks[2].bytes;
    rc = sceVideodec2CreateDecoder(&config, &memory, &handle);
    ok = trace(file, "AVC_CREATE", rc, 0);
    if ((rc == 0) != (handle != NULL))
        return UNKNOWN;
    if (rc) {
        ok = 0;
        goto cleanup;
    }
    if (ok)
        ok = decode_sequence(file, handle, &pool, memory.frame);
    rc = sceVideodec2DeleteDecoder(handle);
    ok &= trace(file, "AVC_DELETE", rc, 0);
    if (rc)
        return UNKNOWN;
cleanup:
    ok &= dispose(file, &pool);
    for (int i = 2; i >= 0; --i)
        ok &= dispose(file, &blocks[i]);
    return ok ? PASSED : FAILED;
}
