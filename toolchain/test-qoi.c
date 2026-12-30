/* SPDX-License-Identifier: MIT */
#include "ps4kit_qoi.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    // One RGB pixel generated independently of the QOI implementation.
    const unsigned char fixture[] = {
        'q','o','i','f', 0,0,0,1, 0,0,0,1, 3,0,
        0xfe,12,34,56, 0,0,0,0,0,0,0,1
    };
    const unsigned char rgb[] = {12,34,56};
    Ps4KitQoiImage image = ps4_kit_qoi_decode(fixture, sizeof(fixture), 0, 3);
    assert(image.status == PS4_KIT_QOI_OK && image.decoded_bytes == 3);
    assert(image.desc.width == 1 && image.desc.height == 1 &&
           memcmp(image.pixels, rgb, 3) == 0);
    ps4_kit_qoi_release(&image);
    ps4_kit_qoi_release(&image);
    assert(!image.pixels && !image.decoded_bytes);

    const unsigned char rgba[] = {1,2,3,255, 1,2,3,255, 40,50,60,30, 0,10,20,1};
    const qoi_desc desc = {2,2,4,0};
    int encoded_size = 0;
    void *encoded = qoi_encode(rgba, &desc, &encoded_size);
    assert(encoded && encoded_size > 22);
    image = ps4_kit_qoi_decode(encoded, (size_t)encoded_size, 4, sizeof(rgba));
    assert(image.status == PS4_KIT_QOI_OK && image.decoded_bytes == sizeof(rgba));
    assert(memcmp(image.pixels, rgba, sizeof(rgba)) == 0);
    ps4_kit_qoi_release(&image);
    const unsigned char expected_rgb[] = {1,2,3,1,2,3,40,50,60,0,10,20};
    image = ps4_kit_qoi_decode(encoded, (size_t)encoded_size, 3, sizeof(expected_rgb));
    assert(image.status == PS4_KIT_QOI_OK && image.decoded_bytes == sizeof(expected_rgb));
    assert(memcmp(image.pixels, expected_rgb, sizeof(expected_rgb)) == 0);
    ps4_kit_qoi_release(&image);
    image = ps4_kit_qoi_decode(encoded, (size_t)encoded_size, 4, sizeof(rgba)-1);
    assert(image.status == PS4_KIT_QOI_BUDGET_EXCEEDED && !image.pixels);
    free(encoded);

    unsigned char bad[sizeof(fixture)];
    memcpy(bad, fixture, sizeof(bad)); bad[0]='x';
    assert(ps4_kit_qoi_decode(bad,sizeof(bad),0,3).status == PS4_KIT_QOI_INVALID_FORMAT);
    memcpy(bad, fixture, sizeof(bad)); bad[sizeof(bad)-1]=0;
    assert(ps4_kit_qoi_decode(bad,sizeof(bad),0,3).status == PS4_KIT_QOI_INVALID_FORMAT);
    memcpy(bad, fixture, sizeof(bad)); bad[14]=0xff; // RGBA op lacks a fourth byte.
    assert(ps4_kit_qoi_decode(bad,sizeof(bad),0,4).status == PS4_KIT_QOI_INVALID_FORMAT);
    memcpy(bad, fixture, sizeof(bad)); bad[14]=0xc1; // run of two pixels, header says one.
    assert(ps4_kit_qoi_decode(bad,sizeof(bad),0,3).status == PS4_KIT_QOI_INVALID_FORMAT);
    memcpy(bad, fixture, sizeof(bad)); bad[14]=0x00; // one index then extraneous chunks.
    assert(ps4_kit_qoi_decode(bad,sizeof(bad),0,3).status == PS4_KIT_QOI_INVALID_FORMAT);
    assert(ps4_kit_qoi_decode(fixture,sizeof(fixture),2,3).status == PS4_KIT_QOI_INVALID_ARGUMENT);
    assert(ps4_kit_qoi_decode(fixture,sizeof(fixture)-1,0,3).status == PS4_KIT_QOI_INVALID_FORMAT);
    puts("QOI RGB/RGBA, roundtrip et refus structure/budget : OK");
    return 0;
}
