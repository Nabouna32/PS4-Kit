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
    if (mode == 20) *count = 3;
    if (mode == 22) *count = 1;
    out[0] = 1;
    out[1] = 2;
    out[2] = 3;
    return mode == 2 ? -1 : 0;
}
static int sceKernelGetModuleInfo(unsigned handle, OrbisKernelModuleInfo *info)
{
    assert(info->size == sizeof *info);
    if (mode == 3) return -1;
    strcpy(info->name, handle == 1 && (mode == 0 || mode >= 17) ? "/libSceUsbStorage.sprx" : "libSceUsbStorageAux.sprx");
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
static unsigned waited;
static unsigned sleep(unsigned seconds) { waited += seconds; return 0; }
#include "exports.inc"
int32_t sceUsbStorageGetdentsOpen(uint32_t id, int32_t *fd, uint64_t *size)
{
    assert(id == 11);
    *fd = 7;
    *size = 32;
    return 0;
}
int32_t sceUsbStorageGetdentsRead(int32_t fd, void *data, uint64_t size, uint64_t *bytes)
{
    assert(fd == 7 && data && size == 32);
    *bytes = 0;
    return -2;
}
int32_t sceUsbStorageGetdentsClose(int32_t fd) { assert(fd == 7); return -3; }
static unsigned inits, lists, terms;
static int32_t init(void *attr)
{
    assert(!attr);
    ++inits;
    return mode == 5 ? -2 : 0;
}
static int32_t list(uint32_t *ids, int32_t *count)
{
    const int expected[] = {0, 8, 8, 0, 0, 8};
    assert(lists < 6 && ids && count && *count == expected[lists]);
    assert(waited == (lists < 2 ? 0u : lists < 4 ? 2u : 6u));
    assert(ids[0] == UINT32_MAX);
    ++lists;
    if (mode == 12) return 0;
    if (mode == 13 && (!*count || waited < 2)) { *count = 0; return 0; }
    ids[0] = 0;
    ids[1] = 1;
    *count = mode == 6 ? -1 : mode == 7 ? 257 : mode == 8 ? 0 : 2;
    if (mode == 9) ids[256] = 0;
    return mode == 10 ? -3 : 0;
}
static int32_t term(void)
{
    ++terms;
    return mode == 11 ? -4 : 0;
}

static unsigned info_calls;
static int32_t info(uint32_t id, UsbInfo *out)
{
    assert(!out->total && !out->available);
    ++info_calls;
    strcpy((char *)out->reserved, "PRIVATE_TEST");
    out->total = (uint64_t)8192 << 20;
    out->available = id == 1 ? 0 : (uint64_t)4096 << 20;
    if (mode == 15 && !id) return -5;
    if (mode == 16 && !id) out->available = out->total + 1;
    return 0;
}

int main(void)
{
    int can_unload = 1;
    for (mode = 0; mode <= 3; ++mode) {
        assert(check_exports(stdout, &can_unload));
        assert(calls == 4);
    }
    for (mode = 4; mode <= 13; ++mode) {
        waited = inits = lists = terms = 0;
        assert(count_devices(stdout, init, list, term, NULL, NULL, &can_unload));
        assert(inits == 1 && terms == (mode != 5));
        assert(lists == (mode == 5 ? 0u : mode == 6 || mode == 7 || mode == 9 ? 1u : 6u));
        assert(can_unload == (mode != 11));
    }
    puts("END_DELAYED");
    for (mode = 14; mode <= 16; ++mode) {
        waited = inits = lists = terms = info_calls = 0;
        assert(count_devices(stdout, init, list, term, info, NULL, &can_unload));
        assert(info_calls == 2 && terms == 1 && can_unload);
    }
    const uint32_t duplicate[] = {7, 7};
    info_calls = 0;
    assert(describe(stdout, info, duplicate, 2, NULL));
    assert(describe(stdout, info, NULL, 0, NULL));
    assert(info_calls == 0);
    DirectoryOps ops;
    for (mode = 17; mode <= 22; mode += 5) {
        assert(select_directory(stdout, &ops));
        int32_t fd = -1;
        uint64_t size = 0, bytes = 1;
        char data[32];
        assert(!ops.open_dir(11, &fd, &size));
        assert(ops.read_dir(fd, data, size, &bytes) == -2 && !bytes);
        assert(ops.close_dir(fd) == -3);
    }
    mode = 20;
    assert(select_directory(stdout, &ops));
    assert(!ops.open_dir && !ops.read_dir && !ops.close_dir);
}
