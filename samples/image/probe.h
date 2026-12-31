// SPDX-License-Identifier: MIT
#pragma once
#define SDL_MAIN_HANDLED
#include <SDL_image.h>

// Two RGBA pixels: opaque red and half-transparent green.
static const Uint8 png[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00,
    0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x02,
    0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0xf4,
    0x22, 0x7f, 0x8a, 0x00, 0x00, 0x00, 0x0f, 0x49, 0x44, 0x41,
    0x54, 0x78, 0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0xf0, 0x1f, 0x08,
    0x1b, 0x00, 0x10, 0x79, 0x03, 0x7e, 0x7d, 0x63, 0xce, 0xd7,
    0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42,
    0x60, 0x82,
};

static int check_png(void) {
    SDL_RWops *input = SDL_RWFromConstMem(png, sizeof(png));
    if (!input) return 3;
    SDL_Surface *surface = IMG_Load_RW(input, 1);
    if (!surface) return 4;
    int result = 5;
    if (surface->w == 2 && surface->h == 1) {
        Uint8 pixels[8];
        const Uint8 expected[] = {255, 0, 0, 255, 0, 255, 0, 128};
        result = 6;
        if (SDL_ConvertPixels(2, 1, surface->format->format, surface->pixels,
                              surface->pitch, SDL_PIXELFORMAT_RGBA32, pixels, 8) == 0) {
            result = SDL_memcmp(pixels, expected, sizeof(expected)) ? 7 : 0;
        }
    }
    SDL_FreeSurface(surface);
    if (result) return result;

    // A PNG signature alone must not produce a surface.
    input = SDL_RWFromConstMem(png, 8);
    if (!input) return 8;
    surface = IMG_Load_RW(input, 1);
    if (!surface) return 0;
    SDL_FreeSurface(surface);
    return 9;
}

// Original 1x1 RGB (32, 115, 206), libjpeg quality 95, optimized Huffman tables.
static const Uint8 jpeg[] = {
    0xff, 0xd8, 0xff, 0xe0, 0x00, 0x10, 0x4a, 0x46, 0x49, 0x46, 0x00, 0x01,
    0x01, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0xff, 0xdb, 0x00, 0x43,
    0x00, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x01, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x04, 0x03, 0x02, 0x02, 0x02, 0x02, 0x05, 0x04,
    0x04, 0x03, 0x04, 0x06, 0x05, 0x06, 0x06, 0x06, 0x05, 0x06, 0x06, 0x06,
    0x07, 0x09, 0x08, 0x06, 0x07, 0x09, 0x07, 0x06, 0x06, 0x08, 0x0b, 0x08,
    0x09, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x06, 0x08, 0x0b, 0x0c, 0x0b, 0x0a,
    0x0c, 0x09, 0x0a, 0x0a, 0x0a, 0xff, 0xdb, 0x00, 0x43, 0x01, 0x02, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x05, 0x03, 0x03, 0x05, 0x0a, 0x07, 0x06, 0x07,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0xff, 0xc0, 0x00, 0x11, 0x08, 0x00, 0x01, 0x00, 0x01, 0x03,
    0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xff, 0xc4, 0x00,
    0x15, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0xff, 0xc4, 0x00, 0x14,
    0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xc4, 0x00, 0x14, 0x01, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x08, 0xff, 0xc4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xff, 0xda, 0x00, 0x0c, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03,
    0x11, 0x00, 0x3f, 0x00, 0x89, 0x80, 0x78, 0x07, 0x6f, 0xff, 0xd9,
};

static int check_jpeg(void) {
    SDL_RWops *input = SDL_RWFromConstMem(jpeg, sizeof(jpeg));
    if (!input) return 10;
    SDL_Surface *surface = IMG_Load_RW(input, 1);
    if (!surface) return 11;
    int result = 12;
    if (surface->w == 1 && surface->h == 1) {
        Uint8 pixel[4];
        result = 13;
        if (SDL_ConvertPixels(1, 1, surface->format->format, surface->pixels,
                              surface->pitch, SDL_PIXELFORMAT_RGBA32, pixel, 4) == 0) {
            // JPEG is lossy. Allow three levels per color channel, never for alpha.
            result = 0;
            const int expected[] = {32, 115, 206};
            for (int i = 0; i < 3; ++i) {
                int delta = pixel[i] - expected[i];
                if (delta < -3 || delta > 3) result = 14;
            }
            if (pixel[3] != 255) result = 14;
        }
    }
    SDL_FreeSurface(surface);
    return result;
}

