// SPDX-License-Identifier: MIT
#include <cassert>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <initializer_list>
#include <sys/statvfs.h>

extern "C" int __wrap_statvfs(const char*, struct statvfs*);
extern "C" int __wrap_fstatvfs(int, struct statvfs*);
static int last_fd;
enum class Mode { Good, Fail, SilentFail, Partial, OmitAvailable, BadFree, BadAvailable,
                  BadFiles, Full, Empty };
static Mode mode = Mode::Good;

extern "C" int _fstatfs(int fd, void* data) {
    last_fd = fd;
    if (mode == Mode::Fail) {
        errno = EIO;
        return -1;
    }
    if (mode == Mode::SilentFail) return -1;
    uint64_t fields[] = {0, 0, 4096, 65536, 1ULL << 34, 900,
                               fd == 42 ? UINT64_MAX : 700, 500, fd == 42 ? UINT64_MAX : 400};
    if (mode == Mode::Partial) { std::memcpy(data, fields, 4*sizeof(uint64_t)); return 0; }
    if (mode == Mode::OmitAvailable) {
        std::memcpy(data, fields, 6*sizeof(uint64_t));
        std::memcpy(static_cast<uint64_t*>(data)+7, fields+7, 2*sizeof(uint64_t));
        return 0;
    }
    if (mode == Mode::BadFree) fields[5] = fields[4] + 1;
    if (mode == Mode::BadAvailable) fields[6] = fields[5] + 1;
    if (mode == Mode::BadFiles) fields[8] = fields[7] + 1;
    if (mode == Mode::Full) fields[5] = fields[6] = 0;
    if (mode == Mode::Empty) fields[4] = fields[5] = fields[6] = fields[7] = fields[8] = 0;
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
    mode = Mode::Fail;
    assert(__wrap_statvfs(".", &out) == -1 && errno == EIO);
    assert(fcntl(last_fd, F_GETFD) == -1 && errno == EBADF);
    assert(__wrap_statvfs("", &out) == -1 && errno == ENOENT);
    const struct statvfs before = out;
    for (Mode m : {Mode::SilentFail, Mode::Partial, Mode::OmitAvailable, Mode::BadFree,
                   Mode::BadAvailable, Mode::BadFiles}) {
        mode = m; errno = EPERM;
        assert(__wrap_fstatvfs(12, &out) == -1 && errno == EIO);
        assert(out.f_bsize == before.f_bsize && out.f_blocks == before.f_blocks &&
               out.f_bavail == before.f_bavail && out.f_favail == before.f_favail);
        assert(__wrap_statvfs(".", &out) == -1 && errno == EIO);
        assert(fcntl(last_fd, F_GETFD) == -1 && errno == EBADF);
        assert(out.f_blocks == before.f_blocks && out.f_bavail == before.f_bavail);
    }
    mode = Mode::Full;
    assert(__wrap_fstatvfs(12, &out) == 0 && out.f_blocks > 0 && out.f_bavail == 0);
    mode = Mode::Empty;
    assert(__wrap_fstatvfs(12, &out) == 0 && out.f_blocks == 0 && out.f_bavail == 0);
    assert(__wrap_fstatvfs(-1, &out) == -1 && errno == EBADF);
    assert(__wrap_fstatvfs(12, nullptr) == -1 && errno == EINVAL);
    assert(__wrap_statvfs(nullptr, &out) == -1 && errno == EINVAL);
    assert(__wrap_statvfs(".", nullptr) == -1 && errno == EINVAL);
}
