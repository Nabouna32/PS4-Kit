/* SPDX-License-Identifier: MIT */
#include <aom/aom_codec.h>
#include <aom/aom_encoder.h>
#include <aom/aom_decoder.h>
#include <aom/aomcx.h>
#include <aom/aomdx.h>
#include <aom/aom_image.h>
#include <stdint.h>
#include <inttypes.h>
#include "test-dav1d-fixtures.h"
#include <stdio.h>
#include <string.h>

enum { WIDTH = 64, HEIGHT = 48, FRAMES = 3 };
static unsigned sample_value(unsigned frame, unsigned plane, unsigned x,
    unsigned y, unsigned bits)
{
    return (x * 29u + y * 17u + frame * 31u + plane * 67u +
        (x ^ y) * 13u) & ((1u << bits) - 1u);
}

static void fill(aom_image_t *img, unsigned frame, unsigned bits)
{
    for (unsigned p = 0; p < 3; ++p) {
        unsigned w = p ? WIDTH / 2 : WIDTH;
        unsigned h = p ? HEIGHT / 2 : HEIGHT;
        for (unsigned y = 0; y < h; ++y) {
            uint8_t *row = img->planes[p] + y * img->stride[p];
            for (unsigned x = 0; x < w; ++x) {
                unsigned v = sample_value(frame, p, x, y, bits);
                if (bits > 8) ((uint16_t *)row)[x] = (uint16_t)v;
                else row[x] = (uint8_t)v;
            }
        }
    }
}

static int verify(const aom_image_t *img, unsigned frame, unsigned bits)
{
    if (img->d_w != WIDTH || img->d_h != HEIGHT || img->bit_depth != bits ||
        img->x_chroma_shift != 1 || img->y_chroma_shift != 1) return 1;
    const int high = (img->fmt & AOM_IMG_FMT_HIGHBITDEPTH) != 0;
    for (unsigned p = 0; p < 3; ++p) {
        unsigned w = p ? WIDTH / 2 : WIDTH;
        unsigned h = p ? HEIGHT / 2 : HEIGHT;
        for (unsigned y = 0; y < h; ++y) {
            const uint8_t *row = img->planes[p] + y * img->stride[p];
            for (unsigned x = 0; x < w; ++x) {
                unsigned v = high ? ((const uint16_t *)row)[x] : row[x];
                if (v != sample_value(frame, p, x, y, bits)) return 2;
            }
        }
    }
    return 0;
}

static int consume(aom_codec_ctx_t *encoder, aom_codec_ctx_t *decoder,
    unsigned bits, unsigned *frames, size_t *bytes)
{
    aom_codec_iter_t iter = NULL;
    const aom_codec_cx_pkt_t *pkt;
    while ((pkt = aom_codec_get_cx_data(encoder, &iter)) != NULL) {
        if (pkt->kind != AOM_CODEC_CX_FRAME_PKT) continue;
        *bytes += pkt->data.frame.sz;
        if (aom_codec_decode(decoder, (const uint8_t *)pkt->data.frame.buf,
            pkt->data.frame.sz, NULL) != AOM_CODEC_OK) return 1;
        aom_codec_iter_t dec_iter = NULL;
        aom_image_t *image;
        while ((image = aom_codec_get_frame(decoder, &dec_iter)) != NULL) {
            if (*frames >= FRAMES || verify(image, *frames, bits)) return 2;
            ++*frames;
        }
    }
    return 0;
}

