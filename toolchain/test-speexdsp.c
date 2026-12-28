/* SPDX-License-Identifier: MIT */
#include <speex/speex_resampler.h>
#include <speex/speex_echo.h>
#include <speex/speex_preprocess.h>
#include <speex/speex_jitter.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int resample(void)
{
    float in[480] = {0}, out[200] = {0};
    int error = 0;
    SpeexResamplerState *r = speex_resampler_init(1, 48000, 16000, 5, &error);
    if (!r || error != RESAMPLER_ERR_SUCCESS) return 1;
    spx_uint32_t ilen = 480, olen = 200;
    if (speex_resampler_process_float(r, 0, in, &ilen, out, &olen) ||
        ilen != 480 || olen != 160) return 2;
    for (spx_uint32_t i = 0; i < olen; ++i)
        if (out[i] != 0.0f) return 3;
    if (speex_resampler_reset_mem(r)) return 4;
    in[120] = 1.0f;
    ilen = 480; olen = 200;
    if (speex_resampler_process_float(r, 0, in, &ilen, out, &olen) ||
        ilen != 480 || olen != 160) return 5;
    float peak = 0.0f;
    for (spx_uint32_t i = 0; i < olen; ++i) {
        if (!isfinite(out[i])) return 6;
        if (fabsf(out[i]) > peak) peak = fabsf(out[i]);
    }
    const int latency = speex_resampler_get_output_latency(r);
    spx_int16_t silence[480] = {0}, pcm[200] = {0};
    ilen = 480; olen = 200;
    if (speex_resampler_reset_mem(r) ||
        speex_resampler_process_int(r, 0, silence, &ilen, pcm, &olen) ||
        ilen != 480 || olen != 160) return 7;
    for (spx_uint32_t i = 0; i < olen; ++i) if (pcm[i]) return 8;
    speex_resampler_destroy(r);
    printf("resample 480 -> 160 peak=%.8f latency=%d\n", (double)peak, latency);
    return !(fabsf(peak - 0.30733332f) < 0.0001f && latency == 40);
}

static int voice(void)
{
    enum { FRAME = 160 };
    spx_int16_t rec[FRAME] = {0}, play[FRAME] = {0}, out[FRAME] = {0};
    SpeexEchoState *echo = speex_echo_state_init(FRAME, 1600);
    SpeexPreprocessState *pre = speex_preprocess_state_init(FRAME, 16000);
    if (!echo || !pre) return 1;
    int rate = 16000, denoise = 1;
    if (speex_echo_ctl(echo, SPEEX_ECHO_SET_SAMPLING_RATE, &rate) ||
        speex_preprocess_ctl(pre, SPEEX_PREPROCESS_SET_DENOISE, &denoise) ||
        speex_preprocess_ctl(pre, SPEEX_PREPROCESS_SET_ECHO_STATE, echo)) return 2;
    for (int frame = 0; frame < 20; ++frame) {
        speex_echo_cancellation(echo, rec, play, out);
        (void)speex_preprocess_run(pre, out);
        for (int i = 0; i < FRAME; ++i) if (out[i] != 0) return 3;
    }
    speex_preprocess_state_destroy(pre);
    speex_echo_state_destroy(echo);
    puts("echo and preprocessor: 20 silent frames exact");
    return 0;
}

static int jitter(void)
{
    JitterBuffer *jb = jitter_buffer_init(160);
    if (!jb) return 1;
    char a[4] = {1,2,3,4}, b[4] = {5,6,7,8}, data[4] = {0};
    JitterBufferPacket p1 = {a, sizeof(a), 0, 160, 1, 0};
    JitterBufferPacket p2 = {b, sizeof(b), 160, 160, 2, 0};
    JitterBufferPacket out = {data, sizeof(data), 0, 0, 0, 0};
    jitter_buffer_put(jb, &p2);
    jitter_buffer_put(jb, &p1);
    spx_int32_t offset = -1;
    if (jitter_buffer_get(jb, &out, 160, &offset) != JITTER_BUFFER_OK ||
        out.timestamp != 0 || out.len != 4 || memcmp(out.data, a, 4)) return 2;
    jitter_buffer_tick(jb);
    out.len = sizeof(data);
    if (jitter_buffer_get(jb, &out, 160, &offset) != JITTER_BUFFER_OK ||
        out.timestamp != 160 || out.len != 4 || memcmp(out.data, b, 4)) return 3;
    jitter_buffer_destroy(jb);
    puts("jitter: reordered two packets exactly");
    return 0;
}

int main(void)
{
    int rc = resample();
    if (rc) return 10 + rc;
    rc = voice();
    if (rc) return 20 + rc;
    rc = jitter();
    return rc ? 30 + rc : 0;
}
