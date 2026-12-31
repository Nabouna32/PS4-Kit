// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <ps4-kit/pcm_block.h>

typedef struct {
    uint8_t bytes[3 * PS4_KIT_PCM_BLOCK_CAPACITY];
    size_t used, frames, calls;
    int fail;
} Capture;

static int output(void *opaque, const void *data, size_t bytes)
{
    Capture *c = (Capture *)opaque;
    assert(bytes == c->frames * PS4_KIT_PCM_BLOCK_FRAMES);
    ++c->calls;
    if (c->fail) return 0;
    assert(c->used + bytes <= sizeof(c->bytes));
    memcpy(c->bytes + c->used, data, bytes);
    c->used += bytes;
    return 1;
}

static void format_test(Ps4KitPcmBlockFormat format, size_t frame_bytes)
{
    Ps4KitPcmBlock block;
    Capture output_data = {{0}, 0, frame_bytes, 0, 0};
    uint8_t input[514 * 8];
    size_t i;
    for (i = 0; i < sizeof(input); ++i) input[i] = (uint8_t)(i * 13 + 7);
    assert(ps4_kit_pcm_block_init(&block, format));
    assert(block.frame_bytes == frame_bytes && !block.pending);
    assert((uintptr_t)block.bytes % 64u == 0);

    // Skip the first frame; cross two block boundaries with fragments.
    assert(ps4_kit_pcm_block_push(&block, input, 514 * frame_bytes, 1, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_OK);
    assert(block.pending == 1 && output_data.calls == 0);
    assert(ps4_kit_pcm_block_push(&block, input, 514 * frame_bytes, 2, 512,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_OK);
    assert(block.pending == 1 && output_data.calls == 2);
    assert(!memcmp(output_data.bytes, input + frame_bytes, 512 * frame_bytes));
    assert(ps4_kit_pcm_block_drain(&block, output, &output_data) == PS4_KIT_PCM_BLOCK_OK);
    assert(!block.pending && output_data.calls == 3);
    assert(!memcmp(output_data.bytes, input + frame_bytes, 513 * frame_bytes));
    for (i = 513 * frame_bytes; i < 768 * frame_bytes; ++i)
        assert(output_data.bytes[i] == 0);
    assert(ps4_kit_pcm_block_drain(&block, output, &output_data) == PS4_KIT_PCM_BLOCK_OK);
    assert(output_data.calls == 3);

    // Invalid source span cannot change the pending state or call the sink.
    assert(ps4_kit_pcm_block_push(&block, input, frame_bytes, 1, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_INVALID);
    assert(ps4_kit_pcm_block_push(&block, input, SIZE_MAX, SIZE_MAX, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_INVALID);
    assert(ps4_kit_pcm_block_push(&block, block.bytes, sizeof(block.bytes), 0, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_INVALID);
    // The entire work object is reserved, including frame counters.
    assert(ps4_kit_pcm_block_push(&block, &block.pending, sizeof(block.pending), 0, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_INVALID);
    assert(ps4_kit_pcm_block_push(&block, &block.frame_bytes, sizeof(block.frame_bytes), 0, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_INVALID);
    assert(ps4_kit_pcm_block_push(&block, NULL, 0, 0, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_INVALID);
    assert(!block.pending && output_data.calls == 3);
    assert(ps4_kit_pcm_block_push(&block, NULL, 0, 0, 0,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_OK);

    assert(ps4_kit_pcm_block_push(&block, input, frame_bytes, 0, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_OK);
    assert(ps4_kit_pcm_block_flush(&block) && !block.pending);
    assert(output_data.calls == 3);
    output_data.fail = 1;
    assert(ps4_kit_pcm_block_push(&block, input, sizeof(input), 0, 512,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_OUTPUT_ERROR);
    assert(!block.pending && output_data.calls == 4); // no repeated output
    assert(ps4_kit_pcm_block_push(&block, input, frame_bytes, 0, 1,
                                 output, &output_data) == PS4_KIT_PCM_BLOCK_OK);
    assert(ps4_kit_pcm_block_drain(&block, output, &output_data) == PS4_KIT_PCM_BLOCK_OUTPUT_ERROR);
    assert(!block.pending && output_data.calls == 5);
}

int main(void)
{
    format_test(PS4_KIT_PCM_S16_STEREO, 4);
    format_test(PS4_KIT_PCM_F32_STEREO, 8);
    return 0;
}
