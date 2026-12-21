// SPDX-License-Identifier: MIT
#include <fcntl.h>
#include <errno.h>
#include <stddef.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>

#ifdef __ORBIS__
#define DIR "/data/ps4-kit"
extern int sceKernelDebugOutText(int, const char *);
#else
#define DIR "."
#endif

typedef struct {
    uint64_t size;
    uint64_t bytes;
    void *address;
} ComputeInfo;

_Static_assert(sizeof(ComputeInfo) == 24, "ABI Videodec2");
extern int32_t sceSysmoduleLoadModule(uint32_t);
extern int32_t sceVideodec2QueryComputeMemoryInfo(ComputeInfo *);

static uint64_t time_us(void);
static uint64_t debug_us, file_us;

static int trace(FILE *file, const char *stage, int32_t rc, uint64_t bytes)
{
    char line[192];
    snprintf(line, sizeof(line), "VD2-193 " BUILD_ID " %lld %s rc=%#x bytes=%llu\n",
             (long long)time(NULL), stage, (unsigned)rc, (unsigned long long)bytes);
    uint64_t begin = time_us();
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stderr);
#endif
    uint64_t sent = time_us();
    int ok = file && fputs(line, file) >= 0 && fflush(file) == 0;
    uint64_t written = time_us();
    if (!begin || sent < begin || written < sent) return 0;
    debug_us += sent - begin;
    file_us += written - sent;
    return ok;
}

#ifndef VIDEO_ONLY
#include "multicast.inc"
#endif

typedef struct {
    uint64_t size;
    uint16_t pipe, queue;
    uint8_t check, reserved[3];
} QueueConfig;

_Static_assert(sizeof(QueueConfig) == 16, "ABI ComputeConfig");
extern size_t sceKernelGetDirectMemorySize(void);
extern int sceKernelAllocateDirectMemory(off_t, off_t, size_t, size_t, int, off_t *);
extern int sceKernelMapDirectMemory(void **, size_t, int, int, off_t, size_t);
extern int sceKernelMunmap(void *, size_t);
extern int sceKernelReleaseDirectMemory(off_t, size_t);
extern int sceVideodec2AllocateComputeQueue(const QueueConfig *, const ComputeInfo *, void **);
extern int sceVideodec2ReleaseComputeQueue(void *);

#include "decoder.inc"

static int exercise_queue(FILE *file, uint64_t requested)
{
    const size_t page = 16384;
    if (!requested || requested > 16 * 1024 * 1024) {
        trace(file, "SIZE_REFUSED", -1, requested);
        return 0;
    }
    const size_t length = (requested + page - 1) & ~(page - 1);
    const size_t limit = sceKernelGetDirectMemorySize();
    if (limit < length || limit > INT64_MAX) {
        trace(file, "LIMIT_REFUSED", -1, limit);
        return 0;
    }
    off_t offset = -1;
    int rc = sceKernelAllocateDirectMemory(0, limit, length, page, 0, &offset);
    int logged = trace(file, "ALLOC", rc, length);
    if (rc)
        return 0;
    if (offset < 0 || (uint64_t)offset > limit - length || offset % page) {
        trace(file, "OFFSET_INVALID", -1, 0);
        return 0;
    }
    int ok = 0;
    void *base = NULL;
    rc = sceKernelMapDirectMemory(&base, length, 0x33, 0, offset, page);
    logged &= trace(file, "MAP", rc, length);
    if (!rc) {
        if (!base || (uintptr_t)base % page) {
            trace(file, "MAP_INVALID", -1, 0);
            return 0;
        }
        if (logged) {
            QueueConfig config = {.size = sizeof(config)};
            ComputeInfo memory = {sizeof(memory), length, base};
            void *queue = NULL;
            rc = sceVideodec2AllocateComputeQueue(&config, &memory, &queue);
            logged &= trace(file, "CREATE", rc, length);
            if ((rc == 0) != (queue != NULL)) {
                trace(file, "OWNERSHIP_UNKNOWN", -1, 0);
                return 0;
            }
            if (!rc) {
                enum Outcome result = logged ? decoder(file, queue) : FAILED;
                if (result == UNKNOWN) {
                    trace(file, "AVC_OWNERSHIP_UNKNOWN", -1, 0);
                    return 0;
                }
                rc = sceVideodec2ReleaseComputeQueue(queue);
                logged &= trace(file, "RELEASE", rc, 0);
                if (rc)
                    return 0; // La file peut encore utiliser le tampon.
                ok = result == PASSED;
            }
        }
        rc = sceKernelMunmap(base, length);
        logged &= trace(file, "UNMAP", rc, length);
        if (rc)
            return 0;
    }
    rc = sceKernelReleaseDirectMemory(offset, length);
    logged &= trace(file, "FREE", rc, length);
    return ok && logged && !rc;
}

