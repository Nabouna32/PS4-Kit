// SPDX-License-Identifier: MIT
#include <ps4-kit/volumes.h>
#include <stdio.h>
#include <time.h>
#include <string.h>

#ifdef __ORBIS__
#define LOG_DIR "/data/ps4-kit"
extern int sceKernelDebugOutText(int, const char *);
#endif

static int record(FILE *log, const char *line)
{
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#endif
    return log && fputs(line, log) >= 0 && fflush(log) == 0;
}

int main(int argc, char **argv)
{
#ifdef __ORBIS__
    (void)argc; (void)argv;
    const char *root = "/mnt";
    if (mkdir(LOG_DIR, 0777) && errno != EEXIST) return 1;
    FILE *log = fopen(LOG_DIR "/usb-260.log", "a");
#else
    if (argc != 2 || argv[1][0] != '/' || strlen(argv[1]) > 220) return 2;
    const char *root = argv[1];
    FILE *log = stdout;
#endif
    char line[192];
    struct stat parent;
    int base = stat(root, &parent) ? errno : 0;
    snprintf(line, sizeof line, "USB260 BEGIN time=%lld parent=%d\n",
             (long long)time(NULL), base);
    int ok = record(log, line);
    for (int i = 0; i < 8; ++i) {
        char path[256];
        snprintf(path, sizeof path, "%s/usb%d", root, i);
        struct stat slot;
        int status = stat(path, &slot) ? errno : 0;
        int distinct = base || status ? -1 : slot.st_dev != parent.st_dev;
        int fd = open(path, O_RDONLY | O_NONBLOCK | O_DIRECTORY | O_NOFOLLOW, 0);
        int access_error = fd < 0 ? errno : 0;
        int close_error = fd >= 0 && close(fd) ? errno : 0;
        Ps4KitVolume volume;
        int capacity = ps4_kit_volume_probe(path, &volume);
        int changed = status || capacity ? -1 : volume.device != (uint64_t)slot.st_dev;
        snprintf(line, sizeof line,
                 "USB260 slot=%d stat=%d distinct=%d open=%d close=%d capacity=%d changed=%d MiB=%llu\n",
                 i, status, distinct, access_error, close_error, capacity, changed,
                 capacity ? 0ULL : (unsigned long long)(volume.total_bytes >> 20));
        ok &= record(log, line);
    }
    ok &= record(log, "USB260 END\n");
    if (log && fclose(log)) ok = 0;
    return ok ? 0 : 1;
}
