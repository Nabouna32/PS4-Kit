// SPDX-License-Identifier: MIT
#include <ps4-kit/pad_haptics.h>
#include <assert.h>

int main(void)
{
    uint8_t amplitude = 42;
    const struct { uint32_t bits; int valid; unsigned value; } cases[] = {
        {0x00000000u, 1, 0}, {0x80000000u, 1, 0},
        {0x00000001u, 1, 0}, {0x80000001u, 1, 0},
        {0x3e800000u, 1, 64}, {0x3f000000u, 1, 128},
        {0x3f400000u, 1, 191}, {0x3f7fffffu, 1, 255},
        {0x3f800000u, 1, 255}, {0x40000000u, 1, 255},
        {0xbf800000u, 1, 0}, {0x7f7fffffu, 1, 255},
        {0xff7fffffu, 1, 0}, {0x7f800000u, 0, 42},
        {0xff800000u, 0, 42}, {0x7fc00000u, 0, 42},
        {0x7f800001u, 0, 42}, {0xffc00000u, 0, 42}
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        float value;
        memcpy(&value, &cases[i].bits, sizeof(value));
        amplitude = 42;
        assert(ps4_kit_haptic_amplitude(value, &amplitude) == cases[i].valid);
        assert(amplitude == cases[i].value);
    }
    assert(!ps4_kit_haptic_amplitude(0.5f, NULL));
    assert(ps4_kit_haptic_window(10, 10, 1) == PS4_KIT_HAPTIC_ACTIVE);
    assert(ps4_kit_haptic_window(10, 11, 1) == PS4_KIT_HAPTIC_EXPIRED);
    assert(ps4_kit_haptic_window(10, 9, 1) == PS4_KIT_HAPTIC_CLOCK_INVALID);
    assert(ps4_kit_haptic_window(10, 10, 0) == PS4_KIT_HAPTIC_EXPIRED);
    assert(ps4_kit_haptic_window(UINT64_MAX - 2, UINT64_MAX, 3) == PS4_KIT_HAPTIC_ACTIVE);
    assert(ps4_kit_haptic_window(UINT64_MAX - 2, UINT64_MAX, 2) == PS4_KIT_HAPTIC_EXPIRED);
    assert(ps4_kit_haptic_window(UINT64_MAX, 0, 2) == PS4_KIT_HAPTIC_CLOCK_INVALID);
    return 0;
}
