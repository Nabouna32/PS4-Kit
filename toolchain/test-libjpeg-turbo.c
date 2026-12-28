/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>
#include <turbojpeg.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "JPEG ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
#define WIDTH 24
#define HEIGHT 16
#define N (WIDTH * HEIGHT)
#if !defined(PS4KIT_TURBO_ONLY)
static int classic(int arithmetic)
{
    struct jpeg_compress_struct c;
    struct jpeg_decompress_struct d;
    struct jpeg_error_mgr ce, de;
    unsigned char source[N], restored[N], *encoded = NULL;
    unsigned long bytes = 0;
    for (unsigned i = 0; i < N; ++i) source[i] = (unsigned char)(32 + i % WIDTH * 7);
    c.err = jpeg_std_error(&ce);
    jpeg_create_compress(&c);
    jpeg_mem_dest(&c, &encoded, &bytes);
    c.image_width = WIDTH; c.image_height = HEIGHT; c.input_components = 1; c.in_color_space = JCS_GRAYSCALE;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, 100, TRUE);
    c.arith_code = arithmetic ? TRUE : FALSE;
    jpeg_start_compress(&c, TRUE);
    while (c.next_scanline < c.image_height) {
        JSAMPROW row = source + c.next_scanline * WIDTH;
        CHECK(jpeg_write_scanlines(&c, &row, 1) == 1);
    }
    jpeg_finish_compress(&c);
    jpeg_destroy_compress(&c);
    CHECK(encoded && bytes > 0);
    d.err = jpeg_std_error(&de);
    jpeg_create_decompress(&d);
    jpeg_mem_src(&d, encoded, bytes);
    CHECK(jpeg_read_header(&d, TRUE) == JPEG_HEADER_OK);
    CHECK(d.image_width == WIDTH && d.image_height == HEIGHT && d.arith_code == (arithmetic ? TRUE : FALSE));
    d.out_color_space = JCS_GRAYSCALE;
    CHECK(jpeg_start_decompress(&d));
    CHECK(d.output_width == WIDTH && d.output_height == HEIGHT && d.output_components == 1);
    while (d.output_scanline < d.output_height) {
        JSAMPROW row = restored + d.output_scanline * WIDTH;
        CHECK(jpeg_read_scanlines(&d, &row, 1) == 1);
    }
    CHECK(jpeg_finish_decompress(&d));
    jpeg_destroy_decompress(&d);
    free(encoded);
    for (unsigned i = 0; i < N; ++i) CHECK(abs((int)source[i] - (int)restored[i]) <= 2);
    return 0;
}
#endif
#if !defined(PS4KIT_JPEG_ONLY)
static int lossless(int precision)
{
    unsigned char source8[N], out8[N], *encoded = NULL;
    short source12[N], out12[N];
    unsigned short source16[N], out16[N];
    for (unsigned i = 0; i < N; ++i) {
        source8[i] = (unsigned char)((i * 13 + 19) & 255);
        source12[i] = (short)((i * 37 + 91) & 4095);
        source16[i] = (unsigned short)((i * 193 + 614) & 65535);
    }
    size_t bytes = 0;
    tjhandle c = tj3Init(TJINIT_COMPRESS), d = tj3Init(TJINIT_DECOMPRESS);
    CHECK(c && d);
    CHECK(tj3Set(c, TJPARAM_LOSSLESS, 1) == 0);
    CHECK(tj3Set(c, TJPARAM_PRECISION, precision) == 0);
    int rc;
    if (precision == 8) rc = tj3Compress8(c, source8, WIDTH, 0, HEIGHT, TJPF_GRAY, &encoded, &bytes);
    else if (precision == 12) rc = tj3Compress12(c, source12, WIDTH, 0, HEIGHT, TJPF_GRAY, &encoded, &bytes);
    else rc = tj3Compress16(c, source16, WIDTH, 0, HEIGHT, TJPF_GRAY, &encoded, &bytes);
    CHECK(rc == 0 && encoded && bytes > 0);
    CHECK(tj3DecompressHeader(d, encoded, bytes) == 0);
    CHECK(tj3Get(d, TJPARAM_JPEGWIDTH) == WIDTH && tj3Get(d, TJPARAM_JPEGHEIGHT) == HEIGHT);
    CHECK(tj3Get(d, TJPARAM_PRECISION) == precision && tj3Get(d, TJPARAM_LOSSLESS) == 1);
    if (precision == 8) {
        CHECK(tj3Decompress8(d, encoded, bytes, out8, 0, TJPF_GRAY) == 0);
        CHECK(memcmp(source8, out8, sizeof(source8)) == 0);
    } else if (precision == 12) {
        CHECK(tj3Decompress12(d, encoded, bytes, out12, 0, TJPF_GRAY) == 0);
        CHECK(memcmp(source12, out12, sizeof(source12)) == 0);
    } else {
        CHECK(tj3Decompress16(d, encoded, bytes, out16, 0, TJPF_GRAY) == 0);
        CHECK(memcmp(source16, out16, sizeof(source16)) == 0);
    }
    tj3Free(encoded);
    tj3Destroy(c); tj3Destroy(d);
    printf("TurboJPEG sans perte %d bits : %lu octets, pixels exacts\n", precision, (unsigned long)bytes);
    return 0;
}
static int lossy_color(void)
{
    unsigned char source[N * 3], restored[N * 3], *encoded = NULL;
    for (unsigned i = 0; i < N; ++i) {
        source[3 * i] = (unsigned char)(35 + i % WIDTH * 7);
        source[3 * i + 1] = (unsigned char)(42 + i / WIDTH * 9);
        source[3 * i + 2] = (unsigned char)(60 + i % WIDTH * 3);
    }
    tjhandle c = tj3Init(TJINIT_COMPRESS), d = tj3Init(TJINIT_DECOMPRESS);
    CHECK(c && d);
    CHECK(tj3Set(c, TJPARAM_QUALITY, 100) == 0);
    CHECK(tj3Set(c, TJPARAM_SUBSAMP, TJSAMP_444) == 0);
    size_t bytes = 0;
    CHECK(tj3Compress8(c, source, WIDTH, 0, HEIGHT, TJPF_RGB, &encoded, &bytes) == 0);
    CHECK(tj3DecompressHeader(d, encoded, bytes) == 0);
    CHECK(tj3Get(d, TJPARAM_JPEGWIDTH) == WIDTH && tj3Get(d, TJPARAM_JPEGHEIGHT) == HEIGHT);
    CHECK(tj3Get(d, TJPARAM_PRECISION) == 8 && tj3Get(d, TJPARAM_LOSSLESS) == 0);
    CHECK(tj3Decompress8(d, encoded, bytes, restored, 0, TJPF_RGB) == 0);
    for (unsigned i = 0; i < N * 3; ++i) CHECK(abs((int)source[i] - (int)restored[i]) <= 5);
    tj3Free(encoded);
    tj3Destroy(c); tj3Destroy(d);
    return 0;
}
static int png(const char *path)
{
    unsigned char source[N * 3];
    for (unsigned i = 0; i < N; ++i) {
        source[3 * i] = (unsigned char)(i % WIDTH * 9);
        source[3 * i + 1] = (unsigned char)(i / WIDTH * 13);
        source[3 * i + 2] = (unsigned char)(i & 255);
    }
    tjhandle write = tj3Init(TJINIT_DECOMPRESS), read = tj3Init(TJINIT_COMPRESS);
    CHECK(write && read);
    CHECK(tj3SaveImage8(write, path, source, WIDTH, 0, HEIGHT, TJPF_RGB) == 0);
    int width = 0, height = 0, format = TJPF_RGB;
    unsigned char *restored = tj3LoadImage8(read, path, &width, 1, &height, &format);
    CHECK(restored && width == WIDTH && height == HEIGHT && format == TJPF_RGB);
    CHECK(memcmp(source, restored, sizeof(source)) == 0);
    tj3Free(restored);
    tj3Destroy(write); tj3Destroy(read);
    return 0;
}
#endif
int main(int argc, char **argv)
{
    CHECK(argc == 2);
    (void)argv;
    CHECK(JPEG_LIB_VERSION == 62);
    CHECK(TURBOJPEG_VERSION_NUMBER == 3002000 && LIBJPEG_TURBO_VERSION_NUMBER == 3002002);
#if !defined(PS4KIT_TURBO_ONLY)
    CHECK(classic(0) == 0 && classic(1) == 0);
#endif
#if !defined(PS4KIT_JPEG_ONLY)
    CHECK(lossy_color() == 0);
    CHECK(lossless(8) == 0 && lossless(12) == 0 && lossless(16) == 0);
    CHECK(png(argv[1]) == 0);
#endif
    puts("Profil JPEG/TurboJPEG : PASS");
    return 0;
}
