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

static int trace(FILE *file, const char *stage, int32_t rc, uint64_t bytes)
{
    char line[192];
    snprintf(line, sizeof(line), "VD2-168 " BUILD_ID " %lld %s rc=%#x bytes=%llu\n",
             (long long)time(NULL), stage, (unsigned)rc, (unsigned long long)bytes);
#ifdef __ORBIS__
    sceKernelDebugOutText(0, line);
#else
    fputs(line, stderr);
#endif
    return file && fputs(line, file) >= 0 && fflush(file) == 0;
}

static int multicast(FILE *file, int join, int leave)
{
    struct sockaddr_in local = {.sin_family = AF_INET};
#ifdef __ORBIS__
    local.sin_len = sizeof(local);
#endif
    socklen_t length = sizeof(local);
    struct ip_mreq group = {0};
    group.imr_multiaddr.s_addr = htonl(0xefff002aU);
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        trace(file, "SOCKET", errno, 0);
        return 0;
    }
    int joined = 0, ok = 0;
    const char *step = "BIND";
    if (bind(fd, (struct sockaddr *)&local, sizeof(local)))
        goto fail;
    step = "PORT";
    if (getsockname(fd, (struct sockaddr *)&local, &length))
        goto fail;
    if (length != sizeof(local) || !local.sin_port) {
        trace(file, "PORT_INVALID", -1, 0);
        goto done;
    }
    step = "JOIN";
    if (setsockopt(fd, IPPROTO_IP, join, &group, sizeof(group)))
        goto fail;
    joined = 1;
    if (!trace(file, "JOIN", 0, 0))
        goto done;
    local.sin_addr = group.imr_multiaddr;
    const char message[] = "KIT-VD2-A05";
    char received[sizeof(message) + 1];
    step = "SEND";
    ssize_t n = sendto(fd, message, sizeof(message), 0, (struct sockaddr *)&local, length);
    if (n < 0)
        goto fail;
    if (n != sizeof(message)) {
        trace(file, "SHORT_SEND", -1, n);
        goto done;
    }
    if (!trace(file, "SEND", 0, n))
        goto done;
    struct pollfd p = {.fd = fd, .events = POLLIN};
    step = "POLL";
    int ready = poll(&p, 1, 1200);
    if (ready < 0)
        goto fail;
    if (!ready || !(p.revents & POLLIN)) {
        trace(file, ready ? "POLL_ERROR" : "TIMEOUT", p.revents, 0);
        goto done;
    }
    step = "RECV";
    n = recv(fd, received, sizeof(received), MSG_DONTWAIT);
    if (n < 0)
        goto fail;
    ok = n == sizeof(message) && !memcmp(message, received, sizeof(message));
    ok &= trace(file, "RECV", ok ? 0 : -1, n);
    goto done;
fail:
    trace(file, step, errno, 0);
done:
    if (joined) {
        int rc = setsockopt(fd, IPPROTO_IP, leave, &group, sizeof(group));
        ok &= trace(file, "LEAVE", rc ? errno : 0, 0) && !rc;
    }
    if (close(fd)) {
        trace(file, "CLOSE", errno, 0);
        ok = 0;
    }
    return ok;
}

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

static int check_size(FILE *file)
{
#ifdef __ORBIS__
    _Static_assert(offsetof(struct stat, st_size) == 72, "SDK st_size offset");
#endif
    const char *path = DIR "/vd2-168.tmp";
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

int main(void)
{
    if (mkdir(DIR, 0777) && errno != EEXIST) {
        trace(NULL, "MKDIR_FAIL", errno, 0);
        return 1;
    }
    FILE *file = fopen(DIR "/vd2-168.log", "a");
    if (!file) {
        trace(NULL, "OPEN_FAIL", errno, 0);
        return 1;
    }
    int sizes = check_size(file);
    sizes &= trace(file, sizes ? "SIZE PASS" : "SIZE FAIL", sizes ? 0 : -1, 0);
    int net = multicast(file, IP_ADD_MEMBERSHIP, IP_DROP_MEMBERSHIP);
    int report = trace(file, net ? "NET PASS" : "NET FAIL", net ? 0 : -1, 0);
#ifdef __ORBIS__
    _Static_assert(IP_ADD_MEMBERSHIP == 12 && IP_DROP_MEMBERSHIP == 13, "SDK multicast");
#endif
    int ok = probe(file);
    int logged = trace(file, ok ? "END PASS" : "END FAIL", ok ? 0 : -1, 0);
    int closed = fclose(file);
    return !(sizes && net && report && ok && logged && !closed);
}
