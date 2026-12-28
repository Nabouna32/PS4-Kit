/* SPDX-License-Identifier: MIT */
#include <tiffio.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef TIFF_TEST_RICH
#include <libdeflate.h>
static unsigned compress_calls, decompress_calls;
#ifdef __cplusplus
extern "C" {
#endif
size_t __real_libdeflate_zlib_compress(struct libdeflate_compressor *, const void *, size_t, void *, size_t);
enum libdeflate_result __real_libdeflate_zlib_decompress(struct libdeflate_decompressor *, const void *, size_t, void *, size_t, size_t *);
size_t __wrap_libdeflate_zlib_compress(struct libdeflate_compressor *c, const void *in, size_t n, void *out, size_t cap)
{
    ++compress_calls;
    return __real_libdeflate_zlib_compress(c,in,n,out,cap);
}
enum libdeflate_result __wrap_libdeflate_zlib_decompress(struct libdeflate_decompressor *d, const void *in, size_t n, void *out, size_t cap, size_t *written)
{
    ++decompress_calls;
    return __real_libdeflate_zlib_decompress(d,in,n,out,cap,written);
}
#ifdef __cplusplus
}
#endif
#endif
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "TIFF ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
#define WIDTH 32
#define HEIGHT 24
#define CAPACITY (1024 * 1024)
typedef struct {
    uint8_t *bytes;
    size_t size, offset, capacity;
    unsigned closes;
} Memory;

