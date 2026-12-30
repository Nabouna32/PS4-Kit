/* SPDX-License-Identifier: MIT */
#define QOI_IMPLEMENTATION
#include "ps4kit_qoi.h"
#undef QOI_IMPLEMENTATION
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read_be32(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

Ps4KitQoiImage ps4_kit_qoi_decode(const void *data, size_t size, int channels,
                                size_t max_decoded_bytes)
{
    Ps4KitQoiImage result = {0};
    result.status = PS4_KIT_QOI_INVALID_ARGUMENT;
    if (!data || !max_decoded_bytes || size > INT_MAX ||
        (channels != 0 && channels != 3 && channels != 4))
        return result;

    const unsigned char *bytes = (const unsigned char *)data;
    static const unsigned char end_marker[8] = {0,0,0,0,0,0,0,1};
    result.status = PS4_KIT_QOI_INVALID_FORMAT;
    if (size < 22 || memcmp(bytes, "qoif", 4) != 0 ||
        memcmp(bytes + size - 8, end_marker, sizeof(end_marker)) != 0)
        return result;
    const uint32_t width = read_be32(bytes + 4);
    const uint32_t height = read_be32(bytes + 8);
    if (!width || !height || (bytes[12] != 3 && bytes[12] != 4) || bytes[13] > 1)
        return result;
    const uint32_t out_channels = (uint32_t)(channels ? channels : bytes[12]);
    const uint64_t pixel_count = (uint64_t)width * height;
    if (pixel_count > max_decoded_bytes / out_channels ||
        pixel_count > INT_MAX / out_channels) {
        result.status = PS4_KIT_QOI_BUDGET_EXCEEDED;
        return result;
    }

    /* Le décodeur de référence accepte un flux épuisé. Vérifier la
     * fermeture des opérations et le nombre exact de pixels avant allocation. */
    size_t pos = 14;
    const size_t end = size - 8;
    uint64_t seen = 0;
    while (pos < end && seen < pixel_count) {
        const unsigned char op = bytes[pos++];
        size_t extra = 0;
        uint64_t run = 1;
        if (op == 0xfe) extra = 3;
        else if (op == 0xff) extra = 4;
        else if ((op & 0xc0) == 0x80) extra = 1;
        else if ((op & 0xc0) == 0xc0) run += op & 0x3f;
        if (extra > end - pos || run > pixel_count - seen)
            return result;
        pos += extra;
        seen += run;
    }
    if (seen != pixel_count || pos != end)
        return result;

    qoi_desc decoded = {0};
    void *pixels = qoi_decode(data, (int)size, &decoded, channels);
    if (!pixels) {
        result.status = PS4_KIT_QOI_DECODE_FAILED;
        return result;
    }
    if (decoded.width != width || decoded.height != height ||
        decoded.channels != bytes[12] || decoded.colorspace != bytes[13]) {
        free(pixels);
        result.status = PS4_KIT_QOI_DECODE_FAILED;
        return result;
    }
    result.status = PS4_KIT_QOI_OK;
    result.desc = decoded;
    result.pixels = pixels;
    result.decoded_bytes = (size_t)pixel_count * out_channels;
    return result;
}

void ps4_kit_qoi_release(Ps4KitQoiImage *image)
{
    if (!image) return;
    free(image->pixels);
    memset(image, 0, sizeof(*image));
    image->status = PS4_KIT_QOI_INVALID_ARGUMENT;
}
