/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(PS4KIT_WEBP_SHARPYUV_ONLY)
#include <webp/decode.h>
#endif
#if !defined(PS4KIT_WEBP_DECODER_ONLY) && !defined(PS4KIT_WEBP_SHARPYUV_ONLY)
#include <webp/encode.h>
#include <webp/demux.h>
#include <webp/mux.h>
#endif
#if !defined(PS4KIT_WEBP_DECODER_ONLY)
#include <sharpyuv/sharpyuv.h>
#include <sharpyuv/sharpyuv_csp.h>
#endif

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "WebP ligne %d : %s\n", __LINE__, #expr); return 1; } } while (0)
#define WIDTH 32
#define HEIGHT 24
#define N (WIDTH * HEIGHT * 4)

#if !defined(PS4KIT_WEBP_SHARPYUV_ONLY)
/* Mire originale 2x2 : WebPEncodeLosslessRGBA(pixels,2,2,8).
 * SHA256 du bitstream 22d551634b18aa9c6ff2b19e2e8a586054988b622efa115fc8a7068f8d8da74c. */
static const uint8_t fixture_pixels[] = {
    255,0,0,255,0,255,0,255,0,0,255,255,20,40,60,128
};
static const uint8_t fixture_webp[] = {
    0x52,0x49,0x46,0x46,0x36,0x00,0x00,0x00,0x57,0x45,0x42,0x50,0x56,0x50,0x38,0x4c,
    0x2a,0x00,0x00,0x00,0x2f,0x01,0x40,0x00,0x10,0x1f,0x20,0x10,0x20,0xb8,0xf1,0x3f,
    0x68,0x43,0x20,0x90,0x24,0xb1,0x3f,0xea,0x02,0x01,0x82,0x2f,0xff,0x5b,0x04,0x04,
    0x45,0xd7,0x2d,0x17,0xf8,0xc9,0x51,0x85,0x1b,0x30,0x44,0xf4,0x3f,0x04
};
static int decode_fixture(void)
{
    int width = 0, height = 0;
    CHECK(WebPGetDecoderVersion() == 0x010600);
    CHECK(WebPGetInfo(fixture_webp, sizeof(fixture_webp), &width, &height));
    CHECK(width == 2 && height == 2);
    uint8_t *pixels = WebPDecodeRGBA(fixture_webp, sizeof(fixture_webp), &width, &height);
    CHECK(pixels && width == 2 && height == 2);
    CHECK(memcmp(pixels, fixture_pixels, sizeof(fixture_pixels)) == 0);
    WebPFree(pixels);
    return 0;
}
#endif

#if !defined(PS4KIT_WEBP_DECODER_ONLY)
static int sharp(void)
{
    uint8_t rgb[WIDTH * HEIGHT * 3], y[WIDTH * HEIGHT], u[WIDTH * HEIGHT / 4], v[WIDTH * HEIGHT / 4];
    memset(rgb, 128, sizeof(rgb));
    const SharpYuvConversionMatrix *matrix = SharpYuvGetConversionMatrix(kSharpYuvMatrixRec601Full);
    CHECK(matrix);
    CHECK(SharpYuvConvert(rgb, rgb + 1, rgb + 2, 3, WIDTH * 3, 8,
                          y, WIDTH, u, WIDTH / 2, v, WIDTH / 2, 8, WIDTH, HEIGHT, matrix));
    for (size_t i = 0; i < sizeof(y); ++i) CHECK(abs((int)y[i] - 128) <= 1);
    for (size_t i = 0; i < sizeof(u); ++i) CHECK(abs((int)u[i] - 128) <= 1 && abs((int)v[i] - 128) <= 1);
    return 0;
}
#endif

