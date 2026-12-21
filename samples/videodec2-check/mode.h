// SPDX-License-Identifier: MIT
#pragma once
#if (defined(PS4_KIT_RELEASE) + defined(PS4_KIT_DEBUG) + defined(PS4_KIT_QUALIFICATION)) != 1
#error "Choisir un seul mode de compilation PS4 Kit"
#endif
#ifdef PS4_KIT_RELEASE
#define MEASURE 0
#else
#define MEASURE 1
#endif
#ifdef PS4_KIT_QUALIFICATION
#define CHECK_PIXELS 1
#else
#define CHECK_PIXELS 0
#endif
