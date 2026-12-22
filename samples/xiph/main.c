// SPDX-License-Identifier: MIT
#include <ogg/ogg.h>
#include <vorbis/vorbisenc.h>
#include <vorbis/vorbisfile.h>
#include <opus/opusfile.h>
#include <FLAC/stream_decoder.h>
int main(void)
{
    ogg_sync_state sync;
    if (ogg_sync_init(&sync)) return 1;
    ogg_sync_clear(&sync);
    vorbis_info info;
    vorbis_info_init(&info);
    int status = vorbis_encode_init_vbr(&info, 2, 48000, 0.4f);
    vorbis_info_clear(&info);
    if (status) return 2;
    if (!vorbis_version_string()) return 6;
    int error = 0;
    OpusDecoder* opus = opus_decoder_create(48000, 2, &error);
    if (!opus) return 3;
    opus_decoder_destroy(opus);
    const unsigned char invalid[] = {0, 0, 0, 0};
    OggOpusFile* stream = op_open_memory(invalid, sizeof invalid, &error);
    if (stream) { op_free(stream); return 4; }
    FLAC__StreamDecoder* flac = FLAC__stream_decoder_new();
    if (!flac) return 5;
    FLAC__stream_decoder_delete(flac);
    return 0;
}