static int roundtrip(unsigned bits)
{
    aom_codec_ctx_t encoder, decoder;
    aom_codec_enc_cfg_t config;
    aom_codec_dec_cfg_t decoder_config;
    memset(&decoder_config, 0, sizeof(decoder_config));
    decoder_config.threads = 2;
    if (aom_codec_enc_config_default(aom_codec_av1_cx(), &config,
        AOM_USAGE_GOOD_QUALITY) != AOM_CODEC_OK) return 1;
    config.g_w = WIDTH;
    config.g_h = HEIGHT;
    config.g_threads = 2;
    config.g_profile = bits == 12 ? 2 : 0;
    config.g_bit_depth = (aom_bit_depth_t)bits;
    config.g_input_bit_depth = bits;
    config.g_timebase.num = 1;
    config.g_timebase.den = 30;
    config.g_lag_in_frames = 0;
    config.rc_end_usage = AOM_Q;
    config.rc_min_quantizer = 0;
    config.rc_max_quantizer = 0;
    if (aom_codec_enc_init(&encoder, aom_codec_av1_cx(), &config,
        bits > 8 ? AOM_CODEC_USE_HIGHBITDEPTH : 0) != AOM_CODEC_OK) return 2;
    if (aom_codec_control(&encoder, AOME_SET_CPUUSED, 6) != AOM_CODEC_OK ||
        aom_codec_control(&encoder, AV1E_SET_LOSSLESS, 1u) != AOM_CODEC_OK) return 3;
    if (aom_codec_dec_init(&decoder, aom_codec_av1_dx(), &decoder_config, 0) != AOM_CODEC_OK)
        return 4;
    aom_image_t *img = aom_img_alloc(NULL, bits > 8 ? AOM_IMG_FMT_I42016 : AOM_IMG_FMT_I420,
        WIDTH, HEIGHT, 32);
    if (!img) return 5;
    img->bit_depth = bits;
    unsigned frames = 0;
    size_t bytes = 0;
    for (unsigned n = 0; n < FRAMES; ++n) {
        fill(img, n, bits);
        if (aom_codec_encode(&encoder, img, n, 1, 0) != AOM_CODEC_OK) return 6;
        if (consume(&encoder, &decoder, bits, &frames, &bytes)) return 7;
    }
    for (unsigned n = 0; n < FRAMES && frames < FRAMES; ++n) {
        if (aom_codec_encode(&encoder, NULL, 0, 0, 0) != AOM_CODEC_OK) return 8;
        if (consume(&encoder, &decoder, bits, &frames, &bytes)) return 9;
    }
    aom_img_free(img);
    if (aom_codec_destroy(&encoder) || aom_codec_destroy(&decoder)) return 10;
    printf("AV1 %u bits: %u frames %zu bytes lossless\n", bits, frames, bytes);
    return !(frames == FRAMES && bytes > 0);
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
        ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int reference(const uint8_t *ivf, size_t size, unsigned bits, uint64_t expected)
{
    if (size < 32 || memcmp(ivf, "DKIF", 4) || memcmp(ivf + 8, "AV01", 4) ||
        le32(ivf + 24) != FRAMES) return 1;
    aom_codec_ctx_t decoder;
    aom_codec_dec_cfg_t config;
    memset(&config, 0, sizeof(config));
    config.threads = 2;
    if (aom_codec_dec_init(&decoder, aom_codec_av1_dx(), &config, 0)) return 2;
    uint64_t hash = UINT64_C(14695981039346656037);
    unsigned frames = 0;
    size_t pos = 32, bytes = 0;
    for (unsigned n = 0; n < FRAMES; ++n) {
        if (size - pos < 12) return 3;
        uint32_t len = le32(ivf + pos);
        pos += 12;
        if (!len || len > size - pos || aom_codec_decode(&decoder, ivf + pos, len, NULL))
            return 4;
        pos += len;
        aom_codec_iter_t iter = NULL;
        aom_image_t *img;
        while ((img = aom_codec_get_frame(&decoder, &iter)) != NULL) {
            if (img->d_w != 32 || img->d_h != 24 || img->bit_depth != bits ||
                img->x_chroma_shift != 1 || img->y_chroma_shift != 1) return 5;
            const int high = (img->fmt & AOM_IMG_FMT_HIGHBITDEPTH) != 0;
            for (unsigned p = 0; p < 3; ++p) {
                unsigned w = p ? 16 : 32, h = p ? 12 : 24;
                for (unsigned y = 0; y < h; ++y) {
                    const uint8_t *row = img->planes[p] + y * img->stride[p];
                    for (unsigned x = 0; x < w; ++x) {
                        unsigned v = high ? ((const uint16_t *)row)[x] : row[x];
                        hash ^= v & 255u; hash *= UINT64_C(1099511628211);
                        ++bytes;
                        if (bits > 8) {
                            hash ^= v >> 8; hash *= UINT64_C(1099511628211);
                            ++bytes;
                        }
                    }
                }
            }
            ++frames;
        }
    }
    if (aom_codec_destroy(&decoder)) return 6;
    printf("AV1 reference %u bits: %u frames %zu bytes hash=%016" PRIx64 "\n",
        bits, frames, bytes, hash);
    return !(pos == size && frames == FRAMES && hash == expected &&
        bytes == (bits == 8 ? 3456u : 6912u));
}

int main(void)
{
    if (strcmp(aom_codec_version_str(), "v3.15.3")) return 1;
    if (reference(av1_ivf8, sizeof(av1_ivf8), 8, UINT64_C(0x68c3754a85f2c925)) ||
        reference(av1_ivf10, sizeof(av1_ivf10), 10, UINT64_C(0x8600d90b4c81c385))) return 2;
    for (unsigned bits = 8; bits <= 12; bits += 2) {
        int result = roundtrip(bits);
        if (result) {
            fprintf(stderr, "AV1 %u bits failed %d\n", bits, result);
            return result;
        }
    }
    return 0;
}
