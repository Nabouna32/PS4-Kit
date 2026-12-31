// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The native stereo AudioOut block is 256 frames. The caller owns pacing,
// synchronization, the native port, and decisions after a failed output.
#define PS4_KIT_PCM_BLOCK_FRAMES 256u
#define PS4_KIT_PCM_BLOCK_CAPACITY (PS4_KIT_PCM_BLOCK_FRAMES * 8u)

typedef enum {
    PS4_KIT_PCM_S16_STEREO, PS4_KIT_PCM_F32_STEREO
} Ps4KitPcmBlockFormat;

typedef enum {
    PS4_KIT_PCM_BLOCK_OK, PS4_KIT_PCM_BLOCK_INVALID, PS4_KIT_PCM_BLOCK_OUTPUT_ERROR
} Ps4KitPcmBlockResult;

typedef struct {
#if defined(__cplusplus)
    alignas(64) uint8_t bytes[PS4_KIT_PCM_BLOCK_CAPACITY];
#else
    _Alignas(64) uint8_t bytes[PS4_KIT_PCM_BLOCK_CAPACITY];
#endif
    size_t pending;
    size_t frame_bytes;
} Ps4KitPcmBlock;

typedef int (*Ps4KitPcmBlockWrite)(void *context, const void *data, size_t bytes);

static inline int ps4_kit_pcm_block_init(Ps4KitPcmBlock *block, Ps4KitPcmBlockFormat format)
{
    if (!block || (format != PS4_KIT_PCM_S16_STEREO && format != PS4_KIT_PCM_F32_STEREO))
        return 0;
    block->pending = 0;
    block->frame_bytes = format == PS4_KIT_PCM_S16_STEREO ? 4u : 8u;
    return 1;
}

static inline int ps4_kit_pcm_block_valid(const Ps4KitPcmBlock *block)
{
    return block && block->pending < PS4_KIT_PCM_BLOCK_FRAMES &&
           (block->frame_bytes == 4u || block->frame_bytes == 8u);
}

static inline int ps4_kit_pcm_block_flush(Ps4KitPcmBlock *block)
{
    if (!ps4_kit_pcm_block_valid(block)) return 0;
    block->pending = 0;
    return 1;
}

static inline Ps4KitPcmBlockResult ps4_kit_detail_pcm_block_send(
    Ps4KitPcmBlock *block, Ps4KitPcmBlockWrite write, void *context)
{
    // Do not repeat an ambiguous native output operation after failure.
    block->pending = 0;
    return write(context, block->bytes, PS4_KIT_PCM_BLOCK_FRAMES * block->frame_bytes)
        ? PS4_KIT_PCM_BLOCK_OK : PS4_KIT_PCM_BLOCK_OUTPUT_ERROR;
}

// source_bytes is the size of the caller-provided PCM buffer. Offset and
// count are in frames, not samples. Source may not alias the work block.
// The callback must not re-enter or mutate the block.
static inline Ps4KitPcmBlockResult ps4_kit_pcm_block_push(
    Ps4KitPcmBlock *block, const void *source, size_t source_bytes,
    size_t offset, size_t count, Ps4KitPcmBlockWrite write, void *context)
{
    if (!ps4_kit_pcm_block_valid(block) || !write)
        return PS4_KIT_PCM_BLOCK_INVALID;
    const size_t frame_bytes = block->frame_bytes;
    const size_t available = source_bytes / frame_bytes;
    if (offset > available || count > available - offset)
        return PS4_KIT_PCM_BLOCK_INVALID;
    if (!count) return PS4_KIT_PCM_BLOCK_OK;
    if (!source) return PS4_KIT_PCM_BLOCK_INVALID;

    const size_t skipped = offset * frame_bytes, needed = count * frame_bytes;
    const uintptr_t base = (uintptr_t)source, target = (uintptr_t)block->bytes;
    if (skipped > UINTPTR_MAX - base)
        return PS4_KIT_PCM_BLOCK_INVALID;
    const uintptr_t address = base + skipped;
    if (needed - 1 > UINTPTR_MAX - address ||
        sizeof(block->bytes) - 1 > UINTPTR_MAX - target ||
        (address <= target ? target - address < needed : address - target < sizeof(block->bytes)))
        return PS4_KIT_PCM_BLOCK_INVALID;

    const uint8_t *input = (const uint8_t *)source + skipped;
    while (count) {
        size_t copied = PS4_KIT_PCM_BLOCK_FRAMES - block->pending;
        if (copied > count) copied = count;
        memcpy(block->bytes + block->pending * frame_bytes, input, copied * frame_bytes);
        block->pending += copied;
        input += copied * frame_bytes;
        count -= copied;
        if (block->pending == PS4_KIT_PCM_BLOCK_FRAMES) {
            const Ps4KitPcmBlockResult status = ps4_kit_detail_pcm_block_send(block, write, context);
            if (status != PS4_KIT_PCM_BLOCK_OK) return status;
        }
    }
    return PS4_KIT_PCM_BLOCK_OK;
}

static inline Ps4KitPcmBlockResult ps4_kit_pcm_block_drain(
    Ps4KitPcmBlock *block, Ps4KitPcmBlockWrite write, void *context)
{
    if (!ps4_kit_pcm_block_valid(block) || !write)
        return PS4_KIT_PCM_BLOCK_INVALID;
    if (!block->pending) return PS4_KIT_PCM_BLOCK_OK;
    const size_t start = block->pending * block->frame_bytes;
    memset(block->bytes + start, 0,
           PS4_KIT_PCM_BLOCK_FRAMES * block->frame_bytes - start);
    return ps4_kit_detail_pcm_block_send(block, write, context);
}
