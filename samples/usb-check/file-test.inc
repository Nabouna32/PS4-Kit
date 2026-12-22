// SPDX-License-Identifier: MIT
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// Contrat expérimental de la sonde uniquement.
extern int32_t sceUsbStorageRequestMap(uint32_t, const char *, int32_t, uint64_t, char *, uint64_t *);
extern int32_t sceUsbStorageRequestUnmap(uint32_t, const char *);

static int valid_mount(const char *path, const char *request)
{
    const char *p;
    if (!strncmp(path, "/mnt/usb", 8)) p = path + 8;
    else if (!strncmp(path, "/usb", 4)) p = path + 4;
    else return 0;
    if (*p < '0' || *p > '7') return 0;
    ++p;
    return !*p || !strcmp(p, "/") || !strcmp(p, request);
}

static int file_error(FILE *log, const char *step, int code)
{
    char line[128];
    snprintf(line, sizeof line, "USB291 file=%s error=%d\n", step, code);
    record(log, line);
    return 0;
}

static int read_video(FILE *log, const char *root, const char *name)
{
    if (!*name || strpbrk(name, "/\\") || !strcmp(name, ".") || !strcmp(name, ".."))
        return file_error(log, "name", EINVAL);
    char path[512];
    const char *sep = root[strlen(root) - 1] == '/' ? "" : "/";
    int n = snprintf(path, sizeof path, "%s%s%s", root, sep, name);
    if (n < 0 || (size_t)n >= sizeof path) return file_error(log, "path", ENAMETOOLONG);
    if (!record(log, "USB291 stage=video-read\n")) return 0;
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return file_error(log, "video-open", errno);
    struct stat video;
    unsigned char buf[4096];
    int ok = 1;
    if (fstat(fd, &video)) ok = file_error(log, "video-stat", errno);
    else if (!S_ISREG(video.st_mode)) ok = file_error(log, "video-type", EINVAL);
    else {
        ssize_t got = read(fd, buf, sizeof buf);
        if (got < 0) ok = file_error(log, "video-read", errno);
        else if (!got) ok = file_error(log, "video-empty", 0);
        else {
            char line[80];
            snprintf(line, sizeof line, "USB291 videoBytes=%ld\n", (long)got);
            ok = record(log, line);
        }
    }
    if (close(fd)) ok = file_error(log, "video-close", errno);
    return ok;
}

// Un refus du service est une mesure. Une erreur de libération arrête la série.
static int measure_map(FILE *log, uint32_t id, int index, const char *request, const char *video)
{
    struct { char path[4096]; uint64_t guard; } mount = {{0}, UINT64_MAX};
    struct { uint64_t value, guard; } features = {UINT64_MAX, UINT64_MAX};
    memset(mount.path, 0xa5, sizeof mount.path);
    char line[160];
    const char *scope = request[1] ? "child" : "root";
    snprintf(line, sizeof line, "USB291 stage=map index=%d scope=%s\n", index, scope);
    if (!record(log, line)) return 0;
    int32_t rc = sceUsbStorageRequestMap(id, request, 0, 0, mount.path, &features.value);
    int intact = mount.guard == UINT64_MAX && features.guard == UINT64_MAX;
    int terminated = memchr(mount.path, 0, sizeof mount.path) != NULL;
    int changed = 0;
    for (size_t i = 0; i < sizeof mount.path; ++i)
        if ((unsigned char)mount.path[i] != 0xa5) { changed = 1; break; }
    int accepted = !rc && intact && terminated && valid_mount(mount.path, request);
    snprintf(line, sizeof line, "USB291 index=%d scope=%s map=%08x guard=%d accepted=%d pathChanged=%d terminated=%d featuresChanged=%d\n",
             index, scope, (unsigned)rc, intact, accepted, changed, terminated, features.value != UINT64_MAX);
    int ok = record(log, line) && intact;
    if (rc) return ok;
    if (ok && accepted) {
        int fd = open(mount.path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        if (fd < 0) ok = file_error(log, "directory-open", errno);
        else if (close(fd)) ok = file_error(log, "directory-close", errno);
        else {
            ok = record(log, "USB291 directory-open=ok\n");
            if (ok && !request[1] && *video) ok = read_video(log, mount.path, video);
        }
    } else if (ok) ok = file_error(log, "unrecognized-root", EINVAL);
    rc = sceUsbStorageRequestUnmap(id, request);
    snprintf(line, sizeof line, "USB291 index=%d scope=%s unmap=%08x\n", index, scope, (unsigned)rc);
    return record(log, line) && !rc && ok;
}

static int compare_maps(FILE *log, uint32_t id, int index, const Summary *root)
{
    if (!measure_map(log, id, index, "/", root->video_name)) return 0;
    if (!safe_child(root->child)) return record(log, "USB291 skip=no-safe-child\n");
    char request[129];
    snprintf(request, sizeof request, "/%s", root->child);
    return measure_map(log, id, index, request, "");
}

static int compare_devices(FILE *log, const uint32_t ids[2], const Summary roots[2])
{
    if (!roots[0].complete || !roots[1].complete || roots[0].videos + roots[1].videos != 1)
        return record(log, "USB291 skip=not-video-target\n");
    for (int i = 0; i < 2; ++i)
        if (!compare_maps(log, ids[i], i, &roots[i])) return 0;
    return record(log, "USB291 comparison=complete\n");
}
