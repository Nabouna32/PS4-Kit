// SPDX-License-Identifier: MIT
// Separate unit for ports that already supply POSIX path wrappers.
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace {
// statvfs: the C library's asks the kernel (fstatfs) and then fills nothing in, so Boost's space()
// (games asking how much room there is) got whatever was on the stack.
extern "C" int _fstatfs(int fd, void* buf);  // libkernel

int statfsInto(int fd, struct statvfs* out) {
    // The kernel's struct statfs (FreeBSD's): the counts come after version, type and flags. The
    // rest is as long as FreeBSD 12's, whichever size the kernel writes.
    struct KernelStatfs {
        uint32_t version;
        uint32_t type;
        uint64_t flags;
        uint64_t bsize;  // the unit of the block counts
        uint64_t iosize;
        uint64_t blocks;
        uint64_t bfree;
        int64_t bavail;
        uint64_t files;
        int64_t ffree;
        uint8_t rest[2344 - 72];
    };
    KernelStatfs fs{};
    if (_fstatfs(fd, &fs) != 0)
        return -1;
    memset(out, 0, sizeof(*out));
    out->f_bsize = out->f_frsize = fs.bsize;
    out->f_blocks = fs.blocks;
    out->f_bfree = fs.bfree;
    out->f_bavail = fs.bavail > 0 ? fs.bavail : 0;
    out->f_files = fs.files;
    out->f_ffree = out->f_favail = fs.ffree > 0 ? fs.ffree : 0;
    out->f_namemax = 255;
    return 0;
}

}  // namespace

extern "C" int __wrap_statvfs(const char* path, struct statvfs* out) {
    // Aucune donnée n’est lue : ne pas attendre un écrivain si le chemin est un tube nommé.
    // Les wrappers du kit transmettent un mode explicite même sans O_CREAT.
    const int fd = open(path, O_RDONLY | O_NONBLOCK, 0);
    if (fd < 0)
        return -1;
    const int result = statfsInto(fd, out);
    const int saved = errno;
    close(fd);
    errno = saved;
    return result;
}

extern "C" int __wrap_fstatvfs(int fd, struct statvfs* out) {
    return statfsInto(fd, out);
}
