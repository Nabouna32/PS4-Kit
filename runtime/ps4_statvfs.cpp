// SPDX-License-Identifier: MIT
// Separate unit for ports that already supply POSIX path wrappers.
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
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
    static_assert(sizeof(KernelStatfs) == 2344 && offsetof(KernelStatfs, bsize) == 16 &&
                  offsetof(KernelStatfs, bavail) == 48 && offsetof(KernelStatfs, ffree) == 64,
                  "Existing statfs ABI layout changed");
    if (!out) { errno = EINVAL; return -1; }
    if (fd < 0) { errno = EBADF; return -1; }
    KernelStatfs fs{};
    // Zero is a possible value for counts. Distinguish unwritten fields
    // from a real empty/full filesystem and preserve the caller's output.
    fs.blocks = fs.bfree = fs.files = UINT64_MAX;
    fs.bavail = fs.ffree = INT64_MIN;
    errno = 0;
    if (_fstatfs(fd, &fs) != 0) {
        if (!errno) errno = EIO;
        return -1;
    }
    if (!fs.bsize || fs.blocks == UINT64_MAX || fs.bfree == UINT64_MAX ||
        fs.files == UINT64_MAX || fs.bavail == INT64_MIN || fs.ffree == INT64_MIN ||
        fs.bfree > fs.blocks ||
        (fs.bavail > 0 && static_cast<uint64_t>(fs.bavail) > fs.bfree) ||
        (fs.ffree > 0 && static_cast<uint64_t>(fs.ffree) > fs.files)) {
        errno = EIO;
        return -1;
    }
    const uint64_t available = fs.bavail > 0 ? static_cast<uint64_t>(fs.bavail) : 0;
    const uint64_t free_files = fs.ffree > 0 ? static_cast<uint64_t>(fs.ffree) : 0;
    struct statvfs value{};
    value.f_bsize = value.f_frsize = fs.bsize;
    value.f_blocks = fs.blocks;
    value.f_bfree = fs.bfree;
    value.f_bavail = available;
    value.f_files = fs.files;
    value.f_ffree = value.f_favail = free_files;
    value.f_namemax = 255; // Contrat historique, pas un nouveau relevé natif.
    if (static_cast<uint64_t>(value.f_bsize) != fs.bsize ||
        static_cast<uint64_t>(value.f_blocks) != fs.blocks ||
        static_cast<uint64_t>(value.f_bfree) != fs.bfree ||
        static_cast<uint64_t>(value.f_bavail) != available ||
        static_cast<uint64_t>(value.f_files) != fs.files ||
        static_cast<uint64_t>(value.f_ffree) != free_files) {
        errno = EOVERFLOW;
        return -1;
    }
    *out = value;
    return 0;
}

}  // namespace

extern "C" int __wrap_statvfs(const char* path, struct statvfs* out) {
    // Aucune donnée n’est lue : ne pas attendre un écrivain si le chemin est un tube nommé.
    // Les wrappers du kit transmettent un mode explicite même sans O_CREAT.
    if (!path || !out) { errno = EINVAL; return -1; }
    errno = 0;
    const int fd = open(path, O_RDONLY | O_NONBLOCK, 0);
    if (fd < 0) {
        if (!errno) errno = EIO;
        return -1;
    }
    struct statvfs value{};
    const int result = statfsInto(fd, &value);
    const int saved = errno;
    errno = 0;
    const int closed = close(fd);
    if (result != 0) { errno = saved; return -1; }
    if (closed != 0) { if (!errno) errno = EIO; return -1; }
    *out = value;
    errno = saved;
    return 0;
}

extern "C" int __wrap_fstatvfs(int fd, struct statvfs* out) {
    return statfsInto(fd, out);
}
