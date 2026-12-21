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
    if (!strcmp(name, "sceUsbStorageRequestMap")) return -1;
    if (strcmp(name, "sceUsbStorageTerm")) *out = &calls;
    return 0;
}
#include "exports.inc"
int main(void)
{
    for (mode = 0; mode <= 3; ++mode) {
        assert(check_exports(stdout));
        assert(calls == 6);
    }
}