static tmsize_t read_memory(thandle_t handle, void *data, tmsize_t count)
{
    Memory *m = (Memory *)handle;
    if (count < 0 || m->offset > m->size) return -1;
    size_t n = (size_t)count;
    if (n > m->size - m->offset) n = m->size - m->offset;
    memcpy(data, m->bytes + m->offset, n);
    m->offset += n;
    return (tmsize_t)n;
}
static tmsize_t write_memory(thandle_t handle, void *data, tmsize_t count)
{
    Memory *m = (Memory *)handle;
    if (count < 0 || m->offset > m->capacity || (size_t)count > m->capacity - m->offset) return -1;
    if (m->offset > m->size) memset(m->bytes + m->size, 0, m->offset - m->size);
    memcpy(m->bytes + m->offset, data, (size_t)count);
    m->offset += (size_t)count;
    if (m->offset > m->size) m->size = m->offset;
    return count;
}
static toff_t seek_memory(thandle_t handle, toff_t offset, int whence)
{
    Memory *m = (Memory *)handle;
    size_t origin;
    if (whence == SEEK_SET) {
        if (offset > m->capacity) return (toff_t)-1;
        m->offset = (size_t)offset;
        return m->offset;
    }
    if (whence == SEEK_CUR) origin = m->offset;
    else if (whence == SEEK_END) origin = m->size;
    else return (toff_t)-1;
    /* TIFF exprime les déplacements négatifs via toff_t non signé. */
    if (offset > INT64_MAX) {
        uint64_t magnitude = UINT64_MAX - offset + 1;
        if (magnitude > origin) return (toff_t)-1;
        m->offset = origin - (size_t)magnitude;
    } else {
        if (offset > m->capacity - origin) return (toff_t)-1;
        m->offset = origin + (size_t)offset;
    }
    return m->offset;
}
static int close_memory(thandle_t handle) { ((Memory *)handle)->closes++; return 0; }
static toff_t size_memory(thandle_t handle) { return ((Memory *)handle)->size; }
static int map_memory(thandle_t handle, void **base, toff_t *size)
{
    (void)handle; (void)base; (void)size;
    return 0;
}
static void unmap_memory(thandle_t handle, void *base, toff_t size)
{
    (void)handle; (void)base; (void)size;
}
static TIFF *open_memory(Memory *m, const char *mode)
{
    m->offset = 0;
    return TIFFClientOpen("kit-synthetic", mode, (thandle_t)m, read_memory, write_memory,
                          seek_memory, close_memory, size_memory, map_memory, unmap_memory);
}
static int roundtrip(uint16_t compression, int big, int bilevel, unsigned tolerance, int subcodec)
{
    Memory m = {0, 0, 0, CAPACITY, 0};
    m.bytes = (uint8_t *)calloc(1, m.capacity);
    CHECK(m.bytes);
    uint8_t source[WIDTH * HEIGHT * 3], restored[WIDTH * HEIGHT * 3];
    size_t size = bilevel ? WIDTH * HEIGHT / 8 : sizeof(source);
    if (bilevel) {
        for (size_t i = 0; i < size; ++i) source[i] = (i & 1) ? 0x55 : 0xaa;
    } else {
        for (unsigned i = 0; i < WIDTH * HEIGHT; ++i) {
            source[i*3] = (uint8_t)(32 + i % WIDTH * 4);
            source[i*3+1] = (uint8_t)(44 + i / WIDTH * 5);
            source[i*3+2] = (uint8_t)(64 + i % WIDTH * 3);
        }
    }
    TIFF *t = open_memory(&m, big ? "w8" : "w");
    CHECK(t);
    CHECK(TIFFSetField(t, TIFFTAG_IMAGEWIDTH, (uint32_t)WIDTH));
    CHECK(TIFFSetField(t, TIFFTAG_IMAGELENGTH, (uint32_t)HEIGHT));
    CHECK(TIFFSetField(t, TIFFTAG_SAMPLESPERPIXEL, bilevel ? 1 : 3));
    CHECK(TIFFSetField(t, TIFFTAG_BITSPERSAMPLE, bilevel ? 1 : 8));
    CHECK(TIFFSetField(t, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG));
    CHECK(TIFFSetField(t, TIFFTAG_PHOTOMETRIC, bilevel ? PHOTOMETRIC_MINISBLACK : PHOTOMETRIC_RGB));
    CHECK(TIFFSetField(t, TIFFTAG_ROWSPERSTRIP, (uint32_t)HEIGHT));
    CHECK(TIFFSetField(t, TIFFTAG_COMPRESSION, compression));
    CHECK(TIFFSetField(t, TIFFTAG_IMAGEDESCRIPTION, "PS4 Kit original synthetic"));
    if (compression == COMPRESSION_ADOBE_DEFLATE && subcodec >= 0)
        CHECK(TIFFSetField(t, TIFFTAG_DEFLATE_SUBCODEC, subcodec));
    if (compression == COMPRESSION_LERC) {
        CHECK(subcodec >= 0);
        CHECK(TIFFSetField(t, TIFFTAG_LERC_MAXZERROR, 0.0));
        CHECK(TIFFSetField(t, TIFFTAG_LERC_ADD_COMPRESSION, subcodec));
    }
    if (compression == COMPRESSION_JPEG) {
        CHECK(TIFFSetField(t, TIFFTAG_JPEGQUALITY, 100));
        CHECK(TIFFSetField(t, TIFFTAG_JPEGCOLORMODE, JPEGCOLORMODE_RGB));
    }
    if (compression == COMPRESSION_WEBP) {
        CHECK(TIFFSetField(t, TIFFTAG_WEBP_LOSSLESS, 1));
        CHECK(TIFFSetField(t, TIFFTAG_WEBP_LOSSLESS_EXACT, 1));
    }
    if (compression == COMPRESSION_PIXARLOG)
        CHECK(TIFFSetField(t, TIFFTAG_PIXARLOGDATAFMT, PIXARLOGDATAFMT_8BIT));
    CHECK(TIFFWriteEncodedStrip(t, 0, source, (tmsize_t)size) == (tmsize_t)size);
    TIFFClose(t);
    CHECK(m.closes == 1 && m.size > 0);
    t = open_memory(&m, "r");
    CHECK(t && TIFFIsBigTIFF(t) == big);
    uint32_t width = 0, height = 0;
    uint16_t codec = 0;
    char *description = NULL;
    CHECK(TIFFGetField(t, TIFFTAG_IMAGEWIDTH, &width) && width == WIDTH);
    CHECK(TIFFGetField(t, TIFFTAG_IMAGELENGTH, &height) && height == HEIGHT);
    CHECK(TIFFGetField(t, TIFFTAG_COMPRESSION, &codec) && codec == compression);
    CHECK(TIFFGetField(t, TIFFTAG_IMAGEDESCRIPTION, &description) && description && !strcmp(description, "PS4 Kit original synthetic"));
    if (compression == COMPRESSION_LERC) {
        int32_t recorded = -1;
        CHECK(TIFFGetField(t, TIFFTAG_LERC_ADD_COMPRESSION, &recorded) && recorded == subcodec);
    }
    if (compression == COMPRESSION_ADOBE_DEFLATE && subcodec >= 0)
        CHECK(TIFFSetField(t, TIFFTAG_DEFLATE_SUBCODEC, subcodec));
    if (compression == COMPRESSION_JPEG)
        CHECK(TIFFSetField(t, TIFFTAG_JPEGCOLORMODE, JPEGCOLORMODE_RGB));
    if (compression == COMPRESSION_PIXARLOG)
        CHECK(TIFFSetField(t, TIFFTAG_PIXARLOGDATAFMT, PIXARLOGDATAFMT_8BIT));
    CHECK(TIFFReadEncodedStrip(t, 0, restored, (tmsize_t)size) == (tmsize_t)size);
    TIFFClose(t);
    CHECK(m.closes == 2);
    for (size_t i = 0; i < size; ++i) CHECK((unsigned)abs((int)source[i] - (int)restored[i]) <= tolerance);
    printf("TIFF codec %u%s : %lu bytes, pixels tolérance %u\n", (unsigned)compression, big ? " BigTIFF" : "", (unsigned long)m.size, tolerance);
    free(m.bytes);
    return 0;
}
static int jpeg12(void)
{
    Memory m = {0, 0, 0, CAPACITY, 0};
    m.bytes = (uint8_t *)calloc(1, m.capacity);
    CHECK(m.bytes);
    uint8_t packed[WIDTH * HEIGHT * 3 / 2], restored[WIDTH * HEIGHT * 3 / 2];
    uint16_t source[WIDTH * HEIGHT];
    for (unsigned i = 0; i < WIDTH * HEIGHT; ++i)
        source[i] = (uint16_t)(400 + i % WIDTH * 50 + i / WIDTH * 10);
    for (size_t i = 0; i < WIDTH * HEIGHT / 2; ++i) {
        packed[i*3] = (uint8_t)(source[i*2] >> 4);
        packed[i*3+1] = (uint8_t)((source[i*2] << 4) | (source[i*2+1] >> 8));
        packed[i*3+2] = (uint8_t)source[i*2+1];
    }
    TIFF *t = open_memory(&m, "w");
    CHECK(t);
    CHECK(TIFFSetField(t, TIFFTAG_IMAGEWIDTH, (uint32_t)WIDTH));
    CHECK(TIFFSetField(t, TIFFTAG_IMAGELENGTH, (uint32_t)HEIGHT));
    CHECK(TIFFSetField(t, TIFFTAG_SAMPLESPERPIXEL, 1));
    CHECK(TIFFSetField(t, TIFFTAG_BITSPERSAMPLE, 12));
    CHECK(TIFFSetField(t, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG));
    CHECK(TIFFSetField(t, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK));
    CHECK(TIFFSetField(t, TIFFTAG_ROWSPERSTRIP, (uint32_t)HEIGHT));
    CHECK(TIFFSetField(t, TIFFTAG_COMPRESSION, COMPRESSION_JPEG));
    CHECK(TIFFSetField(t, TIFFTAG_JPEGQUALITY, 100));
    CHECK(TIFFScanlineSize(t) == WIDTH * 3 / 2);
    CHECK(TIFFWriteEncodedStrip(t, 0, packed, sizeof(packed)) == (tmsize_t)sizeof(packed));
    TIFFClose(t);
    t = open_memory(&m, "r");
    CHECK(t);
    uint16_t bits = 0;
    CHECK(TIFFGetField(t, TIFFTAG_BITSPERSAMPLE, &bits) && bits == 12);
    CHECK(TIFFReadEncodedStrip(t, 0, restored, sizeof(restored)) == (tmsize_t)sizeof(restored));
    TIFFClose(t);
    CHECK(m.closes == 2);
    for (size_t i = 0; i < WIDTH * HEIGHT / 2; ++i) {
        unsigned a = ((unsigned)restored[i*3] << 4) | (restored[i*3+1] >> 4);
        unsigned b = ((unsigned)(restored[i*3+1] & 15) << 8) | restored[i*3+2];
        CHECK(abs((int)a - (int)source[i*2]) <= 4);
        CHECK(abs((int)b - (int)source[i*2+1]) <= 4);
    }
    printf("TIFF JPEG 12 bits : %lu octets, tolérance 4\n", (unsigned long)m.size);
    free(m.bytes);
    return 0;
}
#ifdef TIFF_TEST_RICH
static int lerc_float(void)
{
    Memory m = {0, 0, 0, CAPACITY, 0};
    m.bytes = (uint8_t *)calloc(1, m.capacity);
    CHECK(m.bytes);
    float source[WIDTH * HEIGHT], restored[WIDTH * HEIGHT];
    for (unsigned i = 0; i < WIDTH * HEIGHT; ++i)
        source[i] = (float)(i % WIDTH)/11.0f + (float)(i / WIDTH)/7.0f;
    TIFF *t = open_memory(&m, "w");
    CHECK(t);
    CHECK(TIFFSetField(t, TIFFTAG_IMAGEWIDTH, (uint32_t)WIDTH));
    CHECK(TIFFSetField(t, TIFFTAG_IMAGELENGTH, (uint32_t)HEIGHT));
    CHECK(TIFFSetField(t, TIFFTAG_SAMPLESPERPIXEL, 1));
    CHECK(TIFFSetField(t, TIFFTAG_BITSPERSAMPLE, 32));
    CHECK(TIFFSetField(t, TIFFTAG_SAMPLEFORMAT, SAMPLEFORMAT_IEEEFP));
    CHECK(TIFFSetField(t, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG));
    CHECK(TIFFSetField(t, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISBLACK));
    CHECK(TIFFSetField(t, TIFFTAG_ROWSPERSTRIP, (uint32_t)HEIGHT));
    CHECK(TIFFSetField(t, TIFFTAG_COMPRESSION, COMPRESSION_LERC));
    CHECK(TIFFSetField(t, TIFFTAG_LERC_MAXZERROR, 0.01));
    CHECK(TIFFSetField(t, TIFFTAG_LERC_ADD_COMPRESSION, LERC_ADD_COMPRESSION_ZSTD));
    CHECK(TIFFWriteEncodedStrip(t, 0, source, sizeof(source)) == (tmsize_t)sizeof(source));
    TIFFClose(t);
    t = open_memory(&m, "r");
    CHECK(t);
    uint16_t format = 0;
    CHECK(TIFFGetField(t, TIFFTAG_SAMPLEFORMAT, &format) && format == SAMPLEFORMAT_IEEEFP);
    CHECK(TIFFReadEncodedStrip(t, 0, restored, sizeof(restored)) == (tmsize_t)sizeof(restored));
    TIFFClose(t);
    CHECK(m.closes == 2);
    double maxerror = 0;
    for (unsigned i = 0; i < WIDTH * HEIGHT; ++i) {
        double error = fabs((double)source[i] - restored[i]);
        CHECK(error <= 0.01);
        if (error > maxerror) maxerror = error;
    }
    printf("TIFF LERC flottants : %lu octets, erreur max %.6f\n", (unsigned long)m.size, maxerror);
    free(m.bytes);
    return 0;
}
#endif
int main(void)
{
    CHECK(TIFFLIB_MAJOR_VERSION == 4 && TIFFLIB_MINOR_VERSION == 7 && TIFFLIB_MICRO_VERSION == 2);
    const uint16_t codecs[] = {COMPRESSION_NONE, COMPRESSION_PACKBITS, COMPRESSION_LZW,
        COMPRESSION_ADOBE_DEFLATE, COMPRESSION_LZMA, COMPRESSION_ZSTD, COMPRESSION_WEBP, COMPRESSION_JPEG,
        COMPRESSION_CCITTFAX3, COMPRESSION_CCITTFAX4, COMPRESSION_PIXARLOG};
    for (unsigned i = 0; i < sizeof(codecs) / sizeof(codecs[0]); ++i) CHECK(TIFFIsCODECConfigured(codecs[i]));
    CHECK(!TIFFIsCODECConfigured(COMPRESSION_JBIG));
#ifdef TIFF_TEST_RICH
    CHECK(TIFFIsCODECConfigured(COMPRESSION_LERC));
#else
    CHECK(!TIFFIsCODECConfigured(COMPRESSION_LERC));
#endif
    for (unsigned i = 0; i < 7; ++i) CHECK(roundtrip(codecs[i], 0, 0, 0, -1) == 0);
    CHECK(roundtrip(COMPRESSION_JPEG, 0, 0, 4, -1) == 0);
    CHECK(jpeg12() == 0);
    CHECK(roundtrip(COMPRESSION_CCITTFAX3, 0, 1, 0, -1) == 0);
    CHECK(roundtrip(COMPRESSION_CCITTFAX4, 0, 1, 0, -1) == 0);
    CHECK(roundtrip(COMPRESSION_PIXARLOG, 0, 0, 3, -1) == 0);
    CHECK(roundtrip(COMPRESSION_NONE, 1, 0, 0, -1) == 0);
#ifdef TIFF_TEST_RICH
    CHECK(roundtrip(COMPRESSION_LERC, 0, 0, 0, LERC_ADD_COMPRESSION_NONE) == 0);
    CHECK(roundtrip(COMPRESSION_LERC, 0, 0, 0, LERC_ADD_COMPRESSION_DEFLATE) == 0);
    CHECK(roundtrip(COMPRESSION_LERC, 0, 0, 0, LERC_ADD_COMPRESSION_ZSTD) == 0);
    CHECK(lerc_float() == 0);
    compress_calls = decompress_calls = 0;
    CHECK(roundtrip(COMPRESSION_ADOBE_DEFLATE, 0, 0, 0, DEFLATE_SUBCODEC_ZLIB) == 0);
    CHECK(compress_calls == 0 && decompress_calls == 0);
    CHECK(roundtrip(COMPRESSION_ADOBE_DEFLATE, 0, 0, 0, DEFLATE_SUBCODEC_LIBDEFLATE) == 0);
    CHECK(compress_calls > 0 && decompress_calls > 0);
    printf("TIFF backend libdeflate : compression %u, décompression %u appels\n", compress_calls, decompress_calls);
#endif
    puts("TIFF mémoire, codecs et BigTIFF : PASS");
    return 0;
}