#if !defined(PS4KIT_WEBP_DECODER_ONLY) && !defined(PS4KIT_WEBP_SHARPYUV_ONLY)
static void fill(uint8_t pixels[N], int variant, int alpha)
{
    for (unsigned i = 0; i < WIDTH * HEIGHT; ++i) {
        pixels[4 * i] = (uint8_t)(30 + i % WIDTH * 4 + variant * 10);
        pixels[4 * i + 1] = (uint8_t)(40 + i / WIDTH * 6 + variant * 10);
        pixels[4 * i + 2] = (uint8_t)(50 + i % WIDTH * 3 + variant * 10);
        pixels[4 * i + 3] = alpha ? (uint8_t)(i & 255) : 255;
    }
}
static int configure(WebPConfig *config, int lossless)
{
    CHECK(WebPConfigInit(config));
    config->lossless = lossless;
    config->quality = 100.0f;
    config->method = 4;
    config->exact = 1;
    config->thread_level = 1;
    config->use_sharp_yuv = 1;
    CHECK(WebPValidateConfig(config));
    return 0;
}
static int still(int lossless)
{
    uint8_t source[N];
    fill(source, 0, lossless);
    WebPConfig config;
    WebPPicture picture;
    WebPMemoryWriter writer;
    CHECK(configure(&config, lossless) == 0);
    CHECK(WebPPictureInit(&picture));
    picture.use_argb = 1;
    picture.width = WIDTH; picture.height = HEIGHT;
    CHECK(WebPPictureImportRGBA(&picture, source, WIDTH * 4));
    WebPMemoryWriterInit(&writer);
    picture.writer = WebPMemoryWrite;
    picture.custom_ptr = &writer;
    CHECK(WebPEncode(&config, &picture));
    WebPPictureFree(&picture);
    CHECK(writer.mem && writer.size > 0);
    int width = 0, height = 0;
    uint8_t *decoded = WebPDecodeRGBA(writer.mem, writer.size, &width, &height);
    CHECK(decoded && width == WIDTH && height == HEIGHT);
    if (lossless) CHECK(memcmp(decoded, source, N) == 0);
    else for (unsigned i = 0; i < N; ++i) CHECK(abs((int)decoded[i] - (int)source[i]) <= 10);
    WebPFree(decoded);
    /* Un chunk texte original, sans métadonnées utilisateur. */
    const uint8_t xmp[] = "<xmp>PS4 Kit synthetic</xmp>";
    WebPData original = {writer.mem, writer.size}, metadata = {xmp, sizeof(xmp) - 1}, output;
    WebPDataInit(&output);
    WebPMux *mux = WebPMuxCreate(&original, 1);
    CHECK(mux && WebPMuxSetChunk(mux, "XMP ", &metadata, 1) == WEBP_MUX_OK);
    CHECK(WebPMuxAssemble(mux, &output) == WEBP_MUX_OK);
    WebPMuxDelete(mux);
    WebPDemuxer *demux = WebPDemux(&output);
    CHECK(demux && WebPDemuxGetI(demux, WEBP_FF_CANVAS_WIDTH) == WIDTH);
    WebPChunkIterator iter;
    CHECK(WebPDemuxGetChunk(demux, "XMP ", 1, &iter));
    CHECK(iter.chunk.size == metadata.size && memcmp(iter.chunk.bytes, metadata.bytes, metadata.size) == 0);
    WebPDemuxReleaseChunkIterator(&iter);
    WebPDemuxDelete(demux);
    WebPDataClear(&output);
    WebPMemoryWriterClear(&writer);
    return 0;
}
static int animation(void)
{
    uint8_t first[N], second[N];
    fill(first, 0, 0); fill(second, 1, 0);
    WebPAnimEncoderOptions options;
    CHECK(WebPAnimEncoderOptionsInit(&options));
    options.anim_params.loop_count = 3;
    options.allow_mixed = 0;
    WebPAnimEncoder *encoder = WebPAnimEncoderNew(WIDTH, HEIGHT, &options);
    CHECK(encoder);
    WebPConfig config;
    CHECK(configure(&config, 1) == 0);
    for (int i = 0; i < 2; ++i) {
        WebPPicture picture;
        CHECK(WebPPictureInit(&picture));
        picture.use_argb = 1; picture.width = WIDTH; picture.height = HEIGHT;
        CHECK(WebPPictureImportRGBA(&picture, i ? second : first, WIDTH * 4));
        CHECK(WebPAnimEncoderAdd(encoder, &picture, i ? 100 : 0, &config));
        WebPPictureFree(&picture);
    }
    CHECK(WebPAnimEncoderAdd(encoder, NULL, 250, NULL));
    WebPData data;
    WebPDataInit(&data);
    CHECK(WebPAnimEncoderAssemble(encoder, &data));
    WebPAnimEncoderDelete(encoder);
    WebPAnimDecoderOptions decoder_options;
    CHECK(WebPAnimDecoderOptionsInit(&decoder_options));
    decoder_options.color_mode = MODE_RGBA;
    decoder_options.use_threads = 1;
    WebPAnimDecoder *decoder = WebPAnimDecoderNew(&data, &decoder_options);
    CHECK(decoder);
    WebPAnimInfo info;
    CHECK(WebPAnimDecoderGetInfo(decoder, &info));
    CHECK(info.canvas_width == WIDTH && info.canvas_height == HEIGHT && info.loop_count == 3 && info.frame_count == 2);
    uint8_t *frame = NULL;
    int ts = 0;
    CHECK(WebPAnimDecoderGetNext(decoder, &frame, &ts) && ts == 100 && memcmp(first, frame, N) == 0);
    CHECK(WebPAnimDecoderGetNext(decoder, &frame, &ts) && ts == 250 && memcmp(second, frame, N) == 0);
    CHECK(!WebPAnimDecoderHasMoreFrames(decoder));
    WebPAnimDecoderReset(decoder);
    CHECK(WebPAnimDecoderGetNext(decoder, &frame, &ts) && ts == 100 && memcmp(first, frame, N) == 0);
    WebPAnimDecoderDelete(decoder);
    WebPDataClear(&data);
    return 0;
}
#endif

int main(void)
{
#if !defined(PS4KIT_WEBP_SHARPYUV_ONLY)
    CHECK(decode_fixture() == 0);
#endif
#if !defined(PS4KIT_WEBP_DECODER_ONLY)
    CHECK(sharp() == 0);
#endif
#if !defined(PS4KIT_WEBP_DECODER_ONLY) && !defined(PS4KIT_WEBP_SHARPYUV_ONLY)
    CHECK(WebPGetEncoderVersion() == 0x010600);
    CHECK(still(1) == 0 && still(0) == 0 && animation() == 0);
#endif
    puts("WebP image/animation ou profil autonome : PASS");
    return 0;
}
