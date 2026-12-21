// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Interface optionnelle Orbis AVC. Contrat et limites dans docs/videodec2.md.
#ifdef __cplusplus
#define PS4_KIT_VD2_ASSERT static_assert
extern "C" {
#else
#define PS4_KIT_VD2_ASSERT _Static_assert
#endif
enum { PS4_KIT_VD2_MODULE = 0xcf, PS4_KIT_VD2_AVC = 1, PS4_KIT_VD2_NV12 = 0 };

typedef struct {
    uint64_t size;
    uint64_t bytes;
    void *address;
} Ps4KitVd2ComputeInfo;

PS4_KIT_VD2_ASSERT(sizeof(Ps4KitVd2ComputeInfo) == 24, "ABI Videodec2");

extern int32_t sceVideodec2QueryComputeMemoryInfo(Ps4KitVd2ComputeInfo *);

typedef struct {
    uint64_t size;
    uint16_t pipe, queue;
    uint8_t check, reserved[3];
} Ps4KitVd2QueueConfig;

PS4_KIT_VD2_ASSERT(sizeof(Ps4KitVd2QueueConfig) == 16, "ABI ComputeConfig");

extern int sceVideodec2AllocateComputeQueue(const Ps4KitVd2QueueConfig *, const Ps4KitVd2ComputeInfo *, void **);
extern int sceVideodec2ReleaseComputeQueue(void *);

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
} Ps4KitVd2DecoderConfig;

typedef struct {
    uint64_t size, cpu_bytes;
    void *cpu;
    uint64_t gpu_bytes;
    void *gpu;
    uint64_t shared_bytes;
    void *shared;
    uint64_t frame;
    uint32_t alignment, reserved;
} Ps4KitVd2DecoderMemory;

PS4_KIT_VD2_ASSERT(sizeof(Ps4KitVd2DecoderConfig) == 72 && offsetof(Ps4KitVd2DecoderConfig, queue) == 40, "config");
PS4_KIT_VD2_ASSERT(sizeof(Ps4KitVd2DecoderMemory) == 72 && offsetof(Ps4KitVd2DecoderMemory, frame) == 56, "memory");
extern int sceVideodec2QueryDecoderMemoryInfo(const Ps4KitVd2DecoderConfig *, Ps4KitVd2DecoderMemory *);
extern int sceVideodec2CreateDecoder(const Ps4KitVd2DecoderConfig *, const Ps4KitVd2DecoderMemory *, void **);
extern int sceVideodec2DeleteDecoder(void *);

typedef struct {
    uint64_t size;
    void *data;
    uint64_t bytes, pts, dts, tag;
} Ps4KitVd2Input;
typedef struct {
    uint64_t size;
    void *base;
    uint64_t bytes;
    uint8_t accepted, reserved[7];
} Ps4KitVd2Frame;
typedef struct {
    uint64_t size;
    uint8_t valid, error, count, padding;
    uint32_t codec, width, pitch, height, reserved;
    void *base;
    uint64_t bytes;
    uint32_t format, stride;
} Ps4KitVd2Picture;

PS4_KIT_VD2_ASSERT(sizeof(Ps4KitVd2Input) == 48 && sizeof(Ps4KitVd2Frame) == 32, "AVC input");
PS4_KIT_VD2_ASSERT(sizeof(Ps4KitVd2Picture) == 56 && offsetof(Ps4KitVd2Picture, base) == 32, "AVC output");
extern int sceVideodec2Decode(void *, Ps4KitVd2Input *, Ps4KitVd2Frame *, Ps4KitVd2Picture *);
extern int sceVideodec2Flush(void *, Ps4KitVd2Frame *, Ps4KitVd2Picture *);

typedef struct {
    uint64_t size;
    uint8_t valid, pad[7];
    uint64_t pts, dts, tag;
    uint8_t metadata[80];
} Ps4KitVd2AvcInfo;

PS4_KIT_VD2_ASSERT(sizeof(Ps4KitVd2AvcInfo) == 120 && offsetof(Ps4KitVd2AvcInfo, pts) == 16, "AVC PTS");
extern int sceVideodec2GetPictureInfo(const Ps4KitVd2Picture *, Ps4KitVd2AvcInfo *, Ps4KitVd2AvcInfo *);


#undef PS4_KIT_VD2_ASSERT

// capacity décrit la surface reconnue par le propriétaire, en octets.
static inline int ps4_kit_vd2_valid_nv12(const Ps4KitVd2Picture *p, size_t capacity,
                                        uint32_t width, uint32_t height, uint32_t coded)
{
    if (!p || p->size != sizeof(*p) || !p->base || p->valid != 1 || p->error ||
        p->count != 1 || p->codec != PS4_KIT_VD2_AVC || p->format != PS4_KIT_VD2_NV12 ||
        !width || !height || ((width | height | coded) & 1) || coded < height ||
        p->width != width || (p->height != height && p->height != coded) ||
        p->bytes > capacity)
        return 0;
    const size_t stride = p->stride ? p->stride : p->pitch;
    return stride >= width && stride <= p->bytes / ((size_t)coded + coded / 2);
}

// Source synchronisée par l’appelant. Destination compacte distincte. Retour 1 ou 0.
static inline int ps4_kit_vd2_copy_nv12(const Ps4KitVd2Picture *p, size_t capacity,
                                      uint32_t width, uint32_t height, uint32_t coded,
                                      void *dst, size_t bytes)
{
    if (!dst || !ps4_kit_vd2_valid_nv12(p, capacity, width, height, coded))
        return 0;
    const size_t rows = (size_t)height + height / 2;
    if (width > bytes / rows)
        return 0;
    const size_t stride = p->stride ? p->stride : p->pitch;
    for (size_t row = 0; row < rows; ++row) {
        const size_t source = row < height ? row : row + coded - height;
        memcpy((uint8_t *)dst + row * width, (const uint8_t *)p->base + source * stride, width);
    }
    return 1;
}

#ifdef __cplusplus
}
#endif
