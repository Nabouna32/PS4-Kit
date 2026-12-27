// SPDX-License-Identifier: MIT
#define SDL_MAIN_HANDLED
#include <SDL_image.h>

int main(void) {
    const SDL_version *version = IMG_Linked_Version();
    if (version == NULL || version->major != 2 ||
        version->minor != 8 || version->patch != 12) {
        return 1;
    }
    if (IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) !=
        (IMG_INIT_PNG | IMG_INIT_JPG)) {
        return 2;
    }
    IMG_Quit();
    return 0;
}
