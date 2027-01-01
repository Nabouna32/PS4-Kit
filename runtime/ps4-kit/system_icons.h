// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>

// Répertoire observé par la sonde 01.04. Aucun actif de police n'est fourni.
// Toujours ouvrir la police normalement et vérifier le glyphe sur le firmware
// effectif. Les noms décrivent des formes, pas des actions du système.
#define PS4_KIT_PS4ICON_PATH "/system/common/font2/PS4Icon.ttf"
#define PS4_KIT_PS4ICON_OBSERVED_COUNT 88u

typedef enum {
    PS4_KIT_ICON_MICROPHONE_BARRED = 0xEFAE,
    PS4_KIT_ICON_PS5_BADGE = 0xEFDF,
    PS4_KIT_ICON_DISPLAY_OUTLINE = 0xEFEB,
    PS4_KIT_ICON_FOUR_SQUARES = 0xEFEC,
    PS4_KIT_ICON_HEADPHONES = 0xEFF9,
    PS4_KIT_ICON_PHONE_OUTLINE = 0xF861,
    PS4_KIT_ICON_FOLDER = 0xF865,
    PS4_KIT_ICON_PIN = 0xF867,
    PS4_KIT_ICON_CONVERSATION_BUBBLES = 0xF86B,
    PS4_KIT_ICON_YOUTUBE_MARK = 0xF86E,
    PS4_KIT_ICON_TWITCH_MARK = 0xF870,
    PS4_KIT_ICON_TV_ANTENNA = 0xF871,
    PS4_KIT_ICON_GAMEPAD = 0xF874,
    PS4_KIT_ICON_HEART = 0xF875,
    PS4_KIT_ICON_CLOCK = 0xF876,
    PS4_KIT_ICON_OPPOSITE_ARROWS = 0xF877,
    PS4_KIT_ICON_STAR = 0xF878,
    PS4_KIT_ICON_CHECKMARK = 0xF87D,
    PS4_KIT_ICON_FACE_BUTTONS_GROUP = 0xF87F,
    PS4_KIT_ICON_DPAD_GROUP = 0xF8B7,
    PS4_KIT_ICON_WARNING_TRIANGLE = 0xF8B8,
    PS4_KIT_ICON_PS2_MARK = 0xF8BC,
    PS4_KIT_ICON_FILMSTRIP = 0xF8BD,
    PS4_KIT_ICON_LANDSCAPE = 0xF8BE,
    PS4_KIT_ICON_LOCK = 0xF8BF,
    PS4_KIT_ICON_DIGIT_0 = 0xF8C0,
    PS4_KIT_ICON_DIGIT_1 = 0xF8C1,
    PS4_KIT_ICON_DIGIT_2 = 0xF8C2,
    PS4_KIT_ICON_DIGIT_3 = 0xF8C3,
    PS4_KIT_ICON_DIGIT_4 = 0xF8C4,
    PS4_KIT_ICON_DIGIT_5 = 0xF8C5,
    PS4_KIT_ICON_DIGIT_6 = 0xF8C6,
    PS4_KIT_ICON_DIGIT_7 = 0xF8C7,
    PS4_KIT_ICON_DIGIT_8 = 0xF8C8,
    PS4_KIT_ICON_DIGIT_9 = 0xF8C9,
    PS4_KIT_ICON_COLON = 0xF8CA,
    PS4_KIT_ICON_COMMA = 0xF8CB,
    PS4_KIT_ICON_PERIOD = 0xF8CC,
    PS4_KIT_ICON_BATTERY_EMPTY = 0xF8D0,
    PS4_KIT_ICON_BATTERY_ONE = 0xF8D1,
    PS4_KIT_ICON_BATTERY_TWO = 0xF8D2,
    PS4_KIT_ICON_BATTERY_THREE = 0xF8D3,
    PS4_KIT_ICON_NEW_EN = 0xF8DC,
    PS4_KIT_ICON_CHAT_BUBBLE = 0xF8DD,
    PS4_KIT_ICON_THUMBS_UP = 0xF8DE,
    PS4_KIT_ICON_USER_SILHOUETTE = 0xF8DF,
    PS4_KIT_ICON_PS3_BADGE = 0xF8E4,
    PS4_KIT_ICON_PS4_BADGE = 0xF8E5,
    PS4_KIT_ICON_PS_VITA_BADGE = 0xF8E6,
    PS4_KIT_ICON_SPEAKER = 0xF8E9,
    PS4_KIT_ICON_PLAYSTATION_MARK = 0xF8EA,
    PS4_KIT_ICON_PS3_MARK = 0xF8ED,
    PS4_KIT_ICON_PS4_MARK = 0xF8EE,
    PS4_KIT_ICON_PSN_MARK = 0xF8EF,
    PS4_KIT_ICON_PSP_MARK = 0xF8F0,
    PS4_KIT_ICON_PS_VITA_MARK = 0xF8F1,
    PS4_KIT_ICON_NEW_DE = 0xF8F3,
    PS4_KIT_ICON_PLAYSTATION_CIRCLE = 0xF8F7,
    PS4_KIT_ICON_LOCK_PLAYSTATION = 0xF8F8,
    PS4_KIT_ICON_ARROW_TO_CROSS = 0xF8F9
} Ps4KitSystemIcon;

