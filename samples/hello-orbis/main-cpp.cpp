// SPDX-License-Identifier: MIT
#include <cstdio>
#include <string>
#if !defined(__ORBIS__) || !defined(__clang__)
#error Expected the Orbis target and Clang
#endif
static_assert(sizeof(wchar_t) == 2);
int main()
{
    thread_local std::string message{"Hello from PS4 Kit"};
    return std::puts(message.c_str()) < 0;
}
