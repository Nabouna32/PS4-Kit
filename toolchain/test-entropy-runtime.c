// SPDX-License-Identifier: MIT
// Doubles du contrat système ; aucun octet d'entropie réel n'est acquis.
#define _GNU_SOURCE 1
#define getrandom kit_getrandom
#define getentropy kit_getentropy
#define sysctl fake_sysctl
#define open fake_open
#define fstat fake_fstat
#define read fake_read
#define close fake_close
#include "../runtime/ps4_random.c"
#undef close
#undef read
#undef fstat
#undef open
#undef sysctl
#undef getentropy
#undef getrandom
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum SysMode { SYS_OK, SYS_SHORT, SYS_ABSENT, SYS_DENIED, SYS_EIO,
               SYS_ZERO, SYS_OVERSIZE, SYS_EINTR, SYS_NO_ERRNO, SYS_PARTIAL_ABSENT, SYS_PARTIAL_EINTR };
enum DeviceMode { DEVICE_OK, DEVICE_SHORT, DEVICE_OPEN_ERROR, DEVICE_ALIAS,
                  DEVICE_STAT_ERROR, DEVICE_REGULAR, DEVICE_READ_ERROR,
                  DEVICE_ZERO, DEVICE_OVERSIZE, DEVICE_EAGAIN, DEVICE_CLOSE_ERROR,
                  DEVICE_READ_AND_CLOSE_ERROR };
static enum SysMode sys_mode;
static enum DeviceMode dev_mode;
static unsigned sys_calls, open_calls, stat_calls, read_calls, close_calls;
static size_t sys_bytes, dev_bytes;
static const char* last_path;
static int last_flags;

static void reset(enum SysMode sys, enum DeviceMode dev) {
    sys_mode = sys;
    dev_mode = dev;
    sys_calls = open_calls = stat_calls = read_calls = close_calls = 0;
    sys_bytes = dev_bytes = 0;
    last_path = NULL;
    last_flags = 0;
    errno = EBUSY;
}

int fake_sysctl(const int* name, unsigned int namelen, void* oldp, size_t* oldlenp,
                const void* newp, size_t newlen) {
    assert(namelen == 2 && name[0] == CTL_KERN && name[1] == KERN_ARND);
    assert(newp == NULL && newlen == 0 && *oldlenp && *oldlenp <= 256);
    ++sys_calls;
    switch (sys_mode) {
    case SYS_ABSENT: errno = ENOSYS; return -1;
    case SYS_DENIED: errno = EACCES; return -1;
    case SYS_EIO: errno = EIO; return -1;
    case SYS_EINTR: errno = EINTR; return -1;
    case SYS_NO_ERRNO: return -1;
    case SYS_ZERO: *oldlenp = 0; return 0;
    case SYS_OVERSIZE: ++*oldlenp; return 0;
    case SYS_SHORT: if (*oldlenp > 1) *oldlenp /= 2; break;
    case SYS_PARTIAL_ABSENT:
        if (sys_calls > 1) { errno = ENOSYS; return -1; }
        break;
    case SYS_PARTIAL_EINTR:
        if (sys_calls > 1) { errno = EINTR; return -1; }
        break;
    case SYS_OK: break;
    }
    memset(oldp, 0x5a, *oldlenp);
    sys_bytes += *oldlenp;
    return 0;
}

int fake_open(const char* path, int flags, ...) {
    ++open_calls;
    last_path = path;
    last_flags = flags;
    assert((flags & O_ACCMODE) == O_RDONLY);
    assert(flags & O_NOFOLLOW);
    if (dev_mode == DEVICE_OPEN_ERROR) { errno = EACCES; return -1; }
    if (dev_mode == DEVICE_ALIAS && open_calls == 1) {
        assert(strcmp(path, "/dev/urandom") == 0);
        errno = ELOOP; return -1;
    }
    return 17;
}

int fake_fstat(int fd, struct stat* identity) {
    assert(fd == 17);
    ++stat_calls;
    if (dev_mode == DEVICE_STAT_ERROR) { errno = EIO; return -1; }
    identity->st_mode = dev_mode == DEVICE_REGULAR ? S_IFREG : S_IFCHR;
    return 0;
}

ssize_t fake_read(int fd, void* buf, size_t length) {
    assert(fd == 17 && length != 0);
    ++read_calls;
    switch (dev_mode) {
    case DEVICE_READ_ERROR: case DEVICE_READ_AND_CLOSE_ERROR:
        errno = EIO; return -1;
    case DEVICE_ZERO: return 0;
    case DEVICE_OVERSIZE: return (ssize_t)length + 1;
    case DEVICE_EAGAIN: errno = EAGAIN; return -1;
    case DEVICE_SHORT: if (length > 1) length /= 2; break;
    default: break;
    }
    memset(buf, 0x7b, length);
    dev_bytes += length;
    return (ssize_t)length;
}

int fake_close(int fd) {
    assert(fd == 17);
    ++close_calls;
    if (dev_mode == DEVICE_CLOSE_ERROR || dev_mode == DEVICE_READ_AND_CLOSE_ERROR) {
        errno = EBADF;
        return -1;
    }
    return 0;
}

