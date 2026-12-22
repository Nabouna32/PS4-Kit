// SPDX-License-Identifier: MIT
#include <SDL.h>
#include <SDL_mixer.h>

_Static_assert(SDL_MIXER_MAJOR_VERSION == 2 && SDL_MIXER_MINOR_VERSION == 8 &&
               SDL_MIXER_PATCHLEVEL == 2, "SDL2_mixer 2.8.2");

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const int flags = MIX_INIT_MP3 | MIX_INIT_OGG | MIX_INIT_FLAC | MIX_INIT_OPUS;
    if (SDL_Init(SDL_INIT_AUDIO)) return 1;
    int status = 2;
    if ((Mix_Init(flags) & flags) == flags && !Mix_OpenAudio(48000, AUDIO_S16SYS, 2, 1024)) {
        Mix_CloseAudio();
        status = 0;
    }
    Mix_Quit();
    SDL_Quit();
    return status;
}
