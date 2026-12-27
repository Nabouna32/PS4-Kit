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

static int probe_image(void) {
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
    IMG_Quit();
    return result;
}
