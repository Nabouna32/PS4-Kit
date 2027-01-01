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
    const char *path = "/system/common/font2/PS4Icon.ttf";
#else
    if (argc != 2) {
        report("FONTGLYPH usage: system-glyphs <authorized local font>\n");
        return 64;
    }
    const char *path = argv[1];
#endif
    report("FONTGLYPH BEGIN read-only icon-font\n");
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
    report("FONTGLYPH face glyphs=%ld charmaps=%d\n", face->num_glyphs, face->num_charmaps);
    error = FT_Select_Charmap(face, FT_ENCODING_UNICODE);
    const char *encoding = "Unicode";
    if (error) {
        report("FONTGLYPH Unicode unavailable error=%d\n", error);
        error = FT_Select_Charmap(face, FT_ENCODING_MS_SYMBOL);
        encoding = "MS_SYMBOL";
    }
    if (!error) error = FT_Set_Pixel_Sizes(face, 0, 40);
    if (error) {
        report("FONTGLYPH END setup_error=%d\n", error);
        FT_Done_Face(face);
        FT_Done_FreeType(library);
        return 3;
    }
    report("FONTGLYPH selected=%s\n", encoding);
    // Enumérer uniquement les points de code présents dans la charmap.
    // Travail et volume du journal bornés ; aucune copie de bitmap.
    unsigned scanned = 0, reported = 0, candidate = 0, reported_private = 0, reported_other = 0;
    FT_UInt index = 0;
    FT_ULong code = FT_Get_First_Char(face, &index);
    while (index && scanned < 8192) {
        ++scanned;
        const int private_use = (code >= 0xE000 && code <= 0xF8FF)
                             || (code >= 0xF0000 && code <= 0xFFFFD)
                             || (code >= 0x100000 && code <= 0x10FFFD);
        if (private_use) ++candidate;
        if ((private_use && reported_private < 128) || (!private_use && reported_other < 16)) {
            char name[64] = {0};
            int name_error = FT_Get_Glyph_Name(face,index,name,sizeof name);
            report("FONTGLYPH map U+%04lX index=%u name=%s\n",
                   code,index,name_error?"unavailable":name);
            glyph(face,code);
            ++reported;
            if (private_use) ++reported_private; else ++reported_other;
        }
        code=FT_Get_Next_Char(face,code,&index);
    }
    report("FONTGLYPH END scanned=%u private_use=%u reported=%u private_reported=%u incomplete=%u visual_identity_unverified\n",
           scanned,candidate,reported,reported_private,(unsigned)(index!=0 || scanned>reported));
    FT_Done_Face(face);
    FT_Done_FreeType(library);
    return 0;
}
