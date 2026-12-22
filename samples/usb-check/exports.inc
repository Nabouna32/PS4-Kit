// SPDX-License-Identifier: MIT
#include "enumerate.inc"

typedef struct {
    OrbisKernelModule primary, auxiliary;
    unsigned primary_count, auxiliary_count;
    int complete;
} Modules;

static int inventory(FILE *log, const char *phase, Modules *m)
{
    *m = (Modules){0};
    OrbisKernelModule handles[256] = {0};
    size_t count = 0;
    unsigned errors = 0;
    int rc = sceKernelGetModuleList(handles, 256, &count);
    for (size_t i = 0; !rc && i < count && i < 256; ++i) {
        OrbisKernelModuleInfo info = {0};
        info.size = sizeof info;
        if (sceKernelGetModuleInfo(handles[i], &info)) {
            ++errors;
            continue;
        }
        info.name[sizeof info.name - 1] = 0;
        const char *last = strrchr(info.name, '/');
        const char *name = last ? last + 1 : info.name;
        if (!strcmp(name, "libSceUsbStorage.sprx") || !strcmp(name, "libSceUsbStorage")) {
            m->primary = handles[i];
            ++m->primary_count;
        } else if (!strcmp(name, "libSceUsbStorageAux.sprx") || !strcmp(name, "libSceUsbStorageAux")) {
            m->auxiliary = handles[i];
            ++m->auxiliary_count;
        }
    }
    m->complete = !rc && !errors && count <= 256;
    char line[160];
    snprintf(line, sizeof line,
             "USB284 phase=%s list=%08x truncated=%d matches=%u infoErrors=%u aux=%u\n",
             phase, (unsigned)rc, count > 256, m->primary_count, errors, m->auxiliary_count);
    return record(log, line);
}

static int resolve_names(FILE *log, OrbisKernelModule module, const char *provider,
                         const char *const *names, size_t count, void **out)
{
    for (size_t i = 0; i < count; ++i) {
        void *symbol = NULL;
        int rc = sceKernelDlsym(module, names[i], &symbol);
        out[i] = rc ? NULL : symbol;
        char line[160];
        snprintf(line, sizeof line, "USB284 provider=%s %s rc=%08x present=%d\n",
                 provider, names[i], (unsigned)rc, out[i] != NULL);
        if (!record(log, line)) return 0;
    }
    return 1;
}

// Contrat expérimental limité à la sonde. Les appels directs conservent
// les imports de fonctions dans la table de liaison de l’exécutable.
extern int32_t sceUsbStorageGetdentsOpen(uint32_t, int32_t *, uint64_t *);
extern int32_t sceUsbStorageGetdentsRead(int32_t, void *, uint64_t, uint64_t *);
extern int32_t sceUsbStorageGetdentsClose(int32_t);

static int32_t open_root(uint32_t id, int32_t *fd, uint64_t *size)
{
    return sceUsbStorageGetdentsOpen(id, fd, size);
}

static int32_t read_root(int32_t fd, void *data, uint64_t size, uint64_t *bytes)
{
    return sceUsbStorageGetdentsRead(fd, data, size, bytes);
}

static int32_t close_root(int32_t fd)
{
    return sceUsbStorageGetdentsClose(fd);
}

static int select_directory(FILE *log, DirectoryOps *ops)
{
    Modules m;
    *ops = (DirectoryOps){0};
    if (!inventory(log, "after-list", &m)) return 0;
    if (!m.complete || m.primary_count != 1 || m.auxiliary_count > 1)
        return record(log, "USB284 skip=ambiguous-modules\n");
    if (!record(log, "USB284 directory=linked-aux\n")) return 0;
    *ops = (DirectoryOps){open_root, read_root, close_root};
    return 1;
}

static int check_exports(FILE *log, int *can_unload)
{
    static const char *names[] = {
        "sceUsbStorageInit", "sceUsbStorageGetDeviceList", "sceUsbStorageTerm",
        "sceUsbStorageGetDeviceInfo"
    };
    Modules m;
    if (!inventory(log, "before-init", &m)) return 0;
    if (!m.complete || m.primary_count != 1) return record(log, "USB284 skip=module-list\n");
    void *resolved[4];
    if (!resolve_names(log, m.primary, "main", names, 4, resolved)) return 0;
    return count_devices(log, (UsbInit)resolved[0], (UsbList)resolved[1],
                         (UsbTerm)resolved[2], (UsbGetInfo)resolved[3], select_directory, can_unload);
}
