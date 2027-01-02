// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
// Mock token, not a native module identifier.
enum OrbisSysModule { ORBIS_SYSMODULE_IME_DIALOG=19 };
extern "C" int32_t sceSysmoduleLoadModule(enum OrbisSysModule);
