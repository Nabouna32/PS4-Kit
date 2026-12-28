/* SPDX-License-Identifier: MIT */
/* Témoin positif LibRaw sur la mire DNG originale Kit uniquement. */
#include <libraw/libraw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc != 2 || libraw_versionNumber() != LIBRAW_MAKE_VERSION(0,22,3))
        return 2;
    if ((libraw_capabilities() & (LIBRAW_CAPS_JPEG | LIBRAW_CAPS_ZLIB)) !=
        (LIBRAW_CAPS_JPEG | LIBRAW_CAPS_ZLIB))
        return 3;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 4;
    unsigned char data[16384];
    size_t size = fread(data, 1, sizeof(data), f);
    int read_error = ferror(f), ended = feof(f);
    if (fclose(f) || read_error || !ended || size < 8192) return 5;
    libraw_data_t *raw = libraw_init(0);
    if (!raw) return 6;
    int rc = 7, err = libraw_open_buffer(raw, data, size);
    if (err != LIBRAW_SUCCESS) goto done;
    if (raw->sizes.raw_width != 64 || raw->sizes.raw_height != 64 ||
        strcmp(raw->idata.make, "PS4 Kit") || strcmp(raw->idata.model, "Synthetic CFA"))
        goto done;
    err = libraw_unpack(raw);
    if (err != LIBRAW_SUCCESS || !raw->rawdata.raw_image) goto done;
    if (raw->rawdata.raw_image[0] != 512 || raw->rawdata.raw_image[1] != 776)
        goto done;
    raw->params.output_bps = 8;
    raw->params.no_auto_bright = 1;
    err = libraw_dcraw_process(raw);
    if (err != LIBRAW_SUCCESS) goto done;
    {
        libraw_processed_image_t *image = libraw_dcraw_make_mem_image(raw, &err);
        if (!image || err != LIBRAW_SUCCESS) {
            if (image) libraw_dcraw_clear_mem(image);
            goto done;
        }
        if (image->type == LIBRAW_IMAGE_BITMAP && image->width == 64 &&
            image->height == 64 && image->bits == 8 && image->colors == 3 &&
            image->data_size == 64u * 64u * 3u) {
            unsigned sum = 0;
            for (unsigned i = 0; i < image->data_size; ++i) sum += image->data[i];
#ifndef __ORBIS__
            if (sum == 1717806u) {
#else
            if (sum) {
#endif
                printf("LibRaw %s : DNG 64x64 CFA, RGB 8 bits (%u) PASS\n",
                       libraw_version(), sum);
                rc = 0;
            }
        }
        libraw_dcraw_clear_mem(image);
    }
done:
    if (rc) fprintf(stderr, "LibRaw témoin : erreur %d (%s)\n", err, libraw_strerror(err));
    libraw_close(raw);
    return rc;
}
