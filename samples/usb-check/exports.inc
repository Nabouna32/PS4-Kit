// SPDX-License-Identifier: MIT
// Vérifier les noms sans appeler les fonctions ni enregistrer les adresses.
static int check_exports(FILE *log)
{
    static const char *names[] = {
        "sceUsbStorageInit", "sceUsbStorageGetDeviceList",
        "sceUsbStorageGetDeviceInfo", "sceUsbStorageRequestMap",
        "sceUsbStorageIsExist", "sceUsbStorageTerm"
    };
    OrbisKernelModule handles[256] = {0};
    size_t count = 0;
    int rc = sceKernelGetModuleList(handles, 256, &count);
    char line[160];
    snprintf(line, sizeof line, "USB266 list=%08x truncated=%d\n", (unsigned)rc, count > 256);
    int ok = record(log, line);
    if (rc) return ok;
    unsigned matches = 0, errors = 0;
    for (size_t i = 0; i < count && i < 256; ++i) {
        OrbisKernelModuleInfo info = {0};
        info.size = sizeof info;
        if (sceKernelGetModuleInfo(handles[i], &info)) {
            ++errors;
            continue;
        }
        info.name[sizeof info.name - 1] = 0;
        const char *last = strrchr(info.name, '/');
        const char *name = last ? last + 1 : info.name;
        if (strcmp(name, "libSceUsbStorage.sprx") && strcmp(name, "libSceUsbStorage"))
            continue;
        ++matches;
        for (size_t j = 0; j < sizeof names / sizeof *names; ++j) {
            void *symbol = NULL;
            int result = sceKernelDlsym(handles[i], names[j], &symbol);
            snprintf(line, sizeof line, "USB266 %s rc=%08x present=%d\n",
                     names[j], (unsigned)result, !result && symbol != NULL);
            ok &= record(log, line);
        }
    }
    snprintf(line, sizeof line, "USB266 matches=%u infoErrors=%u\n", matches, errors);
    return record(log, line) && ok;
}
