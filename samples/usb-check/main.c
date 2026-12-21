// SPDX-License-Identifier: MIT
#include <ps4-kit/volumes.h>
#include <stdio.h>
#include <time.h>
#include <string.h>

#ifdef __ORBIS__
#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#define LOG_DIR "/data/ps4-kit"
#endif

static int record(FILE *log, const char *line)
{
#ifdef __ORBIS__
    sceKernelDebugOutText(0, "%s", line);
#endif
    return log && fputs(line, log) >= 0 && fflush(log) == 0;
}

#ifdef __ORBIS__
static int scan(FILE *log, const char *root);
#include "exports.inc"
#endif

typedef struct {
    struct stat posix, native;
    int posix_rc, native_rc;
} Identity;

static int inspect(FILE *log, const char *path, const char *label,
                   const Identity *parent, Identity *id)
{
    char line[320];
    const int flags = O_RDONLY | O_NONBLOCK | O_DIRECTORY | O_NOFOLLOW;
    memset(id, 0, sizeof *id);
    id->posix_rc = stat(path, &id->posix) ? errno : 0;
    int fd = open(path, flags, 0);
    int access_error = fd < 0 ? errno : 0;
    int identity = -1, space = -1, capacity = -1, close_error = -1;
    struct stat current = {0};
    Ps4KitVolume volume;
    if (fd >= 0) {
        struct statvfs fs = {0};
        errno = 0;
        identity = fstat(fd, &current) ? (errno ? errno : EIO) : 0;
        errno = 0;
#ifdef __ORBIS__
        int rc = __wrap_fstatvfs(fd, &fs);
#else
        int rc = fstatvfs(fd, &fs);
#endif
        space = rc ? (errno ? errno : EIO) : 0;
        if (!space)
            capacity = ps4_kit_volume_capacity(&volume, 0, fs.f_frsize, fs.f_blocks, fs.f_bavail);
        close_error = close(fd) ? errno : 0;
    }
    int distinct = !parent || parent->posix_rc || id->posix_rc ? -1 :
                   id->posix.st_dev != parent->posix.st_dev;
    int changed = id->posix_rc || identity ? -1 : current.st_dev != id->posix.st_dev;
    snprintf(line, sizeof line,
             "USB276 %s stat=%d distinct=%d open=%d close=%d capacity=%d changed=%d fstat=%d space=%d MiB=%llu\n",
             label, id->posix_rc, distinct, access_error, close_error, capacity, changed, identity, space,
             capacity ? 0ULL : (unsigned long long)(volume.total_bytes >> 20));
    int ok = record(log, line);
#ifdef __ORBIS__
    id->native_rc = sceKernelStat(path, &id->native);
    int handle = sceKernelOpen(path, flags, 0);
    OrbisKernelStat by_fd = {0};
    int kfd = handle < 0 ? -1 : sceKernelFstat(handle, &by_fd);
    int kchanged = id->native_rc || kfd ? -1 : id->native.st_dev != by_fd.st_dev;
    int path_diff = id->native_rc || id->posix_rc ? -1 : id->native.st_dev != id->posix.st_dev;
    int fd_diff = identity || kfd ? -1 : current.st_dev != by_fd.st_dev;
    int closed = handle < 0 ? 0 : sceKernelClose(handle);
    int native_distinct = !parent || parent->native_rc || id->native_rc ? -1 :
                          id->native.st_dev != parent->native.st_dev;
    snprintf(line, sizeof line,
             "USB276 %s kstat=%08x distinct=%d kopen=%08x kclose=%08x kfstat=%08x kchanged=%d pathDiff=%d fdDiff=%d\n",
             label, (unsigned)id->native_rc, native_distinct,
             handle < 0 ? (unsigned)handle : 0u, (unsigned)closed,
             (unsigned)kfd, kchanged, path_diff, fd_diff);
    ok &= record(log, line);
#endif
    return ok;
}

static int scan(FILE *log, const char *root)
{
    char line[64], path[256];
    int ok = 1;
    Identity base, slot, control, top;
    snprintf(path, sizeof path, "%s/", root);
    ok &= inspect(log, path, "/", NULL, &top);
    const char *controls[] = {"/data", "/app0", "/usb"};
    for (size_t i = 0; i < sizeof controls / sizeof *controls; ++i) {
        snprintf(path, sizeof path, "%s%s", root, controls[i]);
        ok &= inspect(log, path, controls[i], NULL, &control);
    }
    snprintf(path, sizeof path, "%s/mnt", root);
    ok &= inspect(log, path, "/mnt", NULL, &base);
    for (int i = 0; i < 8; ++i) {
        snprintf(path, sizeof path, "%s/mnt/usb%d", root, i);
        snprintf(line, sizeof line, "slot=%d", i);
        ok &= inspect(log, path, line, &base, &slot);
        snprintf(path, sizeof path, "%s/usb%d", root, i);
        snprintf(line, sizeof line, "/usb%d", i);
        ok &= inspect(log, path, line, &top, &slot);
    }
    return ok;
}

int main(int argc, char **argv)
{
#ifdef __ORBIS__
    (void)argc; (void)argv;
    const char *root = "";
    if (mkdir(LOG_DIR, 0777) && errno != EEXIST) return 1;
    FILE *log = fopen(LOG_DIR "/usb-276.log", "a");
#else
    if (argc != 2 || argv[1][0] != '/' || strlen(argv[1]) > 220) return 2;
    const char *root = argv[1];
    FILE *log = stdout;
#endif
    char line[128];
    snprintf(line, sizeof line, "USB276 BEGIN time=%lld\n", (long long)time(NULL));
    int ok = record(log, line);
    ok &= scan(log, root);
#ifdef __ORBIS__
    Modules initial;
    ok &= inventory(log, "before-load", &initial);
    int can_unload = 1;
    int module = sceSysmoduleIsLoaded(ORBIS_SYSMODULE_USB_STORAGE);
    int automount = sceSysmoduleIsLoaded(ORBIS_SYSMODULE_AUTO_MOUNTER_CLIENT);
    snprintf(line, sizeof line, "USB276 before UsbStorage=%08x AutoMounter=%08x\n",
             (unsigned)module, (unsigned)automount);
    ok &= record(log, line);
    if (ok && !module) ok &= check_exports(log, &can_unload);
    if (ok && module != 0) {
        int load = sceSysmoduleLoadModule(ORBIS_SYSMODULE_USB_STORAGE);
        snprintf(line, sizeof line, "USB276 load=%08x\n", (unsigned)load);
        ok &= record(log, line);
        if (!load) {
            module = sceSysmoduleIsLoaded(ORBIS_SYSMODULE_USB_STORAGE);
            snprintf(line, sizeof line, "USB276 after UsbStorage=%08x\n", (unsigned)module);
            ok &= record(log, line);
            if (ok && !module) ok &= check_exports(log, &can_unload);
            if (can_unload) {
                int unload = sceSysmoduleUnloadModule(ORBIS_SYSMODULE_USB_STORAGE);
                snprintf(line, sizeof line, "USB276 unload=%08x\n", (unsigned)unload);
            } else {
                snprintf(line, sizeof line, "USB276 skip=unload-after-term-error\n");
            }
            ok &= record(log, line);
        }
    }
#endif
    ok &= record(log, "USB276 END\n");
    if (log && fclose(log)) ok = 0;
    return ok ? 0 : 1;
}
