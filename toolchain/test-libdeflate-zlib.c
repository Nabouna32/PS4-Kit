/* SPDX-License-Identifier: MIT */
#include <libdeflate.h>
#include <zlib.h>
#include <stdio.h>
#include <string.h>
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Échec interopération : %s\n", #expr); return 1; } } while (0)
int main(void)
{
    CHECK(strcmp(zlibVersion(), "1.4") == 0);
    unsigned char src[4096], dst[4096], encoded[8192];
    for (size_t i = 0; i < sizeof(src); ++i) src[i] = (unsigned char)((i % 23) * 7);
    struct libdeflate_compressor *c = libdeflate_alloc_compressor(6);
    struct libdeflate_decompressor *d = libdeflate_alloc_decompressor();
    CHECK(c && d);
    size_t n = libdeflate_zlib_compress(c, src, sizeof(src), encoded, sizeof(encoded)), written = 0;
    CHECK(n > 0);
    uLongf dstlen = sizeof(dst);
    CHECK(uncompress(dst, &dstlen, encoded, (uLong)n) == Z_OK);
    CHECK(dstlen == sizeof(src) && memcmp(src, dst, sizeof(src)) == 0);
    uLongf zlen = sizeof(encoded);
    CHECK(compress2(encoded, &zlen, src, sizeof(src), 6) == Z_OK);
    CHECK(libdeflate_zlib_decompress(d, encoded, (size_t)zlen, dst, sizeof(dst), &written) == LIBDEFLATE_SUCCESS);
    CHECK(written == sizeof(src) && memcmp(src, dst, sizeof(src)) == 0);
    CHECK(libdeflate_crc32(0, src, sizeof(src)) == crc32(0, src, sizeof(src)));
    CHECK(libdeflate_adler32(1, src, sizeof(src)) == adler32(1, src, sizeof(src)));
    libdeflate_free_compressor(c);
    libdeflate_free_decompressor(d);
    printf("zlib 1.4 : deux directions %zu / %lu, checksums exacts\n", n, zlen);
    return 0;
}
