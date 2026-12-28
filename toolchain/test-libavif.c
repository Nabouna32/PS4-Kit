/* SPDX-License-Identifier: MIT */
#include <avif/avif.h>
#ifdef __cplusplus
#include <avif/avif_cxx.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "AVIF: %s (%d)\n", #expr, __LINE__); exit(1); } } while (0)
#define WIDTH 32u
#define HEIGHT 24u
static const uint8_t xmp[] = "<x:xmpmeta xmlns:x='adobe:ns:meta/'>PS4 Kit original</x:xmpmeta>";
static const uint8_t exif[] = { 'I', 'I', 42, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

static uint16_t sample(unsigned plane, unsigned x, unsigned y, unsigned depth)
{
    return (uint16_t)((x * 13 + y * 7 + (plane + 1) * 29 + depth * 3) & ((1u << depth) - 1));
}
static uint16_t read_sample(const uint8_t *row, unsigned x, unsigned depth)
{
    if (depth == 8) return row[x];
    uint16_t value;
    memcpy(&value, row + x * 2, sizeof(value));
    return value;
}
#ifndef PS4KIT_AVIF_DECODE
static void write_sample(uint8_t *row, unsigned x, unsigned depth, uint16_t value)
{
    if (depth == 8) row[x] = (uint8_t)value;
    else memcpy(row + x * 2, &value, sizeof(value));
}
#endif
static void check_planes(const avifImage *image, unsigned depth)
{
    CHECK(image->width == WIDTH && image->height == HEIGHT && image->depth == depth);
    CHECK(image->yuvFormat == AVIF_PIXEL_FORMAT_YUV444 && image->yuvRange == AVIF_RANGE_FULL);
    CHECK(image->matrixCoefficients == AVIF_MATRIX_COEFFICIENTS_IDENTITY);
    for (unsigned p = 0; p < 4; ++p) {
        const uint8_t *data = p == 3 ? image->alphaPlane : image->yuvPlanes[p];
        const uint32_t stride = p == 3 ? image->alphaRowBytes : image->yuvRowBytes[p];
        CHECK(data && stride >= WIDTH * (depth == 8 ? 1u : 2u));
        for (unsigned y = 0; y < HEIGHT; ++y)
            for (unsigned x = 0; x < WIDTH; ++x)
                CHECK(read_sample(data + y * stride, x, depth) == sample(p, x, y, depth));
    }
}
static void check_image(avifImage *image, unsigned depth)
{
    check_planes(image, depth);
    CHECK(image->xmp.size == sizeof(xmp) - 1 && memcmp(image->xmp.data, xmp, sizeof(xmp) - 1) == 0);
    CHECK(image->exif.size == sizeof(exif) && memcmp(image->exif.data, exif, sizeof(exif)) == 0);
    avifRGBImage rgb;
    avifRGBImageSetDefaults(&rgb, image);
    rgb.format = AVIF_RGB_FORMAT_RGBA;
    rgb.avoidLibYUV = AVIF_TRUE;
    rgb.maxThreads = 2;
    CHECK(avifRGBImageAllocatePixels(&rgb) == AVIF_RESULT_OK);
    CHECK(avifImageYUVToRGB(image, &rgb) == AVIF_RESULT_OK);
    const unsigned plane_for_channel[] = { 2, 0, 1, 3 };
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x)
            for (unsigned channel = 0; channel < 4; ++channel)
                CHECK(read_sample(rgb.pixels + y * rgb.rowBytes, 4 * x + channel, depth) ==
                      sample(plane_for_channel[channel], x, y, depth));
    avifImage *roundtrip = avifImageCreate(WIDTH, HEIGHT, depth, AVIF_PIXEL_FORMAT_YUV444);
    CHECK(roundtrip);
    roundtrip->matrixCoefficients = AVIF_MATRIX_COEFFICIENTS_IDENTITY;
    roundtrip->yuvRange = AVIF_RANGE_FULL;
    CHECK(avifImageRGBToYUV(roundtrip, &rgb) == AVIF_RESULT_OK);
    check_planes(roundtrip, depth);
    avifImageDestroy(roundtrip);
    avifRGBImageFreePixels(&rgb);
}