#ifdef PROBE_WEBP
// Two opaque pixels, red and green, encoded with cwebp 1.6.0 -lossless.
static int check_webp(void) {
    const Uint8 data[] = {
        0x52, 0x49, 0x46, 0x46, 0x1e, 0x00, 0x00, 0x00, 0x57, 0x45,
        0x42, 0x50, 0x56, 0x50, 0x38, 0x4c, 0x11, 0x00, 0x00, 0x00,
        0x2f, 0x01, 0x00, 0x00, 0x00, 0x0f, 0xb0, 0xff, 0xf3, 0x1f,
        0xf3, 0x1f, 0x15, 0x32, 0xa2, 0xff, 0x01, 0x00
    };
    if (!(IMG_Init(IMG_INIT_WEBP) & IMG_INIT_WEBP)) return 15;
    SDL_RWops *input = SDL_RWFromConstMem(data, sizeof(data));
    if (!input) return 16;
    SDL_Surface *surface = IMG_Load_RW(input, 1);
    if (!surface) return 17;
    int result = 18;
    if (surface->w == 2 && surface->h == 1) {
        Uint8 pixels[8];
        const Uint8 expected[] = {255, 0, 0, 255, 0, 255, 0, 255};
        if (SDL_ConvertPixels(2, 1, surface->format->format, surface->pixels,
                              surface->pitch, SDL_PIXELFORMAT_RGBA32, pixels, 8) == 0 &&
            !SDL_memcmp(pixels, expected, sizeof(expected))) result = 0;
    }
    SDL_FreeSurface(surface);
    return result;
}
#endif

#ifdef PROBE_JXL
#include <jxl/encode.h>

// Original in-memory 2 x 2 RGB test pattern; no external image required.
static int encode_jxl(Uint8* coded, size_t* size) {
    const Uint8 rgb[] = {255,0,0, 0,255,0, 0,0,255, 32,115,206};
    JxlEncoder* enc = JxlEncoderCreate(NULL);
    if (!enc) return 20;
    JxlBasicInfo info;
    JxlEncoderInitBasicInfo(&info);
    info.xsize = 2;
    info.ysize = 2;
    info.bits_per_sample = 8;
    info.num_color_channels = 3;
    info.uses_original_profile = JXL_TRUE;
    JxlColorEncoding color;
    JxlColorEncodingSetToSRGB(&color, JXL_FALSE);
    const JxlPixelFormat format = {3, JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, 0};
    int result = 21;
    if (JxlEncoderSetBasicInfo(enc, &info) == JXL_ENC_SUCCESS &&
        JxlEncoderSetColorEncoding(enc, &color) == JXL_ENC_SUCCESS) {
        JxlEncoderFrameSettings* frame = JxlEncoderFrameSettingsCreate(enc, NULL);
        if (frame && JxlEncoderSetFrameLossless(frame, JXL_TRUE) == JXL_ENC_SUCCESS &&
            JxlEncoderAddImageFrame(frame, &format, rgb, sizeof(rgb)) == JXL_ENC_SUCCESS) {
            Uint8* next = coded;
            size_t avail = *size;
            JxlEncoderCloseInput(enc);
            if (JxlEncoderProcessOutput(enc, &next, &avail) == JXL_ENC_SUCCESS) {
                *size -= avail;
                result = *size > 2 ? 0 : 22;
            }
        }
    }
    JxlEncoderDestroy(enc);
    return result;
}

static int check_jxl(void) {
    Uint8 coded[4096];
    size_t size = sizeof(coded);
    int result = encode_jxl(coded, &size);
    if (result) return result;
    if (!(IMG_Init(IMG_INIT_JXL) & IMG_INIT_JXL)) return 23;
    SDL_RWops* input = SDL_RWFromConstMem(coded, (int)size);
    if (!input) return 24;
    if (!IMG_isJXL(input) || SDL_RWtell(input) != 0) {
        SDL_RWclose(input);
        return 25;
    }
    SDL_Surface* surface = IMG_Load_RW(input, 1);
    if (!surface) return 26;
    result = 27;
    if (surface->w == 2 && surface->h == 2) {
        Uint8 pixels[16];
        const Uint8 expected[] = {255,0,0,255, 0,255,0,255, 0,0,255,255, 32,115,206,255};
        if (SDL_ConvertPixels(2, 2, surface->format->format, surface->pixels,
                              surface->pitch, SDL_PIXELFORMAT_RGBA32, pixels, 8) == 0 &&
            !SDL_memcmp(pixels, expected, sizeof(expected))) result = 0;
    }
    SDL_FreeSurface(surface);
    if (result) return result;
    input = SDL_RWFromConstMem(coded, 2);
    if (!input) return 28;
    surface = IMG_LoadJXL_RW(input);
    if (surface) {
        SDL_FreeSurface(surface);
        SDL_RWclose(input);
        return 29;
    }
    result = SDL_RWtell(input) == 0 ? 0 : 30;
    SDL_RWclose(input);
    return result;
}
#endif

