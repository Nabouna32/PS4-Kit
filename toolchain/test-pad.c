// SPDX-License-Identifier: MIT
#include <ps4-kit/pad.h>
#include <assert.h>

static void transitions(void)
{
    Ps4KitPadSnapshot state = {0, 0, {0, 0, 0, 0}, 0, 0};
    Ps4KitPadSnapshot other = state;
    Ps4KitPadChanges changes;
    const uint8_t axes[] = {0, 128, 255, 127};
    assert(ps4_kit_pad_update(&state, &changes, 0, 0, NULL, 1));
    assert(!changes.connected && !changes.disconnected && !changes.pressed && !changes.released);
    assert(ps4_kit_pad_update(&state, &changes, 1, 0x11u, axes, 2));
    assert(changes.connected && changes.pressed == 0x11u && !changes.released);
    assert(memcmp(state.axes, axes, sizeof(axes)) == 0);
    assert(ps4_kit_pad_update(&state, &changes, 1, 0x11u, axes, 2));
    assert(!changes.connected && !changes.pressed && !changes.released);
    assert(ps4_kit_pad_update(&state, &changes, 1, 0x12u, axes, 3));
    assert(changes.pressed == 2 && changes.released == 1);

    const Ps4KitPadSnapshot before = state;
    const Ps4KitPadChanges before_changes = changes;
    assert(!ps4_kit_pad_update(&state, &changes, 1, 0, axes, 2));
    assert(!ps4_kit_pad_update(&state, &changes, 1, 0, NULL, 4));
    assert(!ps4_kit_pad_update(&state, &changes, 2, 0, axes, 4));
    assert(memcmp(&before, &state, sizeof(state)) == 0);
    assert(memcmp(&before_changes, &changes, sizeof(changes)) == 0);
    assert(!other.active);
    assert(ps4_kit_pad_update(&other, &changes, 1, 0x80u, axes, 10));
    assert(changes.pressed == 0x80u && state.buttons == 0x12u);
    assert(ps4_kit_pad_update(&state, &changes, 0, UINT32_MAX, NULL, 4));
    assert(changes.disconnected && changes.released == 0x12u && !changes.pressed);
    assert(!state.active && !state.buttons && other.active);
    assert(ps4_kit_pad_update(&state, &changes, 0, 0, NULL, 5));
    assert(!changes.disconnected && !changes.released);
    assert(ps4_kit_pad_update(&state, &changes, 1, 0x80u, axes, 6));
    assert(changes.connected && changes.pressed == 0x80u);
}

static void axes(void)
{
    for (unsigned center = 1; center < 255; ++center) {
        const unsigned span = center < 255 - center ? center : 255 - center;
        for (unsigned test = 0; test < 3; ++test) {
            const unsigned dz = test == 0 ? 0 : test == 1 ? span / 2 : span - 1;
            int16_t prev = -32767;
            for (unsigned raw = 0; raw < 256; ++raw) {
                int16_t value = 32767;
                assert(ps4_kit_pad_axis((uint8_t)raw, (uint8_t)center, dz, &value));
                assert(value >= -32767 && value >= prev);
                if (raw == 0) assert(value == -32767);
                if (raw == 255) assert(value == 32767);
                if (raw >= center - dz && raw <= center + dz) assert(value == 0);
                if (raw < center - dz) assert(value < 0);
                if (raw > center + dz) assert(value > 0);
                prev = value;
            }
        }
    }
    int16_t untouched = 123;
    assert(!ps4_kit_pad_axis(128, 0, 5, &untouched));
    assert(!ps4_kit_pad_axis(128, 255, 5, &untouched));
    assert(!ps4_kit_pad_axis(128, 128, 127, &untouched));
    assert(!ps4_kit_pad_axis(128, 128, 5, NULL));
    assert(untouched == 123);
}

int main(void)
{
    transitions();
    axes();
    return 0;
}