static inline int ps4_kit_ps4icon_observed(uint32_t code)
{
    static const uint16_t codes[PS4_KIT_PS4ICON_OBSERVED_COUNT] = {
        0xEFAE, 0xEFDF, 0xEFEB, 0xEFEC, 0xEFED, 0xEFEE, 0xEFF0, 0xEFF2,
        0xEFF4, 0xEFF6, 0xEFF8, 0xEFF9, 0xEFFA, 0xEFFB, 0xF861, 0xF862,
        0xF863, 0xF864, 0xF865, 0xF866, 0xF867, 0xF86B, 0xF86E, 0xF86F,
        0xF870, 0xF871, 0xF872, 0xF873, 0xF874, 0xF875, 0xF876, 0xF877,
        0xF878, 0xF879, 0xF87A, 0xF87C, 0xF87D, 0xF87F, 0xF8B7, 0xF8B8,
        0xF8BB, 0xF8BC, 0xF8BD, 0xF8BE, 0xF8BF, 0xF8C0, 0xF8C1, 0xF8C2,
        0xF8C3, 0xF8C4, 0xF8C5, 0xF8C6, 0xF8C7, 0xF8C8, 0xF8C9, 0xF8CA,
        0xF8CB, 0xF8CC, 0xF8D0, 0xF8D1, 0xF8D2, 0xF8D3, 0xF8D5, 0xF8D6,
        0xF8D7, 0xF8DB, 0xF8DC, 0xF8DD, 0xF8DE, 0xF8DF, 0xF8E4, 0xF8E5,
        0xF8E6, 0xF8E9, 0xF8EA, 0xF8ED, 0xF8EE, 0xF8EF, 0xF8F0, 0xF8F1,
        0xF8F2, 0xF8F3, 0xF8F4, 0xF8F5, 0xF8F7, 0xF8F8, 0xF8F9, 0xF8FE
    };
    size_t lo = 0, hi = PS4_KIT_PS4ICON_OBSERVED_COUNT;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (codes[mid] < code) lo = mid + 1;
        else hi = mid;
    }
    return lo < PS4_KIT_PS4ICON_OBSERVED_COUNT && codes[lo] == code;
}

// Encode un code de l'inventaire en UTF-8 nul-terminé. Retourne 3 ou 0.
// Aucun caractère de remplacement implicite, tampon inchangé si refus.
static inline size_t ps4_kit_ps4icon_utf8(uint32_t code, char *out, size_t capacity)
{
    if (!out || capacity < 4 || !ps4_kit_ps4icon_observed(code)) return 0;
    out[0] = (char)(0xE0u | (code >> 12));
    out[1] = (char)(0x80u | ((code >> 6) & 0x3Fu));
    out[2] = (char)(0x80u | (code & 0x3Fu));
    out[3] = '\0';
    return 3;
}
