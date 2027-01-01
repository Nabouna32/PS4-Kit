// SPDX-License-Identifier: MIT
#include <ft2build.h>
#include FT_FREETYPE_H
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#ifdef __ORBIS__
#include <orbis/libkernel.h>
#endif

static void report(const char *fmt, ...)
{
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof line) return;
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stdout);
#endif
}

static unsigned glyph(FT_Face face, FT_ULong code)
{
    FT_UInt index = FT_Get_Char_Index(face, code);
    if (!index) {
        report("FONTGLYPH U+%04lX absent\n", code);
        return 0;
    }
    FT_Error error = FT_Load_Glyph(face, index, FT_LOAD_RENDER);
    if (error) {
        report("FONTGLYPH U+%04lX index=%u render_error=%d\n", code, index, error);
        return 0;
    }
    const FT_Bitmap *bitmap = &face->glyph->bitmap;
    unsigned valid = bitmap->buffer && bitmap->width && bitmap->rows;
    report("FONTGLYPH U+%04lX index=%u width=%u height=%u mode=%u valid=%u\n",
           code, index, bitmap->width, bitmap->rows, (unsigned)bitmap->pixel_mode, valid);
    return valid;
}

int main(int argc, char **argv)
{
#ifdef __ORBIS__
    // Chemin utilisé par des applications Orbis pour le chargement ordinaire.
    // Ne jamais tenter une autre permission, une copie ou un montage.
    (void)argc; (void)argv;
    const char *path = "/preinst/common/font/SST-Roman.otf";
#else
    if (argc != 2) {
        report("FONTGLYPH usage: system-glyphs <authorized local font>\n");
        return 64;
    }
    const char *path = argv[1];
#endif
    report("FONTGLYPH BEGIN read-only\n");
    FT_Library library;
    FT_Error error = FT_Init_FreeType(&library);
    if (error) {
        report("FONTGLYPH END init_error=%d\n", error);
        return 1;
    }
    FT_Face face;
    errno = 0;
    error = FT_New_Face(library, path, 0, &face);
    const int open_errno = errno;
    if (error) {
        report("FONTGLYPH END open_error=%d errno=%d unavailable\n", error, open_errno);
        FT_Done_FreeType(library);
        return 2;
    }
    error = FT_Select_Charmap(face, FT_ENCODING_UNICODE);
    if (!error) error = FT_Set_Pixel_Sizes(face, 0, 40);
    if (error) {
        report("FONTGLYPH END setup_error=%d\n", error);
        FT_Done_Face(face);
        FT_Done_FreeType(library);
        return 3;
    }
    static const FT_ULong controls[] = {0x25CB, 0x2715, 0x25A1, 0x25B3};
    unsigned ordinary = 0, candidate = 0;
    for (unsigned i = 0; i < sizeof controls / sizeof controls[0]; ++i)
        ordinary += glyph(face, controls[i]);
    // Hypothèses issues des conventions PUA anciennes ; aucune association
    // bouton/codepoint n'est affirmée. Aucun bitmap ni police enregistré.
    for (FT_ULong code = 0xF880; code <= 0xF89F; ++code)
        candidate += glyph(face, code);
    report("FONTGLYPH END ordinary=%u candidate=%u visual_identity_unverified\n",
           ordinary, candidate);
    FT_Done_Face(face);
    FT_Done_FreeType(library);
    return 0;
}