#ifdef PROBE_AVIF
// Identity-matrix YUV444 RGBA fixture from toolchain/test-libavif.c,
// generated by make-test-libavif-fixtures.sh (original-8.avif).
static int check_avif(const char* path) {
    if (!(IMG_Init(IMG_INIT_AVIF) & IMG_INIT_AVIF)) return 31;
    SDL_RWops* input = SDL_RWFromFile(path, "rb");
    if (!input) return 32;
    if (!IMG_isAVIF(input) || SDL_RWtell(input) != 0) {
        SDL_RWclose(input);
        return 33;
    }
    SDL_Surface* surface = IMG_Load_RW(input, 1);
    if (!surface) return 34;
    int result = 35;
    if (surface->w == 32 && surface->h == 24) {
        Uint8 pixels[32*24*4];
        if (SDL_ConvertPixels(32, 24, surface->format->format, surface->pixels,
                              surface->pitch, SDL_PIXELFORMAT_RGBA32, pixels, 32*4) == 0) {
            const unsigned planes[] = {2,0,1,3};
            result = 0;
            for (unsigned y=0;y<24;++y)
                for (unsigned x=0;x<32;++x)
                    for (unsigned c=0;c<4;++c)
                        if (pixels[(y*32+x)*4+c] !=
                            (Uint8)((x*13+y*7+(planes[c]+1)*29+8*3)&255))
                            result = 36;
        }
    }
    SDL_FreeSurface(surface);
    if (result) return result;
    // A real-looking file-type box without image data must fail.
    const Uint8 incomplete[] = {0,0,0,16,'f','t','y','p','a','v','i','f',0,0,0,0};
    input = SDL_RWFromConstMem(incomplete, sizeof(incomplete));
    if (!input) return 37;
    surface = IMG_LoadAVIF_RW(input);
    if (surface) {
        SDL_FreeSurface(surface);
        SDL_RWclose(input);
        return 38;
    }
    result = SDL_RWtell(input)==0 ? 0 : 39;
    SDL_RWclose(input);
    return result;
}
#endif

#ifdef PROBE_TIFF
// Original 2x2 RGB top-left, one Adobe Deflate strip, little-endian TIFF.
static int check_tiff(void) {
    const Uint8 data[] = {
        0x49, 0x49, 0x2a, 0x00, 0x08, 0x00, 0x00, 0x00, 0x0b, 0x00, 0x00, 0x01,
        0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x01,
        0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x01,
        0x03, 0x00, 0x03, 0x00, 0x00, 0x00, 0x92, 0x00, 0x00, 0x00, 0x03, 0x01,
        0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x06, 0x01,
        0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x11, 0x01,
        0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x98, 0x00, 0x00, 0x00, 0x12, 0x01,
        0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x15, 0x01,
        0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x16, 0x01,
        0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x17, 0x01,
        0x04, 0x00, 0x01, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x1c, 0x01,
        0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x08, 0x00, 0x08, 0x00, 0x08, 0x00, 0x78, 0xda, 0xfb, 0xcf,
        0xc0, 0xc0, 0xf0, 0x1f, 0x84, 0x15, 0x8a, 0xcf, 0x01, 0x00, 0x1a, 0x08,
        0x04, 0x5f,
    };
    if (!(IMG_Init(IMG_INIT_TIF) & IMG_INIT_TIF)) return 40;
    SDL_RWops *input = SDL_RWFromConstMem(data, sizeof(data));
    if (!input) return 41;
    if (!IMG_isTIF(input) || SDL_RWtell(input) != 0) {
        SDL_RWclose(input);
        return 42;
    }
    SDL_Surface *surface = IMG_Load_RW(input, 1);
    if (!surface) return 43;
    int result = 44;
    if (surface->w == 2 && surface->h == 2) {
        Uint8 actual[16];
        const Uint8 expected[] = {255,0,0,255, 0,255,0,255,
                                  0,0,255,255, 32,115,206,255};
        if (SDL_ConvertPixels(2, 2, surface->format->format, surface->pixels,
                              surface->pitch, SDL_PIXELFORMAT_RGBA32, actual, 8)==0 &&
            SDL_memcmp(actual, expected, sizeof(expected))==0) result=0;
    }
    SDL_FreeSurface(surface);
    if (result) return result;
    input=SDL_RWFromConstMem(data,8);
    if (!input) return 45;
    surface=IMG_LoadTIF_RW(input);
    if (surface) {
        SDL_FreeSurface(surface);
        SDL_RWclose(input);
        return 46;
    }
    result=SDL_RWtell(input)==0 ? 0 : 47;
    SDL_RWclose(input);
    return result;
}
#endif

static int probe_image(const char* avif_path) {
    (void)avif_path;
    const SDL_version *version = IMG_Linked_Version();
    if (version == NULL || version->major != 2 ||
        version->minor != 8 || version->patch != 12) {
        return 1;
    }
    if (IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) !=
        (IMG_INIT_PNG | IMG_INIT_JPG)) {
        IMG_Quit();
        return 2;
    }
    int result = check_png();
    if (!result) result = check_jpeg();
#ifdef PROBE_WEBP
    if (!result) result = check_webp();
#endif
#ifdef PROBE_JXL
    if (!result) result = check_jxl();
#endif
#ifdef PROBE_AVIF
    if (!result) result = check_avif(avif_path);
#endif
#ifdef PROBE_TIFF
    if (!result) result = check_tiff();
#endif
    IMG_Quit();
    return result;
}
