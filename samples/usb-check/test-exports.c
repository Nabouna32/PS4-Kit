// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef unsigned OrbisKernelModule;
typedef struct { size_t size; char name[256]; } OrbisKernelModuleInfo;
static unsigned mode, calls;
static int record(FILE *log, const char *line) { return fputs(line, log) >= 0; }
static int sceKernelGetModuleList(unsigned *out, size_t limit, size_t *count)
{
    assert(limit == 256);
    *count = mode == 3 ? 257 : 2;
    out[0] = 1;
    return mode == 2 ? -1 : 0;
}
static int sceKernelGetModuleInfo(unsigned handle, OrbisKernelModuleInfo *info)
{
    assert(info->size == sizeof *info);
    if (mode == 3) return -1;
    strcpy(info->name, handle && mode == 0 ? "/libSceUsbStorage.sprx" : "libSceUsbStorageAux.sprx");
    return 0;
}
static int sceKernelDlsym(unsigned handle, const char *name, void **out)
{
    assert(handle == 1 && mode == 0);
    ++calls;
    if (!strcmp(name, "sceUsbStorageGetDeviceList")) return -1;
    if (strcmp(name, "sceUsbStorageTerm")) *out = &calls;
    return 0;
}
#include "exports.inc"
static unsigned inits, lists, terms;
static int32_t init(void *attr)
{
    assert(!attr);
    ++inits;
    return mode == 5 ? -2 : 0;
}
static int32_t list(uint32_t *ids, int32_t *count)
{
    assert(ids && count && *count == 0);
    ++lists;
    *count = mode == 6 ? -1 : mode == 7 ? 257 : mode == 8 ? 0 : 2;
    if (mode == 9) ids[256] = 0;
    return mode == 10 ? -3 : 0;
}
static int32_t term(void)
{
    ++terms;
    return mode == 11 ? -4 : 0;
}

int main(void)
{
    int can_unload = 1;
    for (mode = 0; mode <= 3; ++mode) {
        assert(check_exports(stdout, &can_unload));
        assert(calls == 3);
    }
    for (mode = 4; mode <= 11; ++mode) {
        inits = lists = terms = 0;
        assert(count_devices(stdout, init, list, term, &can_unload));
        assert(inits == 1 && lists == (mode != 5) && terms == lists);
        assert(can_unload == (mode != 11));
    }
}
