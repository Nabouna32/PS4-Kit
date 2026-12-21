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
             "USB276 phase=%s list=%08x truncated=%d matches=%u infoErrors=%u aux=%u\n",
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
        snprintf(line, sizeof line, "USB276 provider=%s %s rc=%08x present=%d\n",
                 provider, names[i], (unsigned)rc, out[i] != NULL);
        if (!record(log, line)) return 0;
    }
    return 1;
}

static int select_directory(FILE *log, DirectoryOps *ops)
{
    static const char *names[] = {
        "sceUsbStorageGetdentsOpen", "sceUsbStorageGetdentsRead", "sceUsbStorageGetdentsClose"
    };
    Modules m;
    *ops = (DirectoryOps){0};
    if (!inventory(log, "after-list", &m)) return 0;
    if (!m.complete || m.primary_count != 1 || m.auxiliary_count > 1)
        return record(log, "USB276 skip=ambiguous-modules\n");
    void *primary[3], *aux[3] = {0};
    if (!resolve_names(log, m.primary, "main", names, 3, primary)) return 0;
    if (m.auxiliary_count && !resolve_names(log, m.auxiliary, "aux", names, 3, aux)) return 0;
    // Un seul fournisseur pour le cycle complet, jamais de mélange.
    void **chosen = aux[0] && aux[1] && aux[2] ? aux : primary;
    if (!chosen[0] || !chosen[1] || !chosen[2])
        return record(log, "USB276 directory=unavailable\n");
    ops->open_dir = (int32_t (*)(uint32_t, int32_t *, uint64_t *))chosen[0];
    ops->read_dir = (int32_t (*)(int32_t, void *, uint64_t, uint64_t *))chosen[1];
    ops->close_dir = (int32_t (*)(int32_t))chosen[2];
    return record(log, chosen == aux ? "USB276 directory=aux\n" : "USB276 directory=main\n");
}

static int check_exports(FILE *log, int *can_unload)
{
    static const char *names[] = {
        "sceUsbStorageInit", "sceUsbStorageGetDeviceList", "sceUsbStorageTerm",
        "sceUsbStorageGetDeviceInfo"
    };
    Modules m;
    if (!inventory(log, "before-init", &m)) return 0;
    if (!m.complete || m.primary_count != 1) return record(log, "USB276 skip=module-list\n");
    void *resolved[4];
    if (!resolve_names(log, m.primary, "main", names, 4, resolved)) return 0;
    return count_devices(log, (UsbInit)resolved[0], (UsbList)resolved[1],
                         (UsbTerm)resolved[2], (UsbGetInfo)resolved[3], select_directory, can_unload);
}
