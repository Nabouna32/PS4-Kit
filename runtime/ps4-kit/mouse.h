// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

// Candidate application ABI, pending a real mouse test. No radio/HID control.
// Independent public source descriptions agree on the 40-byte record offsets.
typedef struct {
    uint64_t timestamp;
    uint8_t connected;
    uint8_t connection_reserved[3];
    uint32_t buttons;
    int32_t dx, dy, wheel, tilt;
    uint8_t reserved[8];
} Ps4KitMouseRecord;

typedef struct {
    uint8_t behavior;
    uint8_t reserved[7];
} Ps4KitMouseOpenParam;

#if defined(__cplusplus)
static_assert(sizeof(Ps4KitMouseRecord) == 40 && offsetof(Ps4KitMouseRecord, connected) == 8 &&
              offsetof(Ps4KitMouseRecord, buttons) == 12 && offsetof(Ps4KitMouseRecord, dx) == 16 &&
              offsetof(Ps4KitMouseRecord, reserved) == 32 && sizeof(Ps4KitMouseOpenParam) == 8);
#else
_Static_assert(sizeof(Ps4KitMouseRecord) == 40 && offsetof(Ps4KitMouseRecord, connected) == 8 &&
              offsetof(Ps4KitMouseRecord, buttons) == 12 && offsetof(Ps4KitMouseRecord, dx) == 16 &&
              offsetof(Ps4KitMouseRecord, reserved) == 32 && sizeof(Ps4KitMouseOpenParam) == 8,
              "Unexpected candidate Mouse ABI");
#endif

typedef struct {
    unsigned records, connected, disconnected, movement, wheel, tilt;
    uint32_t buttons_seen;
} Ps4KitMouseBatch;

// A zero read is an empty batch, never an inferred disconnection. Ignore
// other fields of disconnected records. Reject malformed reports without
// overwriting the caller's prior result.
static inline int ps4_kit_mouse_batch(int native_count, const Ps4KitMouseRecord *records,
                                     unsigned capacity, Ps4KitMouseBatch *out)
{
    if (!out || !capacity || capacity > 64 || native_count > (int)capacity ||
        (native_count > 0 && !records)) return EINVAL;
    if (native_count < 0) return EIO;
    Ps4KitMouseBatch batch = {0, 0, 0, 0, 0, 0, 0};
    batch.records = (unsigned)native_count;
    for (unsigned i = 0; i < batch.records; ++i) {
        const Ps4KitMouseRecord *record = &records[i];
        if (record->connected > 1) return EINVAL;
        if (!record->connected) { ++batch.disconnected; continue; }
        ++batch.connected;
        if (record->dx || record->dy) ++batch.movement;
        if (record->wheel) ++batch.wheel;
        if (record->tilt) ++batch.tilt;
        batch.buttons_seen |= record->buttons;
    }
    *out = batch;
    return 0;
}

#ifdef __ORBIS__
// Separate names avoid a conflict with OpenOrbis 0.5.4's untyped Mouse.h.
// These declarations remain experimental until verified on hardware.
#ifdef __cplusplus
extern "C" {
#endif
int32_t ps4_kit_sceMouseInit(void) __asm__("sceMouseInit");
int32_t ps4_kit_sceMouseOpen(int32_t user, int32_t type, int32_t index,
                            Ps4KitMouseOpenParam *param) __asm__("sceMouseOpen");
int32_t ps4_kit_sceMouseRead(int32_t handle, Ps4KitMouseRecord *data,
                            int32_t count) __asm__("sceMouseRead");
int32_t ps4_kit_sceMouseClose(int32_t handle) __asm__("sceMouseClose");
#ifdef __cplusplus
}
#endif
#endif
