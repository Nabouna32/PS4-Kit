// SPDX-License-Identifier: MIT
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>
#include <png.h>
#include <ft2build.h>
#include FT_FREETYPE_H

enum { SIDE = 64, PIXELS = SIDE * SIDE };

static int fits(unsigned width, unsigned height)
{
    return width && height && width <= PIXELS / height;
}

static int read_png(const void *data, size_t size, unsigned char *out)
{
    png_image image = {.version = PNG_IMAGE_VERSION};
    int ok = png_image_begin_read_from_memory(&image, data, size);
    image.format = PNG_FORMAT_GRAY;
    ok = ok && fits(image.width, image.height) &&
         png_image_finish_read(&image, NULL, out, 0, NULL);
    png_image_free(&image);
    return ok;
}

struct Error {
    struct jpeg_error_mgr base;
    jmp_buf jump;
};

static void reject(j_common_ptr c)
{
    longjmp(((struct Error *)c->err)->jump, 1);
}

static int decode(struct jpeg_decompress_struct *d, struct Error *error,
                  unsigned char *data, unsigned long size, unsigned char *out)
{
    if (setjmp(error->jump))
        return 0;
    jpeg_create_decompress(d);
    jpeg_mem_src(d, data, size);
    if (jpeg_read_header(d, TRUE) != JPEG_HEADER_OK || !fits(d->image_width, d->image_height))
        return 0;
    d->out_color_space = JCS_GRAYSCALE;
    if (!jpeg_start_decompress(d))
        return 0;
    while (d->output_scanline < d->output_height) {
        JSAMPROW row = out + d->output_scanline * d->output_width;
        if (jpeg_read_scanlines(d, &row, 1) != 1)
            return 0;
    }
    return jpeg_finish_decompress(d) && !error->base.num_warnings;
}

static int read_jpeg(unsigned char *data, unsigned long size, unsigned char *out)
{
    struct jpeg_decompress_struct d = {0};
    struct Error error;
    d.err = jpeg_std_error(&error.base);
    error.base.error_exit = reject;
    int ok = decode(&d, &error, data, size, out);
    jpeg_destroy_decompress(&d);
    return ok;
}

int main(int argc, char **argv)
{
    assert(argc == 2 && !fits(0, SIDE) && !fits(SIDE, 0) && !fits(~0u, ~0u));
    unsigned char src[PIXELS + SIDE] = {0}, out[PIXELS], png[2 * PIXELS];
    for (int i = 0; i < PIXELS; ++i)
        src[i] = (i % SIDE * 3 + i / SIDE) ^ (i % 7);
    png_image image = {.version = PNG_IMAGE_VERSION, .width = SIDE, .height = SIDE,
                       .format = PNG_FORMAT_GRAY};
    png_alloc_size_t length = sizeof(png);
    assert(png_image_write_to_memory(&image, png, &length, 0, src, 0, NULL));
    assert(read_png(png, length, out) && !memcmp(src, out, PIXELS));
    assert(!read_png(png, length / 2, out));
    size_t png_size = length;
    image.height++;
    length = sizeof(png);
    assert(png_image_write_to_memory(&image, png, &length, 0, src, 0, NULL));
    assert(!read_png(png, length, out));
    png_image_free(&image);

    struct jpeg_compress_struct c = {0};
    struct jpeg_error_mgr error;
    c.err = jpeg_std_error(&error);
    jpeg_create_compress(&c);
    unsigned char *jpeg = NULL;
    unsigned long size = 0;
    jpeg_mem_dest(&c, &jpeg, &size);
    c.image_width = c.image_height = SIDE;
    c.input_components = 1;
    c.in_color_space = JCS_GRAYSCALE;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, 95, TRUE);
    jpeg_start_compress(&c, TRUE);
    while (c.next_scanline < SIDE) {
        JSAMPROW row = src + c.next_scanline * SIDE;
        assert(jpeg_write_scanlines(&c, &row, 1) == 1);
    }
    jpeg_finish_compress(&c);
    jpeg_destroy_compress(&c);
    memset(out, 0, sizeof(out));
    assert(read_jpeg(jpeg, size, out));
    int peak = 0;
    for (int i = 0; i < PIXELS; ++i) {
        int delta = abs(src[i] - out[i]);
        if (delta > peak)
            peak = delta;
    }
    assert(peak <= 12 && !read_jpeg(jpeg, 2, out) && !read_jpeg(jpeg, size - 2, out));
    free(jpeg);

    FT_Library library;
    FT_Face face;
    assert(!FT_Init_FreeType(&library));
    assert(FT_New_Memory_Face(library, png, 8, 0, &face));
    assert(!FT_New_Face(library, argv[1], 0, &face));
    assert(!FT_Set_Pixel_Sizes(face, 0, 32));
    assert(!FT_Get_Char_Index(face, 0x10ffff));
    assert(FT_Get_Char_Index(face, 0xe9) && !FT_Load_Char(face, 0xe9, FT_LOAD_RENDER));
    FT_Bitmap bitmap = face->glyph->bitmap;
    assert(bitmap.buffer && fits(bitmap.width, bitmap.rows));
    printf("PNG=%zu JPEG=%lu peak=%d U+00E9=%ux%u\n", png_size, size, peak,
           bitmap.width, bitmap.rows);
    assert(!FT_Done_Face(face));
    assert(!FT_Done_FreeType(library));
}
