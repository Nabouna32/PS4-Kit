// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define PS4_KIT_CAPABILITIES_VERSION 1
typedef enum {
    PS4_KIT_VIDEO_AVC = 1,
    PS4_KIT_NETWORK = 2,
    PS4_KIT_AUDIO_OUT = 3
} Ps4KitFeature;

typedef enum {
    PS4_KIT_UNKNOWN = 0, PS4_KIT_AVAILABLE, PS4_KIT_ABSENT,
    PS4_KIT_DENIED, PS4_KIT_BUSY, PS4_KIT_FAILED
} Ps4KitAvailability;

typedef struct {
    Ps4KitAvailability state;
    int32_t native_code;
} Ps4KitObservation;

typedef Ps4KitObservation (*Ps4KitProbe)(Ps4KitFeature feature, void *context);

typedef struct {
    uint32_t version;
    Ps4KitAvailability header;
    Ps4KitAvailability library;
    Ps4KitObservation runtime;
} Ps4KitCapabilityV1;

// Cet en-tête accompagne uniquement les exports complets des trois interfaces.
// Le fournisseur facultatif appartient au consommateur et conserve son code natif.
static inline Ps4KitCapabilityV1 ps4_kit_query_v1(Ps4KitFeature feature, Ps4KitProbe probe,
                                                  void *context)
{
    Ps4KitCapabilityV1 result = {PS4_KIT_CAPABILITIES_VERSION, PS4_KIT_UNKNOWN,
                                 PS4_KIT_UNKNOWN, {PS4_KIT_UNKNOWN, 0}};
    switch (feature) {
    case PS4_KIT_VIDEO_AVC:
    case PS4_KIT_NETWORK:
    case PS4_KIT_AUDIO_OUT:
        result.header = result.library = PS4_KIT_AVAILABLE;
        break;
    default:
        return result;
    }
    if (probe) {
        result.runtime = probe(feature, context);
        if ((unsigned)result.runtime.state > PS4_KIT_FAILED)
            result.runtime.state = PS4_KIT_FAILED;
    }
    return result;
}
