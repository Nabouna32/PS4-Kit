/* SPDX-License-Identifier: MIT */
#include <png.h>
#include <zlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    enum { width = 17, height = 11 };
    unsigned char pixels[width * height * 4], decoded[sizeof pixels];
    png_image writer, reader;
    png_alloc_size_t size = 0;
    void *encoded = NULL;
    int status = 1;
    memset(&writer, 0, sizeof writer);
    memset(&reader, 0, sizeof reader);
    if (png_access_version_number() != 10659 ||
        strcmp(zlibVersion(), ZLIB_VERSION) != 0)
        return 2;
    for (unsigned i = 0; i < width * height; ++i) {
        pixels[4*i] = (unsigned char)(i*11u);
        pixels[4*i+1] = (unsigned char)(i*17u);
        pixels[4*i+2] = (unsigned char)(i*23u);
        pixels[4*i+3] = (unsigned char)(i*3u);
    }
    writer.version = PNG_IMAGE_VERSION;
    writer.width = width;
    writer.height = height;
    writer.format = PNG_FORMAT_RGBA;
    if (!png_image_write_to_memory(&writer, NULL, &size, 0, pixels, 0, NULL) || !size)
        goto done;
    encoded = malloc(size);
    if (!encoded || !png_image_write_to_memory(&writer, encoded, &size, 0, pixels, 0, NULL))
        goto done;
    reader.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&reader, encoded, size) ||
        reader.width != width || reader.height != height)
        goto done;
    reader.format = PNG_FORMAT_RGBA;
    if (PNG_IMAGE_SIZE(reader) != sizeof decoded ||
        !png_image_finish_read(&reader, NULL, decoded, 0, NULL) ||
        memcmp(decoded, pixels, sizeof pixels))
        goto done;
    printf("libpng 1.6.59 / zlib %s : RGBA %d x %d, PNG %zu octets, pixels exacts, CRC %08lx\n",
           zlibVersion(), width, height, (size_t)size,
           (unsigned long)crc32(0, decoded, sizeof decoded));
    status = 0;
done:
    if (status) fprintf(stderr, "PNG : %s / %s\n", writer.message, reader.message);
    png_image_free(&writer);
    png_image_free(&reader);
    free(encoded);
    return status;
}
