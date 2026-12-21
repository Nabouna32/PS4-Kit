// SPDX-License-Identifier: MIT
#include <ps4-kit/keyboard.h>
#include <assert.h>

#ifdef __ORBIS__
#include <orbis/Keyboard.h>
#include <orbis/Pad.h>
#include <stddef.h>

#ifdef __cplusplus
#define CHECK static_assert
#else
#define CHECK _Static_assert
#endif
CHECK(sizeof(OrbisKeyboardData) == 96, "OpenOrbis 0.5.4");
CHECK(offsetof(OrbisKeyboardData, keycodes) == 32, "OpenOrbis 0.5.4");
CHECK(sizeof(OrbisKeyboardKey2Char) == 20, "OpenOrbis 0.5.4");

// Contrôle des types déclarés et des imports uniquement. Aucun appel natif.
int32_t (*volatile init_keyboard)(void) = sceKeyboardInit;
int32_t (*volatile open_keyboard)(int32_t, int32_t, int32_t, void *) = sceKeyboardOpen;
int32_t (*volatile read_keyboard)(int32_t, OrbisKeyboardData *) = sceKeyboardReadState;
int32_t (*volatile close_keyboard)(int32_t) = sceKeyboardClose;
int32_t (*volatile translate_key)(int32_t, bool, int32_t, int32_t, int32_t,
                                  OrbisKeyboardKey2Char *) = sceKeyboardGetKey2Char;
int32_t (*volatile init_pad)(void) = scePadInit;
#endif

int main(void)
{
    Ps4KitKeys state;
    Ps4KitKeyChanges delta;
    memset(&state, 0, sizeof(state));
    const uint16_t keys[] = {4, 5, 4, 0};
    assert(ps4_kit_update_keys(&state, &delta, 1, keys, 4, 2, 1));
    assert(delta.pressed.count == 2 && state.modifiers == 2 && state.locks == 1);
    assert(ps4_kit_update_keys(&state, &delta, 1, keys, 4, 0, 0));
    assert(!delta.pressed.count && !delta.released.count && !state.modifiers);
    assert(!ps4_kit_update_keys(&state, &delta, 1, keys, -1, 0, 0));
    assert(!ps4_kit_update_keys(&state, &delta, 1, keys, 33, 0, 0));
    assert(!ps4_kit_update_keys(&state, &delta, 1, NULL, 1, 0, 0));
    assert(state.count == 2);
    assert(ps4_kit_update_keys(&state, &delta, 1, keys, 1, 0, 0));
    assert(delta.released.count == 1 && delta.released.keys[0] == 5);
    assert(ps4_kit_update_keys(&state, &delta, 0, NULL, 0, 0, 0));
    assert(!state.count && delta.released.count == 1 && delta.released.keys[0] == 4);
    assert(ps4_kit_update_keys(&state, &delta, 0, NULL, 0, 0, 0));
    assert(!delta.released.count);
    assert(ps4_kit_update_keys(&state, &delta, 1, keys, 1, 0, 0));
    assert(delta.pressed.count == 1);
    return 0;
}
