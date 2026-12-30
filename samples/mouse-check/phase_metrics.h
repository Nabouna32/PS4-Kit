// SPDX-License-Identifier: MIT
#pragma once
#include <ps4-kit/mouse_events.h>

// Résultat agrégé d'une phase manuelle annoncée. Aucun événement individuel,
// coordonnée, horodatage natif ou magnitude n'est conservé.
typedef struct {
    uint32_t held_before, held_after, pressed_mask, released_mask;
    unsigned press_events, release_events, records, empty_polls;
    unsigned connected, disconnected;
    unsigned x_signs, y_signs, wheel_signs, tilt_signs;
} MousePhaseMetrics;

static inline void mouse_phase_begin(MousePhaseMetrics *phase, uint32_t held)
{
    memset(phase, 0, sizeof(*phase));
    phase->held_before = held;
    phase->held_after = held;
}

static inline unsigned mouse_phase_signs(int32_t value)
{
    return value < 0 ? 1u : value > 0 ? 2u : 0u;
}

static inline void mouse_phase_observe(MousePhaseMetrics *phase,
                                       const Ps4KitMouseChanges *change,
                                       uint32_t held)
{
    ++phase->records;
    phase->held_after = held;
    phase->pressed_mask |= change->pressed;
    phase->released_mask |= change->released;
    phase->press_events += change->pressed != 0;
    phase->release_events += change->released != 0;
    phase->connected += change->connected != 0;
    phase->disconnected += change->disconnected != 0;
    phase->x_signs |= mouse_phase_signs(change->dx);
    phase->y_signs |= mouse_phase_signs(change->dy);
    phase->wheel_signs |= mouse_phase_signs(change->wheel);
    phase->tilt_signs |= mouse_phase_signs(change->tilt);
}
