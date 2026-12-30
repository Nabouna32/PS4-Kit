// SPDX-License-Identifier: MIT
#pragma once
#include <ps4-kit/mouse.h>
#include <string.h>

// Préserve les transitions d'un flux de relevés souris : une instance par
// souris/contexte utilisateur. Les boutons sont des bits opaques, le mapping
// et les coordonnées écran appartiennent au consommateur. Le numéro de séquence
// strictement croissant est fourni par celui-ci, sans interpréter record.timestamp.
typedef struct {
    uint64_t sequence;
    uint32_t buttons;
    uint8_t seen, active;
} Ps4KitMouseSnapshot;

typedef struct {
    uint32_t pressed, released;
    int32_t dx, dy, wheel, tilt;
    uint8_t connected, disconnected;
} Ps4KitMouseChanges;

// Un relevé réussi uniquement. Ne pas appeler après une lecture vide ou
// une erreur native ; un relevé de perte de contexte doit être explicite.
// Les champs d'un relevé déconnecté ne sont jamais interprétés.
static inline int ps4_kit_mouse_update(Ps4KitMouseSnapshot *state,
                                       const Ps4KitMouseRecord *record,
                                       uint64_t sequence, Ps4KitMouseChanges *out)
{
    if (!state || !record || !out || record->connected > 1 ||
        state->seen > 1 || state->active > 1 ||
        (state->active && !state->seen) || (!state->active && state->buttons) ||
        (state->seen && sequence <= state->sequence)) return EINVAL;
    Ps4KitMouseSnapshot next;
    memset(&next, 0, sizeof(next));
    next.seen = 1;
    next.active = record->connected;
    next.sequence = sequence;
    Ps4KitMouseChanges delta;
    memset(&delta, 0, sizeof(delta));
    if (next.active) {
        next.buttons = record->buttons;
        delta.dx = record->dx;
        delta.dy = record->dy;
        delta.wheel = record->wheel;
        delta.tilt = record->tilt;
    }
    delta.pressed = next.buttons & ~state->buttons;
    delta.released = state->buttons & ~next.buttons;
    delta.connected = next.active && !state->active;
    delta.disconnected = state->active && !next.active;
    *state = next;
    *out = delta;
    return 0;
}
