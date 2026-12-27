/* SPDX-License-Identifier: MIT */
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_CONFIG_OPTIONS_H
#include <zlib.h>
#include <stdio.h>
#include <string.h>

#if !defined(FT_CONFIG_OPTION_SYSTEM_ZLIB) || !defined(FT_CONFIG_OPTION_USE_BZIP2) || \
    !defined(FT_CONFIG_OPTION_USE_PNG) || !defined(FT_CONFIG_OPTION_USE_BROTLI)
#error "FreeType rich compression/bitmap profile required"
#endif

struct glyph_result {
    unsigned width, rows;
    FT_Pos advance;
    uLong crc;
};

static int inspect_glyph(FT_Library library, const char *path, struct glyph_result *out)
{
    FT_Face face = NULL;
    int rc = 1;
    if (FT_New_Face(library, path, 0, &face)) goto done;
    if (FT_Set_Pixel_Sizes(face, 0, 32) || !FT_Get_Char_Index(face, 0xe9) ||
        FT_Load_Char(face, 0xe9, FT_LOAD_RENDER)) goto done;
    FT_Bitmap *bm = &face->glyph->bitmap;
    if (bm->pixel_mode != FT_PIXEL_MODE_GRAY || !bm->buffer || !bm->width || !bm->rows ||
        bm->pitch < (int)bm->width) goto done;
    out->width = bm->width; out->rows = bm->rows;
    out->advance = face->glyph->advance.x;
    out->crc = 0;
    for (unsigned row=0; row<bm->rows; ++row)
        out->crc = crc32(out->crc, bm->buffer + row*(size_t)bm->pitch, bm->width);
    rc = 0;
done:
    if (face) FT_Done_Face(face);
    return rc;
}

static int inspect_color(FT_Library library, const char *path)
{
    FT_Face face = NULL;
    int rc = 1;
    if (FT_New_Face(library, path, 0, &face)) goto done;
    if (face->num_fixed_sizes < 1 || FT_Select_Size(face, 0) ||
        !FT_Get_Char_Index(face, 0x1f600) ||
        FT_Load_Char(face, 0x1f600, FT_LOAD_COLOR | FT_LOAD_RENDER)) goto done;
    FT_Bitmap *bm = &face->glyph->bitmap;
    if (bm->pixel_mode != FT_PIXEL_MODE_BGRA || !bm->buffer ||
        !bm->width || !bm->rows || bm->pitch < (int)(bm->width*4)) goto done;
    uLong crc = 0;
    unsigned opaque = 0, colored = 0;
    for (unsigned y=0; y<bm->rows; ++y) {
        const unsigned char *p = bm->buffer + y*(size_t)bm->pitch;
        crc = crc32(crc, p, bm->width*4);
        for (unsigned x=0; x<bm->width; ++x, p+=4) {
            if (p[3]) ++opaque;
            if (p[3] && (p[0] != p[1] || p[1] != p[2])) ++colored;
        }
    }
    if (!opaque || !colored) goto done;
    printf("CBDT/PNG BGRA %ux%u : couleur/alpha présents, CRC %08lx\n",
           bm->width, bm->rows, (unsigned long)crc);
    rc = 0;
done:
    if (face) FT_Done_Face(face);
    return rc;
}

int main(int argc, char **argv)
{
    FT_Library library = NULL;
    FT_Int major, minor, patch;
    struct glyph_result expected, got;
    if (argc != 6 || strcmp(zlibVersion(), ZLIB_VERSION) ||
        FT_Init_FreeType(&library)) return 1;
    FT_Library_Version(library, &major, &minor, &patch);
    if (major != 2 || minor != 15 || patch != 0 || inspect_glyph(library, argv[1], &expected)) return 2;
    for (int i=2; i<=4; ++i) {
        if (inspect_glyph(library, argv[i], &got) ||
            expected.width != got.width || expected.rows != got.rows ||
            expected.advance != got.advance || expected.crc != got.crc)
            return 3;
    }
    if (inspect_color(library, argv[5])) return 4;
    printf("FreeType 2.15.0 / zlib %s : TTF, gzip, bzip2, WOFF2 glyphes identiques CRC %08lx\n",
           zlibVersion(), (unsigned long)expected.crc);
    FT_Done_FreeType(library);
    return 0;
}
