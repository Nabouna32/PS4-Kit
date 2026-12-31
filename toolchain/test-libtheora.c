// SPDX-License-Identifier: MIT
#include <theora/theoraenc.h>
#include <theora/theoradec.h>
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

int main(void)
{
    th_info info, decoded;
    th_comment comment, decoded_comment;
    th_info_init(&info);
    th_info_init(&decoded);
    th_comment_init(&comment);
    th_comment_init(&decoded_comment);
    info.frame_width = info.frame_height = 32;
    info.pic_width = info.pic_height = 32;
    info.fps_numerator = 25;
    info.fps_denominator = 1;
    info.aspect_numerator = info.aspect_denominator = 1;
    info.pixel_fmt = TH_PF_420;
    info.colorspace = TH_CS_UNSPECIFIED;
    info.quality = 48;
    th_enc_ctx *enc = th_encode_alloc(&info);
    assert(enc != NULL);
    th_setup_info *setup = NULL;
    ogg_packet packet;
    unsigned headers = 0;
    int result;
    while ((result = th_encode_flushheader(enc, &comment, &packet)) > 0) {
        assert(th_decode_headerin(&decoded, &decoded_comment, &setup, &packet) > 0);
        ++headers;
    }
    assert(result == 0 && headers == 3 && setup != NULL);
    assert(decoded.pic_width == 32 && decoded.pic_height == 32 && decoded.pixel_fmt == TH_PF_420);
    th_dec_ctx *dec = th_decode_alloc(&decoded, setup);
    assert(dec != NULL);
    th_setup_free(setup);

    // Mire YUV synthétique originale : deux zones de luminance et chroma fixe.
    unsigned char y[32 * 32], u[16 * 16], v[16 * 16];
    for (unsigned row = 0; row < 32; ++row)
        for (unsigned col = 0; col < 32; ++col)
            y[row * 32 + col] = col < 16 ? 64 : 160;
    for (unsigned i = 0; i < sizeof(u); ++i) {
        u[i] = 96;
        v[i] = 160;
    }
    th_ycbcr_buffer frame = {{32, 32, 32, y}, {16, 16, 16, u}, {16, 16, 16, v}};
    assert(th_encode_ycbcr_in(enc, frame) == 0);
    assert(th_encode_packetout(enc, 1, &packet) > 0 && packet.bytes > 0);
    ogg_int64_t position = -1;
    assert(th_decode_packetin(dec, &packet, &position) == 0);
    th_ycbcr_buffer out;
    assert(th_decode_ycbcr_out(dec, out) == 0);
    assert(out[0].width == 32 && out[0].height == 32 &&
           out[1].width == 16 && out[1].height == 16);
    assert(abs((int)out[0].data[8 * out[0].stride + 8] - 64) <= 16);
    assert(abs((int)out[0].data[8 * out[0].stride + 24] - 160) <= 16);
    assert(abs((int)out[1].data[4 * out[1].stride + 4] - 96) <= 16);
    assert(abs((int)out[2].data[4 * out[2].stride + 4] - 160) <= 16);
    th_decode_free(dec);
    th_encode_free(enc);
    th_comment_clear(&decoded_comment);
    th_comment_clear(&comment);
    th_info_clear(&decoded);
    th_info_clear(&info);
    return 0;
}
