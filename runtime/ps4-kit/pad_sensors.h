// SPDX-License-Identifier: MIT
#pragma once
#include <float.h>
#include <stdint.h>
#include <string.h>
#ifdef __cplusplus
#define PS4_KIT_SENSOR_ASSERT static_assert
#else
#define PS4_KIT_SENSOR_ASSERT _Static_assert
#endif

// Relevés déjà obtenus avec succès par le consommateur. Cette interface
// ne lit pas le matériel, ne choisit pas de geste et ne déduit aucune unité.
// Résolution nulle : contact non vérifiable, pas un contact validé.
typedef struct { uint16_t x, y; uint8_t id; } Ps4KitPadContact;
typedef enum { PS4_KIT_TOUCH_INVALID=-1, PS4_KIT_TOUCH_NO_BOUNDS=0, PS4_KIT_TOUCH_VALID=1 } Ps4KitTouchStatus;
static inline Ps4KitTouchStatus ps4_kit_touch_status(unsigned count, const Ps4KitPadContact *touch, unsigned width, unsigned height)
{
    if (count > 2 || (count && !touch)) return PS4_KIT_TOUCH_INVALID;
    if (!count) return PS4_KIT_TOUCH_VALID;
    if (count == 2 && touch[0].id == touch[1].id) return PS4_KIT_TOUCH_INVALID;
    if (!width || !height) return PS4_KIT_TOUCH_NO_BOUNDS;
    for (unsigned i=0; i<count; ++i)
        if (touch[i].x >= width || touch[i].y >= height) return PS4_KIT_TOUCH_INVALID;
    return PS4_KIT_TOUCH_VALID;
}

// IEEE 754 binaire32 ; inspection des bits, indépendante d'un éventuel
// réglage fast-math. 0 et -0 sont finis mais ne prouvent aucun mouvement.
PS4_KIT_SENSOR_ASSERT(sizeof(float) == sizeof(uint32_t) && FLT_RADIX == 2 &&
               FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128, "binary32 ABI required");
static inline int ps4_kit_motion_status(const float *values, unsigned count)
{
    if (!values || (count != 3 && count != 4)) return -1;
    int any = 0;
    for (unsigned i=0; i<count; ++i) {
        uint32_t bits;
        memcpy(&bits, values+i, sizeof(bits));
        if ((bits & UINT32_C(0x7f800000)) == UINT32_C(0x7f800000)) return -1;
        any |= (bits & UINT32_C(0x7fffffff)) != 0;
    }
    return any;
}

#undef PS4_KIT_SENSOR_ASSERT
