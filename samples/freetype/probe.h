// SPDX-License-Identifier: MIT
#include <ft2build.h>
#include FT_FREETYPE_H

#if FREETYPE_MAJOR != 2 || FREETYPE_MINOR != 15 || FREETYPE_PATCH != 0
#error Wrong FreeType headers
#endif

static int render_glyph(int argc, char **argv) {
    FT_Library library;
    if (FT_Init_FreeType(&library)) return 1;
    FT_Face face;
    int result = 2;
    const char *path = argc > 1 ? argv[1] : "/app0/test.ttf";
    if (!FT_New_Face(library, path, 0, &face)) {
        result = 3;
        if (!FT_Set_Pixel_Sizes(face, 0, 32) && FT_Get_Char_Index(face, 0xe9)) {
            result = 4;
            if (!FT_Load_Char(face, 0xe9, FT_LOAD_RENDER)) {
                const FT_Bitmap *bitmap = &face->glyph->bitmap;
                result = bitmap->buffer && bitmap->width && bitmap->rows ? 0 : 5;
            }
        }
        FT_Done_Face(face);
    }
    FT_Done_FreeType(library);
    return result;
}
