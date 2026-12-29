// SPDX-License-Identifier: MIT
#if !defined(__ORBIS__) || __clang_major__ != 22
#error Expected the Orbis target and Clang 22
#endif
const char* greeting(void)
{
    return "Hello from PS4 Kit";
}
