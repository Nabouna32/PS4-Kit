// SPDX-License-Identifier: MIT
#pragma once
#if (defined(PS4_KIT_RELEASE) + defined(PS4_KIT_DEBUG)) != 1 || (defined(PS4_KIT_RELEASE) && defined(PS4_KIT_QUALIFICATION))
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
