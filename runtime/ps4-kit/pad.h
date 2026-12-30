// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <string.h>

// Une instance par manette et par contexte utilisateur. Le temps est fourni
// par l'application (horloge monotone), pas supposé issu d'un relevé natif.
typedef struct {
    uint64_t time_us;
    uint32_t buttons;
    uint8_t axes[4];
    uint8_t seen, active;
} Ps4KitPadSnapshot;

typedef struct {
    uint32_t pressed, released;
    uint8_t connected, disconnected;
} Ps4KitPadChanges;

// x/y gauche puis x/y droite. Axes significatifs uniquement si active.
// Une erreur de lecture native n'est pas une déconnexion : l'appelant ne
// transmet que les relevés réussis ou une perte de contexte établie.
static inline int ps4_kit_pad_update(Ps4KitPadSnapshot *state, Ps4KitPadChanges *changes,
                                     int active, uint32_t buttons, const uint8_t axes[4],
                                     uint64_t time_us)
{
    if (!state || !changes || (active != 0 && active != 1) ||
        state->seen > 1 || state->active > 1 || (state->active && !state->seen) ||
        (state->seen && time_us < state->time_us) || (active && !axes))
        return 0;

    Ps4KitPadSnapshot next;
    memset(&next, 0, sizeof(next));
    next.seen = 1;
    next.active = (uint8_t)active;
    next.time_us = time_us;
    if (active) {
        next.buttons = buttons;
        memcpy(next.axes, axes, sizeof(next.axes));
    }
    const uint32_t previous = state->active ? state->buttons : 0;
    Ps4KitPadChanges delta;
    memset(&delta, 0, sizeof(delta));
    delta.pressed = next.buttons & ~previous;
    delta.released = previous & ~next.buttons;
    delta.connected = next.active && !state->active;
    delta.disconnected = state->active && !next.active;
    *state = next;
    *changes = delta;
    return 1;
}

// Transforme un axe physique 0..255 en -32767..32767. Centre calibré et zone
// morte sont exprimés en unités brutes ; aucun choix de direction ni inversion.
static inline int ps4_kit_pad_axis(uint8_t raw, uint8_t center, unsigned deadzone,
                                   int16_t *normalized)
{
    const unsigned left = center;
    const unsigned right = 255u - center;
    if (!normalized || !left || !right || deadzone >= left || deadzone >= right)
        return 0;
    const int delta = (int)raw - (int)center;
    const unsigned distance = (unsigned)(delta < 0 ? -delta : delta);
    if (distance <= deadzone) {
        *normalized = 0;
        return 1;
    }
    const unsigned span = delta < 0 ? left : right;
    const int value = (int)((distance - deadzone) * 32767u / (span - deadzone));
    *normalized = (int16_t)(delta < 0 ? -value : value);
    return 1;
}
