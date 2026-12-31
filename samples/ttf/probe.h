#pragma once
// SPDX-License-Identifier: MIT
#include <SDL.h>
#include <SDL_ttf.h>

static int probe(int argc, char **argv)
{
    if (argc != 2 || SDL_Init(0) < 0 || TTF_Init() < 0) return 1;
    int major, minor, patch;
    TTF_GetHarfBuzzVersion(&major,&minor,&patch);
    if (major < 1) return 2;
    TTF_Font *font=TTF_OpenFont(argv[1],24);
    if (!font) return 3;
    SDL_Color color={255,255,255,255};
    int status=4;
    if (TTF_SetFontDirection(font,TTF_DIRECTION_LTR)==0 &&
        TTF_SetFontScriptName(font,"Latn")==0) {
        SDL_Surface *surface=TTF_RenderUTF8_Blended(font,"PS4 Kit - Bonjour",color);
        if (surface) {
            status=surface->w>0 && surface->h>0 ? 0 : 5;
            SDL_FreeSurface(surface);
        }
    }
    TTF_CloseFont(font);
    TTF_Quit();
    SDL_Quit();
    return status;
}
