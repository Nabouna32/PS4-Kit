/* SPDX-License-Identifier: MIT */
#include <zstd.h>
#include <zstd_errors.h>
#include <zdict.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { DATA_SIZE = 2 * 1024 * 1024, SAMPLE_SIZE = 1024, SAMPLE_COUNT = 64 };
static unsigned char input[DATA_SIZE], compressed[DATA_SIZE + 65536], decoded[DATA_SIZE + 1];
static unsigned char samples[SAMPLE_COUNT * SAMPLE_SIZE], dictionary[4096];
static size_t sample_sizes[SAMPLE_COUNT];

static int roundtrip(void)
{
    size_t n = ZSTD_compress(compressed, sizeof(compressed), input, sizeof(input), 3);
    if (ZSTD_isError(n)) return 0;
    size_t d = ZSTD_decompress(decoded, sizeof(decoded), compressed, n);
    if (d != sizeof(input) || memcmp(input, decoded, d) != 0) return 0;
    if (!ZSTD_isError(ZSTD_decompress(decoded, sizeof(input) - 1, compressed, n))) return 0;
    if (!ZSTD_isError(ZSTD_decompress(decoded, sizeof(decoded), compressed, n - 1))) return 0;
    return 1;
}

static int streaming(void)
{
    ZSTD_CCtx *cctx = ZSTD_createCCtx();
    ZSTD_DCtx *dctx = ZSTD_createDCtx();
    int ok = 0;
    size_t rc = 0, size = 0;
    ZSTD_inBuffer in = {input, sizeof(input) / 2, 0};
    ZSTD_outBuffer out = {compressed, sizeof(compressed), 0};
    if (!cctx || !dctx) goto done;
    if (ZSTD_isError(ZSTD_CCtx_setParameter(cctx, ZSTD_c_nbWorkers, 2)) ||
        ZSTD_isError(ZSTD_CCtx_setParameter(cctx, ZSTD_c_jobSize, 512 * 1024)) ||
        ZSTD_isError(ZSTD_CCtx_setParameter(cctx, ZSTD_c_checksumFlag, 1)) ||
        ZSTD_isError(ZSTD_CCtx_setPledgedSrcSize(cctx, sizeof(input)))) goto done;
    for (unsigned i = 0; i < 128 && in.pos < in.size; ++i) {
        rc = ZSTD_compressStream2(cctx, &out, &in, ZSTD_e_continue);
        if (ZSTD_isError(rc) || out.pos == out.size) goto done;
    }
    if (in.pos != in.size) goto done;
    in.size = sizeof(input);
    for (unsigned i = 0; i < 128; ++i) {
        rc = ZSTD_compressStream2(cctx, &out, &in, ZSTD_e_end);
        if (ZSTD_isError(rc) || out.pos == out.size) goto done;
        if (rc == 0) break;
    }
    if (rc || in.pos != in.size) goto done;
    size = out.pos;
    if (ZSTD_getFrameContentSize(compressed, size) != sizeof(input)) goto done;
    in.src = compressed; in.size = size; in.pos = 0;
    out.dst = decoded; out.size = sizeof(decoded); out.pos = 0;
    for (unsigned i = 0; i < 128; ++i) {
        rc = ZSTD_decompressStream(dctx, &out, &in);
        if (ZSTD_isError(rc) || out.pos == out.size) goto done;
        if (rc == 0) break;
    }
    if (rc || in.pos != size || out.pos != sizeof(input) ||
        memcmp(input, decoded, sizeof(input)) != 0) goto done;
    compressed[size - 1] ^= 1;
    rc = ZSTD_decompress(decoded, sizeof(decoded), compressed, size);
    compressed[size - 1] ^= 1;
    ok = ZSTD_isError(rc) && ZSTD_getErrorCode(rc) == ZSTD_error_checksum_wrong;
done:
    ZSTD_freeDCtx(dctx);
    ZSTD_freeCCtx(cctx);
    return ok;
}

static int dictionary_test(void)
{
    uint32_t rng = 0x12345678u;
    for (size_t s = 0; s < SAMPLE_COUNT; ++s) {
        sample_sizes[s] = SAMPLE_SIZE;
        for (size_t i = 0; i < SAMPLE_SIZE; ++i) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            samples[s * SAMPLE_SIZE + i] = (uint8_t)(i % 31 == 0 ? rng % 251 : (i * 13 + s % 7) % 251);
        }
    }
    size_t dict_size = ZDICT_trainFromBuffer(dictionary, sizeof(dictionary), samples, sample_sizes, SAMPLE_COUNT);
    if (ZDICT_isError(dict_size) || ZSTD_getDictID_fromDict(dictionary, dict_size) == 0) return 0;
    ZSTD_CCtx *cctx = ZSTD_createCCtx();
    ZSTD_DCtx *dctx = ZSTD_createDCtx();
    int ok = 0;
    if (!cctx || !dctx) goto done;
    size_t n;
    n = ZSTD_compress_usingDict(cctx, compressed, sizeof(compressed), samples, SAMPLE_SIZE,
                               dictionary, dict_size, 3);
    if (ZSTD_isError(n) || ZSTD_getDictID_fromFrame(compressed, n) != ZSTD_getDictID_fromDict(dictionary, dict_size))
        goto done;
    if (!ZSTD_isError(ZSTD_decompress(decoded, sizeof(decoded), compressed, n))) goto done;
    size_t d;
    d = ZSTD_decompress_usingDict(dctx, decoded, sizeof(decoded), compressed, n, dictionary, dict_size);
    ok = d == SAMPLE_SIZE && memcmp(samples, decoded, d) == 0;
done:
    ZSTD_freeDCtx(dctx);
    ZSTD_freeCCtx(cctx);
    return ok;
}

int main(void)
{
    if (ZSTD_versionNumber() != ZSTD_VERSION_NUMBER || strcmp(ZSTD_versionString(), "1.6.0") != 0) return 1;
    for (size_t i = 0; i < sizeof(input); ++i) input[i] = (uint8_t)((i * 17 + i / 1024) % 251);
    if (!roundtrip()) return 2;
    if (!streaming()) return 3;
    if (!dictionary_test()) return 4;
    puts("PASS Zstandard 1.6.0 : compression, streaming multithread, dictionnaire et refus");
    return 0;
}
