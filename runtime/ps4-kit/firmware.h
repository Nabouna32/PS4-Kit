// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#ifdef __ORBIS__
#include <orbis/libkernel.h>
#endif

enum { PS4_KIT_FIRMWARE_LABEL_SIZE = 28 };

typedef struct {
    uint32_t version;                    // reported firmware code, not kernel version
    char label[PS4_KIT_FIRMWARE_LABEL_SIZE];
    int has_label;
} Ps4KitFirmwareInfo;

typedef struct {
    int native_rc;                       // original provider status, not errno
    int validation_error;                // mandatory result validation
    int label_error;                     // optional text validation
} Ps4KitFirmwareStatus;

typedef int (*Ps4KitFirmwareRead)(void *context, uint32_t *version,
                                  char label[PS4_KIT_FIRMWARE_LABEL_SIZE]);

// Accept a terminated, space-padded numeric dotted label only. No conversion
// between the numeric firmware code, label and kernel version.
static inline int ps4_kit_firmware_label(const char raw[PS4_KIT_FIRMWARE_LABEL_SIZE],
                                         char out[PS4_KIT_FIRMWARE_LABEL_SIZE])
{
    if (!raw || !out) return EINVAL;
    const char *end = (const char *)memchr(raw, 0, PS4_KIT_FIRMWARE_LABEL_SIZE);
    if (!end) return EINVAL;
    while (raw < end && *raw == ' ') ++raw;
    while (raw < end && end[-1] == ' ') --end;
    const char *first = raw;
    int dot = 0, needs_digit = 1;
    for (; raw < end; ++raw) {
        const unsigned char c = (unsigned char)*raw;
        if (c >= '0' && c <= '9') needs_digit = 0;
        else if (c == '.' && !needs_digit) { dot = 1; needs_digit = 1; }
        else return EINVAL;
    }
    if (!dot || needs_digit) return EINVAL;
    const size_t size = (size_t)(end - first);
    memmove(out, first, size);
    memset(out + size, 0, PS4_KIT_FIRMWARE_LABEL_SIZE - size);
    return 0;
}

// A mandatory failure leaves *out unchanged. A valid numeric code may be
// returned without a usable label; label_error explains this partial result.
// No log, no cached result and no access outside the supplied provider.
static inline int ps4_kit_firmware_info_with(Ps4KitFirmwareRead read, void *context,
                                             Ps4KitFirmwareInfo *out,
                                             Ps4KitFirmwareStatus *status)
{
    Ps4KitFirmwareStatus result = {0, 0, 0};
    if (!read || !out) {
        result.validation_error = EINVAL;
        if (status) *status = result;
        return EINVAL;
    }
    Ps4KitFirmwareInfo value;
    char raw[PS4_KIT_FIRMWARE_LABEL_SIZE];
    memset(&value, 0, sizeof(value));
    // Output-only : le fournisseur doit écrire son propre terminateur.
    // Ne pas faire passer une chaîne tronquée pour une chaîne complète.
    memset(raw, 0x7f, sizeof(raw));
    result.native_rc = read(context, &value.version, raw);
    if (result.native_rc) {
        if (status) *status = result;
        return EIO;
    }
    if (!value.version) {
        result.validation_error = EINVAL;
        if (status) *status = result;
        return EINVAL;
    }
    result.label_error = ps4_kit_firmware_label(raw, value.label);
    value.has_label = result.label_error == 0;
    *out = value;
    if (status) *status = result;
    return 0;
}

#ifdef __ORBIS__
static inline int ps4_kit_firmware_native_read(void *context, uint32_t *version,
                                               char label[PS4_KIT_FIRMWARE_LABEL_SIZE])
{
    (void)context;
    if (!version || !label) return EINVAL;
    OrbisKernelSwVersion sw;
#if defined(__cplusplus)
    static_assert(sizeof(sw) == 40 && sizeof(sw.VersionString) == PS4_KIT_FIRMWARE_LABEL_SIZE);
#else
    _Static_assert(sizeof(sw) == 40 && sizeof(sw.VersionString) == PS4_KIT_FIRMWARE_LABEL_SIZE,
                   "Unexpected firmware ABI");
#endif
    memset(&sw, 0, sizeof(sw));
    sw.Size = sizeof(sw);
    const int rc = sceKernelGetSystemSwVersion(&sw);
    if (!rc) {
        *version = sw.Version;
        memcpy(label, sw.VersionString, PS4_KIT_FIRMWARE_LABEL_SIZE);
    }
    return rc;
}

static inline int ps4_kit_firmware_info(Ps4KitFirmwareInfo *out,
                                        Ps4KitFirmwareStatus *status)
{
    return ps4_kit_firmware_info_with(ps4_kit_firmware_native_read, NULL, out, status);
}
#endif
