// SPDX-License-Identifier: MIT
#include <cassert>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <sys/statvfs.h>

extern "C" int __wrap_statvfs(const char*, struct statvfs*);
extern "C" int __wrap_fstatvfs(int, struct statvfs*);
static int last_fd;
static bool fail;

extern "C" int _fstatfs(int fd, void* data) {
    last_fd = fd;
    if (fail) {
        errno = EIO;
        return -1;
    }
    const uint64_t fields[] = {0, 0, 4096, 65536, 1ULL << 34, 900,
                               fd == 42 ? UINT64_MAX : 700, 500, fd == 42 ? UINT64_MAX : 400};
    std::memcpy(data, fields, sizeof(fields));
    return 0;
}

int main(int argc, char** argv) {
    assert(argc == 2);
    struct statvfs out{};
    assert(__wrap_statvfs(".", &out) == 0);
    assert(out.f_bsize == 4096 && out.f_frsize == 4096 && out.f_blocks == (1ULL << 34));
    assert(out.f_bfree == 900 && out.f_bavail == 700 && out.f_files == 500);
    assert(out.f_ffree == 400 && out.f_favail == 400 && out.f_namemax == 255);
    assert(fcntl(last_fd, F_GETFD) == -1 && errno == EBADF);
    // Aucun écrivain n’ouvre ce tube ; le test hôte impose un délai maximal.
    assert(__wrap_statvfs(argv[1], &out) == 0);
    assert(out.f_bsize == 4096 && out.f_blocks == (1ULL << 34));
    assert(fcntl(last_fd, F_GETFD) == -1 && errno == EBADF);
    assert(__wrap_fstatvfs(42, &out) == 0);
    assert(out.f_bavail == 0 && out.f_ffree == 0 && out.f_favail == 0);
    fail = true;
    assert(__wrap_statvfs(".", &out) == -1 && errno == EIO);
    assert(fcntl(last_fd, F_GETFD) == -1 && errno == EBADF);
    assert(__wrap_statvfs("", &out) == -1 && errno == ENOENT);
}
