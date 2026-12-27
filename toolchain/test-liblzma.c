/* SPDX-License-Identifier: MIT */
#include <lzma.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint8_t input[32768], compressed[65536], decoded[sizeof(input) + 1];
static void *reject_alloc(void *opaque, size_t count, size_t size)
{
    (void)opaque; (void)count; (void)size;
    return NULL;
}
static void reject_free(void *opaque, void *ptr)
{
    (void)opaque; (void)ptr;
}

static int finish(lzma_stream *stream)
{
    for (unsigned i = 0; i < 128; ++i) {
        lzma_ret ret = lzma_code(stream, LZMA_FINISH);
        if (ret == LZMA_STREAM_END) return stream->avail_in == 0;
        if (ret != LZMA_OK || !stream->avail_out) return 0;
    }
    return 0;
}

int main(void)
{
    if (strcmp(lzma_version_string(), "5.8.5") != 0 ||
        lzma_version_number() != LZMA_VERSION || !lzma_check_is_supported(LZMA_CHECK_CRC64))
        return 1;
    for (size_t i = 0; i < sizeof(input); ++i)
        input[i] = (uint8_t)((i * 13 + i / 7) % 251);
    size_t size = 0;
    if (lzma_easy_buffer_encode(1, LZMA_CHECK_CRC64, NULL, input, sizeof(input),
                               compressed, &size, sizeof(compressed)) != LZMA_OK)
        return 2;
    uint64_t limit = UINT64_MAX;
    size_t pos = 0, out = 0;
    if (lzma_stream_buffer_decode(&limit, 0, NULL, compressed, &pos, size,
                                 decoded, &out, sizeof(decoded)) != LZMA_OK ||
        pos != size || out != sizeof(input) || memcmp(input, decoded, sizeof(input)) != 0)
        return 3;
    limit = UINT64_MAX; pos = out = 0;
    if (lzma_stream_buffer_decode(&limit, 0, NULL, compressed, &pos, size - 1,
                                 decoded, &out, sizeof(decoded)) == LZMA_OK)
        return 4;
    compressed[size - 1] ^= 1;
    limit = UINT64_MAX; pos = out = 0;
    if (lzma_stream_buffer_decode(&limit, 0, NULL, compressed, &pos, size,
                                 decoded, &out, sizeof(decoded)) == LZMA_OK)
        return 5;
    compressed[size - 1] ^= 1;
    limit = 1; pos = out = 0;
    if (lzma_stream_buffer_decode(&limit, 0, NULL, compressed, &pos, size,
                                 decoded, &out, sizeof(decoded)) != LZMA_MEMLIMIT_ERROR)
        return 6;
    lzma_allocator allocator = { reject_alloc, reject_free, NULL };
    lzma_stream stream = LZMA_STREAM_INIT;
    stream.allocator = &allocator;
    if (lzma_easy_encoder(&stream, 1, LZMA_CHECK_CRC64) != LZMA_MEM_ERROR) {
        lzma_end(&stream);
        return 7;
    }
    lzma_end(&stream);
    stream.allocator = NULL;
    #ifdef __cplusplus
    lzma_mt mt = {};
#else
    lzma_mt mt = {0};
#endif
    mt.threads = 2;
    mt.block_size = 4096;
    mt.preset = 1;
    mt.check = LZMA_CHECK_CRC64;
    for (unsigned cycle = 0; cycle < 2; ++cycle) {
        if (lzma_stream_encoder_mt(&stream, &mt) != LZMA_OK) {
            lzma_end(&stream);
            return 8;
        }
        stream.next_in = input; stream.avail_in = sizeof(input);
        stream.next_out = compressed; stream.avail_out = sizeof(compressed);
        if (!finish(&stream)) {
            lzma_end(&stream);
            return 9;
        }
        size = sizeof(compressed) - stream.avail_out;
    }
    lzma_end(&stream);
    mt.memlimit_threading = UINT64_MAX; mt.memlimit_stop = UINT64_MAX;
    mt.flags = 0;
    for (unsigned cycle = 0; cycle < 2; ++cycle) {
        if (lzma_stream_decoder_mt(&stream, &mt) != LZMA_OK) {
            lzma_end(&stream);
            return 10;
        }
        stream.next_in = compressed; stream.avail_in = size;
        stream.next_out = decoded; stream.avail_out = sizeof(decoded);
        if (!finish(&stream) || stream.avail_out != 1 ||
            memcmp(input, decoded, sizeof(input)) != 0) {
            lzma_end(&stream);
            return 11;
        }
    }
    lzma_end(&stream);
    puts("PASS liblzma 5.8.5 : compression, erreurs, allocation et cycles multithread");
    return 0;
}
