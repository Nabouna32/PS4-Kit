/* SPDX-License-Identifier: MIT */
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_CONFIG_OPTIONS_H
#include FT_SYSTEM_H
#include FT_GZIP_H
#include FT_BZIP2_H
#include <stdlib.h>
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

static int render_face(FT_Face face, struct glyph_result *out)
{
    if (FT_Set_Pixel_Sizes(face, 0, 32) || !FT_Get_Char_Index(face, 0xe9) ||
        FT_Load_Char(face, 0xe9, FT_LOAD_RENDER)) return 1;
    FT_Bitmap *bm = &face->glyph->bitmap;
    if (bm->pixel_mode != FT_PIXEL_MODE_GRAY || !bm->buffer || !bm->width || !bm->rows ||
        bm->pitch < (int)bm->width) return 1;
    out->width = bm->width; out->rows = bm->rows;
    out->advance = face->glyph->advance.x;
    out->crc = 0;
    for (unsigned row=0; row<bm->rows; ++row)
        out->crc = crc32(out->crc, bm->buffer + row*(size_t)bm->pitch, bm->width);
    return 0;
}

static int inspect_glyph(FT_Library library, const char *path, struct glyph_result *out)
{
    FT_Face face = NULL;
    FT_Error err = FT_New_Face(library, path, 0, &face);
    if (err) { fprintf(stderr, "FT_New_Face: %d\n", err); return 1; }
    int rc = render_face(face, out);
    FT_Done_Face(face);
    return rc;
}

static void *allocate(FT_Memory memory, long size)
{
    (void)memory;
    return size > 0 ? malloc((size_t)size) : NULL;
}
static void release(FT_Memory memory, void *block)
{
    (void)memory;
    free(block);
}
static void *resize(FT_Memory memory, long old_size, long new_size, void *block)
{
    (void)memory; (void)old_size;
    return new_size > 0 ? realloc(block, (size_t)new_size) : NULL;
}

/* Les flux gzip/bzip2 de FreeType sont explicites ; FT_New_Face seul
 * ne reconnaît pas un TTF compressé comme un PCF compressé. */
static int inspect_compressed(FT_Library library, const char *path, int bzip2,
                              struct glyph_result *out)
{
    FILE *f = fopen(path, "rb");
    long length = 0;
    unsigned char *data = NULL;
    int rc = 1;
    struct FT_MemoryRec_ memory = { NULL, allocate, release, resize };
    FT_StreamRec source, stream;
    FT_Open_Args args;
    FT_Face face = NULL;
    FT_Error err;
    if (!f) return 1;
    if (fseek(f,0,SEEK_END) || (length=ftell(f)) <= 0 ||
        length > 16*1024*1024 || fseek(f,0,SEEK_SET)) goto done;
    data = (unsigned char *)malloc((size_t)length);
    if (!data || fread(data,1,(size_t)length,f) != (size_t)length) goto done;
    memset(&source,0,sizeof source);
    memset(&stream,0,sizeof stream);
    memset(&args,0,sizeof args);
    source.base=data; source.size=(unsigned long)length; source.memory=&memory;
    err = bzip2 ? FT_Stream_OpenBzip2(&stream,&source) : FT_Stream_OpenGzip(&stream,&source);
    if (err) { fprintf(stderr,"Flux compressé: %d\n",err); goto done; }
    args.flags=FT_OPEN_STREAM; args.stream=&stream;
    err=FT_Open_Face(library,&args,0,&face);
    if (err) { fprintf(stderr,"FT_Open_Face flux: %d\n",err); goto done; }
    rc=render_face(face,out);
    FT_Done_Face(face);
done:
    fclose(f);
    free(data);
    return rc;
}

static int inspect_color(FT_Library library, const char *path)
{
    FT_Face face = NULL;
    int rc = 1;
    FT_Bitmap *bm = NULL;
    uLong crc = 0;
    unsigned opaque = 0, colored = 0;
    if (FT_New_Face(library, path, 0, &face)) goto done;
    if (face->num_fixed_sizes < 1 || FT_Select_Size(face, 0) ||
        !FT_Get_Char_Index(face, 0x1f600) ||
        FT_Load_Char(face, 0x1f600, FT_LOAD_COLOR | FT_LOAD_RENDER)) goto done;
    bm = &face->glyph->bitmap;
    if (bm->pixel_mode != FT_PIXEL_MODE_BGRA || !bm->buffer ||
        !bm->width || !bm->rows || bm->pitch < (int)(bm->width*4)) goto done;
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
        int error = i <= 3 ? inspect_compressed(library, argv[i], i == 3, &got) : inspect_glyph(library, argv[i], &got);
        if (error ||
            expected.width != got.width || expected.rows != got.rows ||
            expected.advance != got.advance || expected.crc != got.crc)
            { fprintf(stderr,"Glyphes différents, format %d\n",i); return 3; }
    }
    if (inspect_color(library, argv[5])) return 4;
    printf("FreeType 2.15.0 / zlib %s : TTF, gzip, bzip2, WOFF2 glyphes identiques CRC %08lx\n",
           zlibVersion(), (unsigned long)expected.crc);
    FT_Done_FreeType(library);
    return 0;
}