static int probe(FILE *file)
{
    if (!trace(file, "BEGIN", 0, 0))
        return 0;
    int32_t rc = sceSysmoduleLoadModule(0xcf);
    if (!trace(file, "LOAD", rc, 0) || rc != 0)
        return 0;

    struct {
        ComputeInfo info;
        uint64_t guard[8];
    } result = {{sizeof(ComputeInfo), 0, NULL}, {0}};
    rc = sceVideodec2QueryComputeMemoryInfo(&result.info);
    if (!trace(file, "QUERY", rc, result.info.bytes) || rc != 0)
        return 0;
    for (unsigned i = 0; i < 8; ++i)
        if (result.guard[i] != 0)
            return 0;
    return result.info.size == sizeof(ComputeInfo) && result.info.bytes != 0 &&
           result.info.address == NULL && exercise_queue(file, result.info.bytes);
}

#ifndef VIDEO_ONLY
static int check_size(FILE *file)
{
#ifdef __ORBIS__
    _Static_assert(offsetof(struct stat, st_size) == 72, "SDK st_size offset");
#endif
    const char *path = DIR "/vd2-193.tmp";
    int fd = open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0) {
        trace(file, "STAT_OPEN", errno, 0);
        return 0;
    }
    static const char data[4099] = {1};
    struct Sample { struct stat value; unsigned char guard[128]; } a = {0}, b = {0};
    memset(a.guard, 0xa5, sizeof(a.guard));
    memset(b.guard, 0xa5, sizeof(b.guard));
    ssize_t written = write(fd, data, sizeof(data));
    off_t end = lseek(fd, 0, SEEK_END);
    int ok = written == sizeof(data) && end == written;
    int rc = stat(path, &a.value);
    ok &= trace(file, "STAT", rc ? errno : 0, a.value.st_size) && !rc && a.value.st_size == end;
    rc = fstat(fd, &b.value);
    ok &= trace(file, "FSTAT", rc ? errno : 0, b.value.st_size) && !rc && b.value.st_size == end;
    for (unsigned i = 0; i < sizeof(a.guard); ++i)
        ok &= a.guard[i] == 0xa5 && b.guard[i] == 0xa5;
    ok &= close(fd) == 0;
    ok &= unlink(path) == 0;
    return ok;
}

#endif

int main(void)
{
    if (mkdir(DIR, 0777) && errno != EEXIST) {
        trace(NULL, "MKDIR_FAIL", errno, 0);
        return 1;
    }
    FILE *file = fopen(DIR "/vd2-193.log", "a");
    if (!file) {
        trace(NULL, "OPEN_FAIL", errno, 0);
        return 1;
    }
    int auxiliary = 1;
#ifndef VIDEO_ONLY
    int sizes = check_size(file);
    sizes &= trace(file, sizes ? "SIZE PASS" : "SIZE FAIL", sizes ? 0 : -1, 0);
    int measured = 0;
    int net = multicast(file, &measured);
    int diagnostic = trace(file, measured ? "MATRIX_COMPLETE" : "MATRIX_INCOMPLETE", measured ? 0 : -1, 0);
    int report = trace(file, net ? "NET_AUTO PASS" : "NET_AUTO FAIL", net ? 0 : -1, 0);
#ifdef __ORBIS__
    _Static_assert(IP_MULTICAST_IF == 9 && IP_MULTICAST_TTL == 10, "SDK multicast IPv4");
    _Static_assert(IP_ADD_MEMBERSHIP == 12 && IP_DROP_MEMBERSHIP == 13, "SDK multicast");
#endif
    auxiliary = sizes && measured && diagnostic && net && report;
#endif
    int ok = probe(file);
    int logged = trace(file, ok ? "END PASS" : "END FAIL", ok ? 0 : -1, 0);
    int closed = fclose(file);
    return !(auxiliary && ok && logged && !closed);
}
