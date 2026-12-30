// SPDX-License-Identifier: MIT
#include <ps4-kit/ime.hpp>
#include <orbis/UserService.h>
#include <unistd.h>
#include <cstdio>

extern "C" int sceKernelDebugOutText(int, const char*);

int main()
{
    using namespace ps4kit::ime;
    static Dialog dialog;
    int32_t user;
    sceUserServiceInitialize(nullptr);
    if (sceUserServiceGetInitialUser(&user) != 0)
        return 1;
    auto pump = [] { usleep(16000); return true; };
    sceKernelDebugOutText(0, "IME619 v01.02 start\n");
    if (dialog.show(user, u"Café", u"Ajouter 7 puis valider", pump,
                    [](auto value) { return value == u"Café7"; }) != Outcome::accepted)
    {
        sceKernelDebugOutText(0, "IME619 v01.02 edit-failed\n");
        return 1;
    }
    sceKernelDebugOutText(0, "IME619 v01.02 edit-ok\n");
    if (dialog.show(user, u"Été", u"Annuler", pump, [](auto) { return false; }) !=
        Outcome::cancelled)
    {
        char line[80];
        snprintf(line, sizeof line, "IME619 v01.02 second-failed init=%08x\n",
                 static_cast<unsigned>(dialog.lastInit()));
        sceKernelDebugOutText(0, line);
        return 1;
    }
    sceKernelDebugOutText(0, "IME619 v01.02 cancel-ok\n");
    return 0;
}
