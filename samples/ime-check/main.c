// SPDX-License-Identifier: MIT
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <uchar.h>
#include <unistd.h>
#include <orbis/CommonDialog.h>
#include <orbis/ImeDialog.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>

extern int sceKernelDebugOutText(int, const char *);
_Static_assert(sizeof(OrbisImeDialogSetting) == 96, "settings ABI");
_Static_assert(offsetof(OrbisImeDialogSetting, inputTextBuffer) == 40, "buffer ABI");
_Static_assert(sizeof(OrbisDialogResult) == 16, "result ABI");

static int trace(const char *step, int code)
{
    char line[96];
    snprintf(line, sizeof line, "IME619 v01.00 %s code=%08x\n", step, (unsigned)code);
    sceKernelDebugOutText(0, line);
    return code;
}

static int run(int32_t user, int second)
{
    static _Alignas(8) char16_t text[2049];
    static _Alignas(8) const char16_t accept[] = u"1 - Valider Café";
    static _Alignas(8) const char16_t cancel[] = u"2 - Annuler";
    static const char16_t seed[] = u"Café";
    static OrbisImeDialogSetting settings;
    memset(text, 0, sizeof text);
    memcpy(text, seed, sizeof seed);
    settings = (OrbisImeDialogSetting){
        .userId = user, .type = ORBIS_TYPE_DEFAULT, .maxTextLength = 64,
        .inputTextBuffer = (wchar_t *)(void *)text,
        .title = (const wchar_t *)(second ? cancel : accept),
        .posx = 960, .posy = 540,
        .horizontalAlignment = ORBIS_H_CENTER, .verticalAlignment = ORBIS_V_CENTER
    };
    if (trace(second ? "init2" : "init1", sceImeDialogInit(&settings, NULL)) != 0)
        return 1;
    OrbisDialogStatus state = ORBIS_DIALOG_STATUS_RUNNING;
    for (int i = 0; i < 3000 && state == ORBIS_DIALOG_STATUS_RUNNING; ++i) {
        usleep(20000);
        state = sceImeDialogGetStatus();
    }
    trace("status", state);
    OrbisDialogResult result = {0};
    int failed = state != ORBIS_DIALOG_STATUS_STOPPED ||
                 trace("result", sceImeDialogGetResult(&result)) != 0;
    if (!failed) {
        trace("end", result.endstatus);
        failed = result.endstatus != (second ? ORBIS_DIALOG_CANCEL : ORBIS_DIALOG_OK);
        if (!second && !failed)
            failed = trace("seedMismatch", memcmp(text, seed, sizeof seed) != 0);
    }
    int terminated = trace("term", sceImeDialogTerm());
    if (!terminated)
        memset(text, 0, sizeof text);
    return failed || terminated;
}

int main(void)
{
    int32_t user;
    trace("userInit", sceUserServiceInitialize(NULL));
    if (trace("user", sceUserServiceGetInitialUser(&user)) != 0 ||
        trace("module", sceSysmoduleLoadModule(ORBIS_SYSMODULE_IME_DIALOG)) != 0)
        return 1;
    trace("common", sceCommonDialogInitialize());
    if (run(user, 0))
        return 1;
    usleep(500000);
    return trace("done", run(user, 1));
}
