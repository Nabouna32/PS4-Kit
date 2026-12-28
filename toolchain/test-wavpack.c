/* SPDX-License-Identifier: MIT */
#include <wavpack/wavpack.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { FRAMES = 8192, CHANNELS = 2 };
struct memory {
    unsigned char data[262144];
    int64_t size, pos;
    int closed;
};
static struct memory stream;
static int32_t pcm[FRAMES * CHANNELS], decoded[FRAMES * CHANNELS];
static int write_block(void *id, void *data, int32_t count)
{
    struct memory *m = (struct memory *)id;
    if (count < 0 || count > (int64_t)sizeof(m->data) - m->size) return 0;
    memcpy(m->data + m->size, data, (size_t)count);
    m->size += count;
    return 1;
}
static int32_t read_bytes(void *id, void *data, int32_t count)
{
    struct memory *m = (struct memory *)id;
    if (count < 0) return 0;
    if (count > m->size - m->pos) count = (int32_t)(m->size - m->pos);
    memcpy(data, m->data + m->pos, (size_t)count);
    m->pos += count;
    return count;
}
static int64_t get_pos(void *id) { return ((struct memory *)id)->pos; }
static int64_t get_length(void *id) { return ((struct memory *)id)->size; }
static int set_pos_abs(void *id, int64_t pos)
{
    struct memory *m = (struct memory *)id;
    if (pos < 0 || pos > m->size) return -1;
    m->pos = pos;
    return 0;
}
static int set_pos_rel(void *id, int64_t delta, int mode)
{
    int64_t base;
    if (mode == SEEK_SET) base = 0;
    else if (mode == SEEK_CUR) base = get_pos(id);
    else if (mode == SEEK_END) base = get_length(id);
    else return -1;
    if (delta < -base || delta > get_length(id) - base) return -1;
    return set_pos_abs(id, base + delta);
}
static int push_back(void *id, int c)
{
    struct memory *m = (struct memory *)id;
    if (!m->pos || m->data[m->pos - 1] != (unsigned char)c) return EOF;
    --m->pos;
    return c;
}
static int can_seek(void *id) { (void)id; return 1; }
static int close_reader(void *id) { ++((struct memory *)id)->closed; return 0; }

static int run(int dsd)
{
    memset(&stream, 0, sizeof(stream));
    WavpackConfig config;
    memset(&config, 0, sizeof(config));
    config.bits_per_sample = dsd ? 8 : 24;
    config.bytes_per_sample = dsd ? 1 : 3;
    config.qmode = dsd ? QMODE_DSD_MSB_FIRST : 0;
    config.num_channels = CHANNELS;
    const uint32_t rate = dsd ? 352800u : 48000u;
    config.sample_rate = (int32_t)rate;
    config.channel_mask = 3;
    config.block_samples = 1024;
    config.worker_threads = 2;
    uint32_t v = 1;
    for (size_t i = 0; i < FRAMES * CHANNELS; ++i) {
        v = v * 1664525u + 1013904223u;
        pcm[i] = dsd ? (int32_t)(v >> 24) : (int32_t)(v >> 8) - 8388608;
    }
    WavpackContext *enc = WavpackOpenFileOutput(write_block, &stream, NULL);
    if (!enc) return 1;
    if (!WavpackSetConfiguration64(enc, &config, FRAMES, NULL) ||
        !WavpackPackInit(enc) || !WavpackPackSamples(enc, pcm, FRAMES) ||
        !WavpackFlushSamples(enc)) {
        fprintf(stderr, "%s\n", WavpackGetErrorMessage(enc));
        WavpackCloseFile(enc); return 2;
    }
    WavpackCloseFile(enc);
    if (!stream.size) return 3;
    WavpackStreamReader64 reader = {read_bytes, NULL, get_pos, set_pos_abs,
        set_pos_rel, push_back, get_length, can_seek, NULL, close_reader};
    char error[80] = {0};
    WavpackContext *dec = WavpackOpenFileInputEx64(&reader, &stream, NULL, error,
        (dsd ? OPEN_DSD_NATIVE : 0) | (2 << OPEN_THREADS_SHFT), 0);
    if (!dec) { fprintf(stderr, "%s\n", error); return 4; }
    uint32_t n = WavpackUnpackSamples(dec, decoded, FRAMES);
    if (n != FRAMES || memcmp(pcm, decoded, sizeof(pcm)) ||
        WavpackGetNumChannels(dec) != CHANNELS ||
        WavpackGetSampleRate(dec) != rate ||
        WavpackGetNativeSampleRate(dec) != (dsd ? 8 * rate : rate) ||
        !(WavpackGetMode(dec) & MODE_LOSSLESS) || WavpackGetNumErrors(dec)) return 5;
    int seek = WavpackSeekSample64(dec, 4096);
    uint32_t got = seek ? WavpackUnpackSamples(dec, decoded, 16) : 0;
    int match = memcmp(pcm + 4096 * CHANNELS, decoded, 16 * CHANNELS * sizeof(int32_t));
    if (!seek || got != 16 || match) return 6;
    WavpackCloseFile(dec);
    if (stream.closed != 1) return 7;
    printf("%s %u frames %lld bytes exact, seek and close OK\n", dsd ? "DSD" : "PCM", n, (long long)stream.size);
    return 0;
}
int main(void)
{
    if (strcmp(WavpackGetLibraryVersionString(), "5.9.0")) return 1;
    int result = run(0);
    if (!result) result = run(1);
    if (result) return result;
    memset(&stream, 0, sizeof(stream));
    stream.size = 64;
    WavpackStreamReader64 reader = {read_bytes, NULL, get_pos, set_pos_abs,
        set_pos_rel, push_back, get_length, can_seek, NULL, close_reader};
    char error[80] = {0};
    WavpackContext *invalid = WavpackOpenFileInputEx64(&reader, &stream, NULL, error, 0, 0);
    if (invalid) {
        WavpackCloseFile(invalid);
        return 8;
    }
    if (!error[0]) return 9;
    puts("Invalid input refused");
    return 0;
}
