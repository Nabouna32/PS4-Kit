// SPDX-License-Identifier: MIT
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// Contrat expérimental de la sonde uniquement.
extern int32_t sceUsbStorageRequestMap(uint32_t, const char *, int32_t, uint64_t, char *, uint64_t *);
extern int32_t sceUsbStorageRequestUnmap(uint32_t, const char *);

static int usb_root(const char *path)
{
    const char *p;
    if (!strncmp(path, "/mnt/usb", 8)) p = path + 8;
    else if (!strncmp(path, "/usb", 4)) p = path + 4;
    else return 0;
    return *p >= '0' && *p <= '7' && (!p[1] || !strcmp(p + 1, "/"));
}

static int file_error(FILE *log, const char *step, int code)
{
    char line[128];
    snprintf(line, sizeof line, "USB284 file=%s error=%d\n", step, code);
    record(log, line);
    return 0;
}

static int test_files(FILE *log, const char *root, const char *name)
{
    if (!*name || strpbrk(name, "/\\") || !strcmp(name, ".") || !strcmp(name, ".."))
        return file_error(log, "name", EINVAL);
    char path[512];
    const char *sep = root[strlen(root) - 1] == '/' ? "" : "/";
    int n = snprintf(path, sizeof path, "%s%s%s", root, sep, name);
    if (n < 0 || (size_t)n >= sizeof path) return file_error(log, "path", ENAMETOOLONG);
    if (!record(log, "USB284 stage=video-read\n")) return 0;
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
            snprintf(line, sizeof line, "USB284 videoBytes=%ld\n", (long)got);
            ok = record(log, line);
        }
    }
    if (close(fd)) ok = file_error(log, "video-close", errno);
    if (!ok || !record(log, "USB284 stage=witness-create\n")) return 0;

    static const char marker[] = "PS4-Kit-USB284";
    n = snprintf(path, sizeof path, "%s%sPS4KIT284.TMP", root, sep);
    if (n < 0 || (size_t)n >= sizeof path) return file_error(log, "temp-path", ENAMETOOLONG);
    fd = open(path, O_CREAT | O_EXCL | O_RDWR | O_NOFOLLOW, 0600);
    if (fd < 0) return file_error(log, "create", errno);
    struct stat made, current;
    int known = !fstat(fd, &made);
    if (!known) ok = file_error(log, "temp-stat", errno);
    else if (!S_ISREG(made.st_mode) || made.st_dev != video.st_dev || !made.st_ino)
        ok = file_error(log, "temp-identity", EINVAL);
    else {
        ssize_t put = write(fd, marker, sizeof marker);
        if (put != sizeof marker) ok = file_error(log, "write", put < 0 ? errno : EIO);
        else if (fsync(fd)) ok = file_error(log, "sync", errno);
        else if (lseek(fd, 0, SEEK_SET) != 0) ok = file_error(log, "seek", errno);
        else {
            ssize_t got = read(fd, buf, sizeof marker);
            if (got != sizeof marker || memcmp(buf, marker, sizeof marker))
                ok = file_error(log, "verify", got < 0 ? errno : EIO);
            else ok = record(log, "USB284 witness=verified\n");
        }
    }
    if (close(fd)) ok = file_error(log, "temp-close", errno);
    if (!known || !made.st_ino || !S_ISREG(made.st_mode) || made.st_dev != video.st_dev ||
        stat(path, &current) || current.st_dev != made.st_dev || current.st_ino != made.st_ino)
        return file_error(log, "cleanup-identity", EINVAL);
    if (unlink(path)) return file_error(log, "unlink", errno);
    if (!stat(path, &current)) return file_error(log, "still-present", EEXIST);
    if (errno != ENOENT) return file_error(log, "absence", errno);
    return record(log, "USB284 witness=removed\n") && ok;
}

static int map_video(FILE *log, uint32_t id, const char *name)
{
    struct { char path[4096]; uint64_t guard; } mount = {{0}, UINT64_MAX};
    uint64_t features = 0;
    if (!record(log, "USB284 stage=map\n")) return 0;
    int32_t rc = sceUsbStorageRequestMap(id, "/", 0, 0, mount.path, &features);
    char line[128];
    snprintf(line, sizeof line, "USB284 map=%08x\n", (unsigned)rc);
    int ok = record(log, line);
    if (rc) return 0;
    if (ok && mount.guard == UINT64_MAX && memchr(mount.path, 0, sizeof mount.path) &&
        usb_root(mount.path))
        ok = test_files(log, mount.path, name);
    else ok = file_error(log, "unrecognized-root", EINVAL);
    rc = sceUsbStorageRequestUnmap(id, "/");
    snprintf(line, sizeof line, "USB284 unmap=%08x\n", (unsigned)rc);
    return record(log, line) && !rc && ok;
}
