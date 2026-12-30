// SPDX-License-Identifier: MIT
#pragma once
#include <float.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
static_assert(sizeof(float) == sizeof(uint32_t) && FLT_RADIX == 2 &&
              FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128, "binary32 ABI required");
#else
_Static_assert(sizeof(float) == sizeof(uint32_t) && FLT_RADIX == 2 &&
              FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128, "binary32 ABI required");
#endif

// Conversion numérique uniquement : aucune commande native. Les valeurs
// finies sont bornées dans [0,1] ; NaN/Inf ne doivent jamais activer un moteur.
// En cas de refus, la sortie n'est pas modifiée.
static inline int ps4_kit_haptic_amplitude(float magnitude, uint8_t *amplitude)
{
    uint32_t bits;
    memcpy(&bits, &magnitude, sizeof(bits));
    if (!amplitude || (bits & UINT32_C(0x7f800000)) == UINT32_C(0x7f800000))
        return 0;
    if (bits & UINT32_C(0x80000000))
        *amplitude = 0;
    else if (bits >= UINT32_C(0x3f800000))
        *amplitude = UINT8_MAX;
    else
        *amplitude = (uint8_t)((double)magnitude * 255.0 + 0.5);
    return 1;
}

// L'appelant fournit une horloge monotone et une limite dans la même unité.
// Une horloge revenue en arrière est distincte d'une expiration normale ;
// zéro durée expire immédiatement, sans addition susceptible de déborder.
typedef enum {
    PS4_KIT_HAPTIC_CLOCK_INVALID = -1,
    PS4_KIT_HAPTIC_EXPIRED = 0,
    PS4_KIT_HAPTIC_ACTIVE = 1
} Ps4KitHapticStatus;

static inline Ps4KitHapticStatus ps4_kit_haptic_window(uint64_t start, uint64_t now, uint64_t limit)
{
    if (now < start) return PS4_KIT_HAPTIC_CLOCK_INVALID;
    return now - start < limit ? PS4_KIT_HAPTIC_ACTIVE : PS4_KIT_HAPTIC_EXPIRED;
}