static void test_depth(const char *dir, unsigned depth)
{
    char path[2048];
    const int length = snprintf(path, sizeof(path), "%s/original-%u.avif", dir, depth);
    CHECK(length > 0 && (size_t)length < sizeof(path));
    avifDecoder *decoder = avifDecoderCreate();
    avifImage *decoded = avifImageCreateEmpty();
    CHECK(decoder && decoded);
    decoder->codecChoice = AVIF_CODEC_CHOICE_DAV1D;
    decoder->maxThreads = 2;
#ifndef PS4KIT_AVIF_DECODE
    avifImage *input = avifImageCreate(WIDTH, HEIGHT, depth, AVIF_PIXEL_FORMAT_YUV444);
    avifEncoder *encoder = avifEncoderCreate();
    avifRWData encoded = AVIF_DATA_EMPTY;
    CHECK(input && encoder);
    input->matrixCoefficients = AVIF_MATRIX_COEFFICIENTS_IDENTITY;
    input->colorPrimaries = AVIF_COLOR_PRIMARIES_BT709;
    input->transferCharacteristics = AVIF_TRANSFER_CHARACTERISTICS_SRGB;
    input->yuvRange = AVIF_RANGE_FULL;
    CHECK(avifImageAllocatePlanes(input, AVIF_PLANES_ALL) == AVIF_RESULT_OK);
    for (unsigned p = 0; p < 4; ++p) {
        uint8_t *data = p == 3 ? input->alphaPlane : input->yuvPlanes[p];
        uint32_t stride = p == 3 ? input->alphaRowBytes : input->yuvRowBytes[p];
        for (unsigned y = 0; y < HEIGHT; ++y)
            for (unsigned x = 0; x < WIDTH; ++x)
                write_sample(data + y * stride, x, depth, sample(p, x, y, depth));
    }
    CHECK(avifImageSetMetadataXMP(input, xmp, sizeof(xmp) - 1) == AVIF_RESULT_OK);
    CHECK(avifImageSetMetadataExif(input, exif, sizeof(exif)) == AVIF_RESULT_OK);
    encoder->codecChoice = AVIF_CODEC_CHOICE_AOM;
    encoder->maxThreads = 2;
    encoder->speed = 8;
    encoder->quality = AVIF_QUALITY_LOSSLESS;
    encoder->qualityAlpha = AVIF_QUALITY_LOSSLESS;
    const avifResult result = avifEncoderWrite(encoder, input, &encoded);
    if (result != AVIF_RESULT_OK) fprintf(stderr, "%s: %s\n", avifResultToString(result), encoder->diag.error);
    CHECK(result == AVIF_RESULT_OK && encoded.size > 0);
    CHECK(avifDecoderReadMemory(decoder, decoded, encoded.data, encoded.size) == AVIF_RESULT_OK);
    FILE *file = fopen(path, "wb");
    CHECK(file && fwrite(encoded.data, 1, encoded.size, file) == encoded.size && fclose(file) == 0);
    printf("AVIF %u bits : %zu octets originaux\n", depth, encoded.size);
    avifRWDataFree(&encoded);
    avifEncoderDestroy(encoder);
    avifImageDestroy(input);
#else
    CHECK(avifDecoderReadFile(decoder, decoded, path) == AVIF_RESULT_OK);
#endif
    check_image(decoded, depth);
    printf("AVIF %u bits : YUV444, RGBA, alpha, Exif, XMP exacts\n", depth);
    avifImageDestroy(decoded);
    avifDecoderDestroy(decoder);
}
static uint8_t gray(unsigned x, unsigned y)
{
    return (uint8_t)(16 + (x * 5 + y * 3) % 220);
}
static void test_420(const char *dir)
{
    char path[2048];
    const int length = snprintf(path, sizeof(path), "%s/original-420.avif", dir);
    CHECK(length > 0 && (size_t)length < sizeof(path));
    avifDecoder *decoder = avifDecoderCreate();
    avifImage *decoded = avifImageCreateEmpty();
    CHECK(decoder && decoded);
    decoder->codecChoice = AVIF_CODEC_CHOICE_DAV1D;
    decoder->maxThreads = 2;
#ifndef PS4KIT_AVIF_DECODE
    avifImage *input = avifImageCreate(WIDTH, HEIGHT, 8, AVIF_PIXEL_FORMAT_YUV420);
    avifEncoder *encoder = avifEncoderCreate();
    avifRWData encoded = AVIF_DATA_EMPTY;
    CHECK(input && encoder);
    input->matrixCoefficients = AVIF_MATRIX_COEFFICIENTS_BT601;
    input->yuvRange = AVIF_RANGE_FULL;
    CHECK(avifImageAllocatePlanes(input, AVIF_PLANES_YUV) == AVIF_RESULT_OK);
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x)
            input->yuvPlanes[0][y * input->yuvRowBytes[0] + x] = gray(x, y);
    for (unsigned p = 1; p < 3; ++p)
        for (unsigned y = 0; y < HEIGHT / 2; ++y)
            memset(input->yuvPlanes[p] + y * input->yuvRowBytes[p], 128, WIDTH / 2);
    encoder->codecChoice = AVIF_CODEC_CHOICE_AOM;
    encoder->maxThreads = 2;
    encoder->speed = 8;
    encoder->quality = AVIF_QUALITY_LOSSLESS;
    CHECK(avifEncoderWrite(encoder, input, &encoded) == AVIF_RESULT_OK);
    CHECK(avifDecoderReadMemory(decoder, decoded, encoded.data, encoded.size) == AVIF_RESULT_OK);
    FILE *file = fopen(path, "wb");
    CHECK(file && fwrite(encoded.data, 1, encoded.size, file) == encoded.size && fclose(file) == 0);
    printf("AVIF YUV420 : %zu octets originaux\n", encoded.size);
    avifRWDataFree(&encoded);
    avifEncoderDestroy(encoder);
    avifImageDestroy(input);
