// SPDX-License-Identifier: MIT
#include <ps4-kit/pad_sensors.h>
#include <assert.h>

int main(void)
{
    Ps4KitPadContact c[2] = {{0, 0, 0}, {65534, 65534, 255}};
    assert(ps4_kit_touch_status(0, NULL, 0, 0) == PS4_KIT_TOUCH_VALID);
    assert(ps4_kit_touch_status(1, NULL, 2, 2) == PS4_KIT_TOUCH_INVALID);
    assert(ps4_kit_touch_status(2, c, 65535, 65535) == PS4_KIT_TOUCH_VALID);
    assert(ps4_kit_touch_status(3, c, 65535, 65535) == PS4_KIT_TOUCH_INVALID);
    assert(ps4_kit_touch_status(2, c, 65534, 65535) == PS4_KIT_TOUCH_INVALID);
    assert(ps4_kit_touch_status(2, c, 0, 65535) == PS4_KIT_TOUCH_NO_BOUNDS);
    c[1].id = 0;
    assert(ps4_kit_touch_status(2, c, 0, 0) == PS4_KIT_TOUCH_INVALID);
    // Chaque configuration de bits est traitée avant toute opération flottante.
    const uint32_t patterns[] = {0, 0x80000000u, 1, 0x807fffffu, 0x7f7fffffu,
                                 0xff7fffffu, 0x7f800000u, 0xff800000u,
                                 0x7fc00000u, 0x7f800001u};
    for (unsigned i = 0; i < sizeof(patterns)/sizeof(patterns[0]); ++i) {
        float v[4] = {0, 0, 0, 0};
        memcpy(&v[2], &patterns[i], sizeof(float));
        int expected = i < 2 ? 0 : i < 6 ? 1 : -1;
        assert(ps4_kit_motion_status(v, 3) == expected);
        assert(ps4_kit_motion_status(v, 4) == expected);
    }
    assert(ps4_kit_motion_status(NULL, 3) == -1);
    float v[4] = {0, 0, 0, 0};
    assert(ps4_kit_motion_status(v, 2) == -1);
    assert(ps4_kit_motion_status(v, 5) == -1);
    return 0;
}
