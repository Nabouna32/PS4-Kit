/* SPDX-License-Identifier: MIT */
#include <mpg123.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "mpg123-silence.h"

int main(void)
{
    int error = 0, rc = 0, channels = 0, encoding = 0, peak = 0;
    long rate = 0;
    size_t total = 0, used = 0;
    int16_t pcm[4096];
    if (mpg123_init() != MPG123_OK) return 1;
    mpg123_handle *decoder = mpg123_new(NULL, &error);
    if (!decoder) return 2;
    if (mpg123_format_none(decoder) != MPG123_OK ||
        mpg123_format(decoder, 48000, MPG123_MONO, MPG123_ENC_SIGNED_16) != MPG123_OK ||
        mpg123_open_feed(decoder) != MPG123_OK ||
        mpg123_feed(decoder, fixture_mp3, fixture_mp3_len) != MPG123_OK) return 3;
    for (unsigned i = 0; i < 32; ++i) {
        rc = mpg123_read(decoder, (unsigned char *)pcm, sizeof(pcm), &used);
        if (rc == MPG123_NEW_FORMAT &&
            (mpg123_getformat(decoder, &rate, &channels, &encoding) != MPG123_OK ||
             rate != 48000 || channels != 1 || encoding != MPG123_ENC_SIGNED_16)) return 4;
        if (used % sizeof(int16_t)) return 5;
        for (size_t j = 0; j < used / sizeof(int16_t); ++j) {
            int value = pcm[j];
            if (value < 0) value = -value;
            if (value > peak) peak = value;
        }
        total += used;
        if (rc == MPG123_NEED_MORE || rc == MPG123_DONE) break;
        if (rc != MPG123_OK && rc != MPG123_NEW_FORMAT) return 6;
    }
    mpg123_delete(decoder);
    mpg123_exit();
    printf("rate=%ld channels=%d encoding=%d decoded=%zu peak=%d status=%d\n",
           rate, channels, encoding, total, peak, rc);
    return !(total == 19200 && rate == 48000 && channels == 1 && peak == 0 &&
             (rc == MPG123_DONE || rc == MPG123_NEED_MORE));
}
