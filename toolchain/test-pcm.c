// SPDX-License-Identifier: MIT
#include <ps4-kit/pcm.h>
#include <ps4-kit/mixer.h>

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

int main(void)
{
    int16_t in[256], out[256];
    float samples[256];
    for (int base = -32768; base < 32768; base += 256) {
        for (int i = 0; i < 256; ++i) in[i] = (int16_t)(base + i);
        CHECK(ps4_kit_s16_to_f32(in, 256, samples, 256));
        CHECK(ps4_kit_f32_to_s16(samples, 256, out, 256));
        for (int i = 0; i < 256; ++i) {
            CHECK(samples[i] * 32768 == in[i]);
            CHECK(out[i] == in[i]);
        }
    }
    const float edges[] = {-1, 1, -0.0f, 0x1p-16f, -0x1p-16f, 0x1.fffffep-17f,
                           -0x1.fffffep-17f, 0x1.fffep-1f};
    const int16_t expected[] = {-32768,32767,0,1,-1,0,0,32767};
    CHECK(ps4_kit_f32_to_s16(edges, 8, out, 8));
    for (int i = 0; i < 8; ++i) CHECK(out[i] == expected[i]);
    const Ps4KitMonoVoice voice = {edges, 8, 1, -1};
    CHECK(ps4_kit_mix_stereo(&voice, 1, samples, 8, 8));
    CHECK(ps4_kit_f32_to_s16(samples, 16, out, 16));
    CHECK(out[0] == -32768 && out[1] == 32767 && out[6] == 1 && out[7] == -1);

    const float invalid[] = {__builtin_nanf(""), __builtin_inff(), -__builtin_inff(), 1.1f, -1.1f};
    samples[0] = 0;
    out[0] = out[1] = 42;
    for (int i = 0; i < 5; ++i) {
        samples[1] = invalid[i];
        CHECK(!ps4_kit_f32_to_s16(samples, 2, out, 2));
        CHECK(out[0] == 42 && out[1] == 42);
    }
    CHECK(!ps4_kit_f32_to_s16(edges, 8, out, 7));
    CHECK(!ps4_kit_s16_to_f32(in, 8, samples, 7));
    CHECK(!ps4_kit_s16_to_f32(NULL, 1, samples, 1));
    CHECK(!ps4_kit_f32_to_s16(edges, 1, NULL, 1));
    CHECK(!ps4_kit_s16_to_f32(in, 0, samples, 1));
    CHECK(!ps4_kit_s16_to_f32(in, SIZE_MAX, samples, SIZE_MAX));
    CHECK(!ps4_kit_f32_to_s16(samples, 2, (int16_t *)(void *)(samples + 1), 2));
    CHECK(!ps4_kit_s16_to_f32((int16_t *)(void *)samples, 4, samples + 1, 4));
    CHECK(samples[0] == 0 && out[0] == 42);
    return 0;
}
