// SPDX-License-Identifier: MIT
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <proto-include.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>
int main(void) {
    FT_Library ft;
    int r = SDL_Init(SDL_INIT_VIDEO);
    r |= IMG_Init(IMG_INIT_PNG);
    r |= FT_Init_FreeType(&ft);
    stbi_image_free(NULL);
    return r;
}
