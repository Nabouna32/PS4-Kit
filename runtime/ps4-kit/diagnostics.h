// SPDX-License-Identifier: MIT
#pragma once
#ifndef __ASSEMBLER__
#if defined(PS4_KIT_DEBUG) == defined(PS4_KIT_RELEASE)
#error "Choisir un mode applicatif PS4 Kit"
#endif
#ifdef PS4_KIT_DEBUG
#ifdef __cplusplus
extern "C"
#endif
int ps4_kit_debug_text(int, const char *, ...) __asm__("sceKernelDebugOutText");
#define PS4_KIT_TRACE(text) ((void)ps4_kit_debug_text(0, (text)))
#define PS4_KIT_DEBUG_ONLY(...) do { __VA_ARGS__; } while (0)
#else
#define PS4_KIT_TRACE(text) ((void)0)
#define PS4_KIT_DEBUG_ONLY(...) ((void)0)
#endif

// La liaison doit conserver cette référence même avec --gc-sections.
#ifdef PS4_KIT_DEBUG
#define PS4_KIT_ANCHOR ps4_kit_debug_runtime
#else
#define PS4_KIT_ANCHOR ps4_kit_release_runtime
#endif
#ifdef __cplusplus
extern "C" {
#endif
extern const char PS4_KIT_ANCHOR;
static const void *const ps4_kit_mode_check __attribute__((used, retain)) = &PS4_KIT_ANCHOR;
#ifdef __cplusplus
}
#endif
#undef PS4_KIT_ANCHOR
#endif
