// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <string.h>

// Une instance par clavier. Conserver les codes physiques séparés du texte.
typedef struct {
    uint16_t keys[32];
    uint32_t count, modifiers, locks;
} Ps4KitKeys;

typedef struct {
    Ps4KitKeys pressed, released;
} Ps4KitKeyChanges;

static inline int ps4_kit_key_down(const Ps4KitKeys *state, uint16_t key)
{
    if (!state || state->count > 32 || !key) return 0;
    for (uint32_t i = 0; i < state->count; ++i)
        if (state->keys[i] == key) return 1;
    return 0;
}

// active = 0 à la perte de focus ou à la déconnexion. Les entrées invalides
// ne modifient ni l’état précédent ni les sorties. Aucun stockage global.
static inline int ps4_kit_update_keys(Ps4KitKeys *state, Ps4KitKeyChanges *changes,
                                      int active, const uint16_t *keys, int32_t count,
                                      uint32_t modifiers, uint32_t locks)
{
    if (!state || !changes || state->count > 32) return 0;
    Ps4KitKeys next;
    memset(&next, 0, sizeof(next));
    if (active) {
        if (count < 0 || count > 32 || (count && !keys)) return 0;
        next.modifiers = modifiers;
        next.locks = locks;
        for (int32_t i = 0; i < count; ++i)
            if (keys[i] && !ps4_kit_key_down(&next, keys[i]))
                next.keys[next.count++] = keys[i];
    }
    memset(changes, 0, sizeof(*changes));
    changes->pressed.modifiers = next.modifiers;
    changes->pressed.locks = next.locks;
    changes->released.modifiers = state->modifiers;
    changes->released.locks = state->locks;
    for (uint32_t i = 0; i < next.count; ++i)
        if (!ps4_kit_key_down(state, next.keys[i]))
            changes->pressed.keys[changes->pressed.count++] = next.keys[i];
    for (uint32_t i = 0; i < state->count; ++i)
        if (!ps4_kit_key_down(&next, state->keys[i]))
            changes->released.keys[changes->released.count++] = state->keys[i];
    *state = next;
    return 1;
}