#else
    CHECK(avifDecoderReadFile(decoder, decoded, path) == AVIF_RESULT_OK);
    avifEncoder *encoder = avifEncoderCreate();
    avifRWData denied = AVIF_DATA_EMPTY;
    CHECK(encoder);
    encoder->codecChoice = AVIF_CODEC_CHOICE_AUTO;
    CHECK(avifEncoderWrite(encoder, decoded, &denied) == AVIF_RESULT_NO_CODEC_AVAILABLE);
    CHECK(denied.size == 0);
    avifRWDataFree(&denied);
    avifEncoderDestroy(encoder);
#endif
    CHECK(decoded->width == WIDTH && decoded->height == HEIGHT && decoded->depth == 8);
    CHECK(decoded->yuvFormat == AVIF_PIXEL_FORMAT_YUV420 && !decoded->alphaPlane);
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x)
            CHECK(decoded->yuvPlanes[0][y * decoded->yuvRowBytes[0] + x] == gray(x, y));
    for (unsigned p = 1; p < 3; ++p)
        for (unsigned y = 0; y < HEIGHT / 2; ++y)
            for (unsigned x = 0; x < WIDTH / 2; ++x)
                CHECK(decoded->yuvPlanes[p][y * decoded->yuvRowBytes[p] + x] == 128);
    avifRGBImage rgb;
    avifRGBImageSetDefaults(&rgb, decoded);
    rgb.format = AVIF_RGB_FORMAT_RGB;
    rgb.avoidLibYUV = AVIF_TRUE;
    CHECK(avifRGBImageAllocatePixels(&rgb) == AVIF_RESULT_OK);
    CHECK(avifImageYUVToRGB(decoded, &rgb) == AVIF_RESULT_OK);
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x)
            for (unsigned c = 0; c < 3; ++c)
                CHECK(abs((int)rgb.pixels[y * rgb.rowBytes + 3 * x + c] - gray(x, y)) <= 1);
    avifRGBImageFreePixels(&rgb);
    avifImageDestroy(decoded);
    avifDecoderDestroy(decoder);
    puts("AVIF YUV420 : plans exacts, conversion RGB écart <= 1");
}
int main(int argc, char **argv)
{
    CHECK(argc == 2 && strcmp(avifVersion(), "1.4.2") == 0);
    CHECK(avifCodecName(AVIF_CODEC_CHOICE_DAV1D, AVIF_CODEC_FLAG_CAN_DECODE));
    CHECK(!avifCodecName(AVIF_CODEC_CHOICE_AOM, AVIF_CODEC_FLAG_CAN_DECODE));
#ifdef PS4KIT_AVIF_DECODE
    CHECK(!avifCodecName(AVIF_CODEC_CHOICE_AOM, AVIF_CODEC_FLAG_CAN_ENCODE));
#else
    CHECK(avifCodecName(AVIF_CODEC_CHOICE_AOM, AVIF_CODEC_FLAG_CAN_ENCODE));
#endif
    for (unsigned depth = 8; depth <= 12; depth += 2) test_depth(argv[1], depth);
    test_420(argv[1]);
    /* Un en-tête ordinaire invalide doit échouer sans produire d'image. */
    const uint8_t invalid[] = { 0, 0, 0, 8, 'n', 'o', 'p', 'e' };
    avifDecoder *decoder = avifDecoderCreate();
    avifImage *image = avifImageCreateEmpty();
    CHECK(decoder && image);
    CHECK(avifDecoderReadMemory(decoder, image, invalid, sizeof(invalid)) != AVIF_RESULT_OK);
    avifDecoderDestroy(decoder);
    avifImageDestroy(image);
    puts("libavif original : PASS");
    return 0;
}