static void expect(int error, ssize_t returned) {
    assert(returned == -1 && errno == error);
}

int main(void) {
    unsigned char data[600];
    reset(SYS_OK, DEVICE_OK);
    assert(kit_getrandom(data, sizeof data, 0) == (ssize_t)sizeof data);
    assert(sys_calls == 3 && sys_bytes == sizeof data && open_calls == 0);
    for (size_t i = 0; i < sizeof data; ++i) assert(data[i] == 0x5a);
    reset(SYS_SHORT, DEVICE_OK);
    assert(kit_getrandom(data, sizeof data, GRND_NONBLOCK) == (ssize_t)sizeof data);
    assert(sys_calls > 3 && sys_bytes == sizeof data && open_calls == 0);

    reset(SYS_OK, DEVICE_OK);
    assert(kit_getentropy(NULL, 0) == 0);
    assert(kit_getrandom(NULL, 0, 0) == 0);
    expect(EFAULT, kit_getrandom(NULL, 1, 0));
    expect(EFAULT, kit_getentropy(NULL, 1));
    expect(EIO, kit_getentropy(data, 257));
    expect(EINVAL, kit_getrandom(data, 1, ~(GRND_NONBLOCK | GRND_RANDOM)));
    expect(EINVAL, kit_getrandom(data, (size_t)SSIZE_MAX + 1U, 0));
    assert(!sys_calls && !open_calls);

    reset(SYS_ABSENT, DEVICE_SHORT);
    assert(kit_getentropy(data, 256) == 0 && open_calls == 1 && read_calls > 1);
    assert(stat_calls == 1 && close_calls == 1 && dev_bytes == 256);
    assert(strcmp(last_path, "/dev/urandom") == 0 && !(last_flags & O_NONBLOCK));
    for (size_t i = 0; i < 256; ++i) assert(data[i] == 0x7b);

    reset(SYS_PARTIAL_ABSENT, DEVICE_OK);
    assert(kit_getrandom(data, sizeof data, 0) == (ssize_t)sizeof data);
    assert(sys_calls == 2 && sys_bytes == 256 && dev_bytes == sizeof data);
    for (size_t i = 0; i < sizeof data; ++i) assert(data[i] == 0x7b);
    reset(SYS_PARTIAL_EINTR, DEVICE_OK);
    expect(EINTR, kit_getrandom(data, sizeof data, 0));
    assert(sys_calls == 2 && sys_bytes == 256 && open_calls == 0);

    reset(SYS_DENIED, DEVICE_OK);
    assert(kit_getrandom(data, 17, GRND_NONBLOCK | GRND_RANDOM) == 17);
    assert(strcmp(last_path, "/dev/random") == 0 && (last_flags & O_NONBLOCK));
    reset(SYS_ABSENT, DEVICE_ALIAS);
    assert(kit_getrandom(data, 2, GRND_NONBLOCK) == 2 && open_calls == 2);
    assert(strcmp(last_path, "/dev/random") == 0 && (last_flags & O_NONBLOCK));
    assert(stat_calls == 1 && close_calls == 1);

    // Nonblocking zero must be returned to the caller, not hidden by a blocking read.
    reset(SYS_ZERO, DEVICE_OK);
    expect(EAGAIN, kit_getrandom(data, 1, GRND_NONBLOCK));
    assert(open_calls == 0);
    reset(SYS_ZERO, DEVICE_OK);
    assert(kit_getrandom(data, 1, 0) == 1 && open_calls == 1);

    const enum SysMode bad_sys[] = {SYS_EIO, SYS_OVERSIZE, SYS_EINTR, SYS_NO_ERRNO};
    const int sys_errors[] = {EIO, EOVERFLOW, EINTR, EIO};
    for (size_t i = 0; i < sizeof bad_sys / sizeof bad_sys[0]; ++i) {
        reset(bad_sys[i], DEVICE_OK);
        expect(sys_errors[i], kit_getrandom(data, 5, 0));
        assert(open_calls == 0);
    }

    const enum DeviceMode bad_dev[] = {DEVICE_OPEN_ERROR, DEVICE_STAT_ERROR, DEVICE_REGULAR,
        DEVICE_READ_ERROR, DEVICE_ZERO, DEVICE_OVERSIZE, DEVICE_EAGAIN, DEVICE_CLOSE_ERROR,
        DEVICE_READ_AND_CLOSE_ERROR};
    const int dev_errors[] = {EACCES, EIO, ENODEV, EIO, EIO, EOVERFLOW, EAGAIN, EBADF, EIO};
    for (size_t i = 0; i < sizeof bad_dev / sizeof bad_dev[0]; ++i) {
        reset(SYS_ABSENT, bad_dev[i]);
        expect(dev_errors[i], kit_getrandom(data, 10, GRND_NONBLOCK));
        assert(open_calls == 1);
        assert(close_calls == (bad_dev[i] == DEVICE_OPEN_ERROR ? 0U : 1U));
        if (bad_dev[i] == DEVICE_STAT_ERROR || bad_dev[i] == DEVICE_REGULAR)
            assert(read_calls == 0);
    }
    puts("Contrat entropie Kit : source, limites, flags, retours et fermeture PASS");
    return 0;
}
