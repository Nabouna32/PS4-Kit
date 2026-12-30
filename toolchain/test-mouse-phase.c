// SPDX-License-Identifier: MIT
#include "../samples/mouse-check/phase_metrics.h"
#include <assert.h>

int main(void)
{
    MousePhaseMetrics phase;
    mouse_phase_begin(&phase, UINT32_C(0x20));
    assert(phase.held_before == 0x20 && phase.held_after == 0x20);
    assert(!phase.records && !phase.pressed_mask && !phase.x_signs);
    Ps4KitMouseSnapshot snapshot;
    memset(&snapshot, 0, sizeof(snapshot));
    Ps4KitMouseChanges changes;
    Ps4KitMouseRecord record;
    memset(&record, 0, sizeof(record));
    record.connected = 1;
    record.buttons = 0x20;
    record.dx = INT32_MIN;
    record.dy = INT32_MAX;
    assert(ps4_kit_mouse_update(&snapshot, &record, 1, &changes) == 0);
    mouse_phase_observe(&phase, &changes, snapshot.buttons);
    assert(phase.connected == 1 && phase.pressed_mask == 0x20);
    assert(phase.x_signs == 1 && phase.y_signs == 2);
    mouse_phase_begin(&phase, snapshot.buttons);
    assert(phase.held_before == 0x20 && !phase.pressed_mask && !phase.x_signs);
    record.buttons = 0x24;
    record.dx = 1;
    record.dy = -1;
    record.wheel = -1;
    record.tilt = 2;
    assert(ps4_kit_mouse_update(&snapshot, &record, 2, &changes) == 0);
    mouse_phase_observe(&phase, &changes, snapshot.buttons);
    record.buttons = 0;
    record.dx = -1;
    record.dy = 0;
    record.wheel = 1;
    record.tilt = 0;
    assert(ps4_kit_mouse_update(&snapshot, &record, 3, &changes) == 0);
    mouse_phase_observe(&phase, &changes, snapshot.buttons);
    assert(phase.pressed_mask == 4 && phase.released_mask == 0x24);
    assert(phase.press_events == 1 && phase.release_events == 1);
    assert(phase.x_signs == 3 && phase.y_signs == 1 && phase.wheel_signs == 3 && phase.tilt_signs == 2);
    assert(phase.records == 2 && phase.held_before == 0x20 && phase.held_after == 0);
    record.connected = 0;
    record.dx = record.dy = record.wheel = INT32_MIN;
    assert(ps4_kit_mouse_update(&snapshot, &record, 4, &changes) == 0);
    mouse_phase_begin(&phase, 0);
    mouse_phase_observe(&phase, &changes, snapshot.buttons);
    assert(phase.disconnected == 1 && phase.x_signs == 0 && phase.y_signs == 0 && phase.wheel_signs == 0);
    assert(!phase.pressed_mask && !phase.released_mask);
    return 0;
}
