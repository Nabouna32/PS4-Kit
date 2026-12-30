// SPDX-License-Identifier: MIT
#include <assert.h>
#define main probe
#include "main.c"
#undef main

static int mode, starts, terms, results;
int usleep(useconds_t delay) { (void)delay; return 0; }
int sceKernelDebugOutText(int level, const char *line)
{
    assert(level == 0 && !strstr(line, "Café"));
    return 0;
}
int32_t sceUserServiceInitialize(void *p) { assert(!p); return 0; }
int32_t sceUserServiceGetInitialUser(int32_t *id) { *id = 42; return 0; }
int32_t sceSysmoduleLoadModule(enum OrbisSysModule id)
{
    assert(id == ORBIS_SYSMODULE_IME_DIALOG);
    return 0;
}
int32_t sceCommonDialogInitialize(void) { return 0; }
int32_t sceImeDialogInit(const OrbisImeDialogSetting *s, OrbisImeSettingsExtended *ext)
{
    assert(!ext && s->userId == 42 && !s->supportedLanguages);
    assert(!memcmp(s->inputTextBuffer, u"Café", sizeof u"Café"));
    ++starts;
    if (mode == 5)
        memset(s->inputTextBuffer, 0, 2);
    return mode == 1 ? -1 : 0;
}
OrbisDialogStatus sceImeDialogGetStatus(void)
{
    return mode == 2 ? ORBIS_DIALOG_STATUS_RUNNING : ORBIS_DIALOG_STATUS_STOPPED;
}
int32_t sceImeDialogGetResult(OrbisDialogResult *result)
{
    ++results;
    result->endstatus = starts == 2 || mode == 6 ? ORBIS_DIALOG_CANCEL : ORBIS_DIALOG_OK;
    return mode == 3 ? -1 : 0;
}
int32_t sceImeDialogTerm(void) { ++terms; return mode == 4 ? -1 : 0; }

int main(void)
{
    for (mode = 0; mode <= 6; ++mode) {
        starts = terms = results = 0;
        assert(probe() == (mode != 0));
        assert(starts == (mode ? 1 : 2));
        assert(terms == (mode == 1 ? 0 : starts));
        assert(results == (mode == 2 ? 0 : terms));
    }
}
