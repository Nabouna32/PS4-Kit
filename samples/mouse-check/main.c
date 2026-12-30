// SPDX-License-Identifier: MIT
#include "phase_metrics.h"
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern int sceKernelDebugOutText(int, const char *);

static void trace(const char *step, int code)
{
    char line[96];
    snprintf(line, sizeof(line), "MOUSE213 %s rc=%d\n", step, code);
    sceKernelDebugOutText(0, line);
}

// Six secondes nominales par phase (60 polls de 100 ms), aucune attente
// interactive ni hypothèse sur le signe ou les bits natifs.
static const char *const phases[] = {
    "neutral", "move-right", "move-down", "left-click",
    "right-click", "middle-click", "wheel-up", "wheel-down"
};
enum { BATCH = 8, GUARD_RECORDS = 64, PHASE_POLLS = 60,
       PHASE_COUNT = sizeof(phases) / sizeof(phases[0]), POLLS = PHASE_POLLS * PHASE_COUNT };

static void phase_trace(const char *name, const MousePhaseMetrics *phase)
{
    char line[320];
    snprintf(line, sizeof(line),
             "MOUSE213 phase=%s records=%u empty=%u held_before=%08x held_after=%08x press=%08x release=%08x press_events=%u release_events=%u connected=%u disconnected=%u x=%u y=%u wheel=%u tilt=%u\n",
             name, phase->records, phase->empty_polls, (unsigned)phase->held_before,
             (unsigned)phase->held_after, (unsigned)phase->pressed_mask,
             (unsigned)phase->released_mask, phase->press_events, phase->release_events,
             phase->connected, phase->disconnected, phase->x_signs, phase->y_signs,
             phase->wheel_signs, phase->tilt_signs);
    sceKernelDebugOutText(0, line);
}
static const uint64_t guard = UINT64_C(0xa6c591e7b0638d2f);
struct Envelope {
    uint64_t front;
    Ps4KitMouseRecord records[GUARD_RECORDS];
    uint64_t back;
};

static int bounded_read(const struct Envelope *buffer)
{
    if (buffer->front != guard || buffer->back != guard) return 0;
    const unsigned char *tail = (const unsigned char *)&buffer->records[BATCH];
    for (size_t i = 0; i < (GUARD_RECORDS-BATCH)*sizeof(Ps4KitMouseRecord); ++i)
        if (tail[i] != 0xa5) return 0;
    return 1;
}

int main(void)
{
    trace("begin", 0);
    int rc = sceSysmoduleLoadModule(ORBIS_SYSMODULE_MOUSE);
    trace("module", rc);
    if (rc != 0) return 1;
    trace("user-init", sceUserServiceInitialize(NULL));
    int32_t user = 0;
    rc = sceUserServiceGetInitialUser(&user);
    trace("user", rc); // never report its value
    if (rc != 0) return 1;
    rc = ps4_kit_sceMouseInit();
    trace("init", rc);
    if (rc != 0) return 1;
    Ps4KitMouseOpenParam param = {0, {0}};
    const int32_t handle = ps4_kit_sceMouseOpen(user, 0, 0, &param);
    trace("open", handle >= 0 ? 0 : handle);
    if (handle < 0) return 1;
    Ps4KitMouseBatch summary = {0,0,0,0,0,0,0};
    unsigned polls = 0, empty = 0, presses = 0, releases = 0;
    uint64_t sequence = 0;
    Ps4KitMouseSnapshot snapshot = {0, 0, 0, 0};
    int failed = 0;
    MousePhaseMetrics phase;
    for (; polls < POLLS; ++polls) {
        const unsigned phase_index = polls / PHASE_POLLS;
        if (polls % PHASE_POLLS == 0) {
            mouse_phase_begin(&phase, snapshot.buttons);
            char line[96];
            snprintf(line, sizeof(line), "MOUSE213 phase-begin=%s polls=%u\n",
                     phases[phase_index], PHASE_POLLS);
            sceKernelDebugOutText(0, line);
        }
        struct Envelope buffer;
        buffer.front = guard;
        buffer.back = guard;
        memset(buffer.records, 0xa5, sizeof(buffer.records));
        memset(buffer.records, 0, BATCH*sizeof(Ps4KitMouseRecord));
        const int count = ps4_kit_sceMouseRead(handle, buffer.records, BATCH);
        Ps4KitMouseBatch batch;
        if (!bounded_read(&buffer) ||
            ps4_kit_mouse_batch(count, buffer.records, BATCH, &batch) != 0) {
            trace("invalid-read", count);
            failed = 1;
            break;
        }
        for (unsigned i = 0; i < batch.records; ++i) {
            Ps4KitMouseChanges changes;
            if (ps4_kit_mouse_update(&snapshot, &buffer.records[i], ++sequence, &changes) != 0) {
                trace("transition-invalid", count);
                failed = 1;
                break;
            }
            if (changes.pressed) ++presses;
            if (changes.released) ++releases;
            mouse_phase_observe(&phase, &changes, snapshot.buttons);
        }
        if (failed) break;
        if (!batch.records) { ++empty; ++phase.empty_polls; }
        summary.records += batch.records;
        summary.connected += batch.connected;
        summary.disconnected += batch.disconnected;
        summary.movement += batch.movement;
        summary.wheel += batch.wheel;
        summary.tilt += batch.tilt;
        summary.buttons_seen |= batch.buttons_seen;
        usleep(100000);
        if (polls % PHASE_POLLS == PHASE_POLLS - 1)
            phase_trace(phases[phase_index], &phase);
    }
    if (failed) trace("phase-aborted", (int)(polls / PHASE_POLLS));
    const int close_rc = ps4_kit_sceMouseClose(handle);
    trace("close", close_rc);
    char line[224];
    snprintf(line, sizeof(line),
             "MOUSE213 report polls=%u empty=%u records=%u connected=%u disconnected=%u motion=%u wheel=%u tilt=%u buttons=%08x presses=%u releases=%u\n",
             polls, empty, summary.records, summary.connected, summary.disconnected,
             summary.movement, summary.wheel, summary.tilt, (unsigned)summary.buttons_seen, presses, releases);
    sceKernelDebugOutText(0, line);
    trace("end", failed || close_rc != 0);
    return failed || close_rc != 0;
}
