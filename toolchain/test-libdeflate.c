/* SPDX-License-Identifier: MIT */
#include <libdeflate.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Échec libdeflate : %s\n", #expr); return 1; } } while (0)
typedef size_t (*compress_fn)(struct libdeflate_compressor *, const void *, size_t, void *, size_t);
typedef size_t (*bound_fn)(struct libdeflate_compressor *, size_t);
typedef enum libdeflate_result (*decompress_fn)(struct libdeflate_decompressor *, const void *, size_t, void *, size_t, size_t *);

int main(void)
{
    CHECK(strcmp(LIBDEFLATE_VERSION_STRING, "1.27") == 0);
    static const char digits[] = "123456789";
    CHECK(libdeflate_crc32(0, digits, 9) == UINT32_C(0xcbf43926));
    CHECK(libdeflate_adler32(1, digits, 9) == UINT32_C(0x091e01de));
    unsigned char src[4096], dst[4096], encoded[8192];
    for (size_t i = 0; i < sizeof(src); ++i)
        src[i] = (unsigned char)((i / 64 + 3 * (i % 19)) & 255);
    const compress_fn compress[] = {
        libdeflate_deflate_compress, libdeflate_zlib_compress, libdeflate_gzip_compress
    };
    const bound_fn bound[] = {
        libdeflate_deflate_compress_bound, libdeflate_zlib_compress_bound,
        libdeflate_gzip_compress_bound
    };
    const decompress_fn decompress[] = {
        libdeflate_deflate_decompress, libdeflate_zlib_decompress, libdeflate_gzip_decompress
    };
    const int levels[] = {0, 1, 6, 12};
    struct libdeflate_decompressor *d = libdeflate_alloc_decompressor();
    CHECK(d != NULL);
    for (unsigned l = 0; l < sizeof(levels)/sizeof(levels[0]); ++l) {
        struct libdeflate_compressor *c = libdeflate_alloc_compressor(levels[l]);
        CHECK(c != NULL);
        for (unsigned f = 0; f < 3; ++f) {
            CHECK(bound[f](c, sizeof(src)) <= sizeof(encoded));
            size_t n = compress[f](c, src, sizeof(src), encoded, sizeof(encoded)), written = 0;
            CHECK(n > 0);
            CHECK(decompress[f](d, encoded, n, dst, sizeof(dst), &written) == LIBDEFLATE_SUCCESS);
            CHECK(written == sizeof(src) && memcmp(src, dst, sizeof(src)) == 0);
            printf("format=%u level=%d: %zu / %zu\n", f, levels[l], n, written);
        }
        libdeflate_free_compressor(c);
    }
    libdeflate_free_decompressor(d);
    return 0;
}
