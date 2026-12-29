// SPDX-License-Identifier: MIT
#if !defined(__ORBIS__) || !defined(__clang__)
#error Expected the Orbis target and Clang
#endif
const char* greeting(void)
{
    return "Hello from PS4 Kit";
}
