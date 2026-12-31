// getentropy()/getrandom() from the PS4 kernel random generator (from PSChrome).
//
// musl implements both with Linux's getrandom syscall number, which means
// something else to the PS4's FreeBSD kernel. The kernel's kern.arandom
// sysctl needs no extra system module (calling sceRandomGetRandomNumber
// without loading libSceRandom first killed the app); /dev/urandom is the
// fallback.
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stddef.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#if defined(__has_include) && __has_include(<sys/sysctl.h>)
#include <sys/sysctl.h>
#else
// PacBrew's OpenOrbis headers have no <sys/sysctl.h>; libkernel exports sysctl.
int sysctl(const int *name, unsigned int namelen, void *oldp, size_t *oldlenp,
           const void *newp, size_t newlen);
#endif
#ifndef CTL_KERN
#define CTL_KERN 1
#endif
#ifndef KERN_ARND
#define KERN_ARND 37
#endif

// Le contrat historique du Kit remplit intégralement le tampon ou retourne
// une erreur. Rien ne fabrique des octets en l'absence d'une source système.
static int fromSysctl(unsigned char* p, size_t length) {
    int mib[2] = { CTL_KERN, KERN_ARND };
    while (length) {
        const size_t requested = length < 256 ? length : 256;
        size_t got = requested;
        errno = 0;
        if (sysctl(mib, 2, p, &got, NULL, 0) != 0)
            return errno ? errno : EIO;
        // Une réponse nulle peut signifier une source non initialisée.
        if (got == 0) return EAGAIN;
        if (got > requested) return EOVERFLOW;
        p += got;
        length -= got;
    }
    return 0;
}

static int fromDevice(unsigned char* p, size_t length, unsigned flags) {
    // Ne jamais suivre un chemin arbitraire. Certaines variantes BSD
    // proposent /dev/urandom comme alias du périphérique /dev/random.
    const int mode = O_RDONLY | O_NOFOLLOW |
        ((flags & GRND_NONBLOCK) ? O_NONBLOCK : 0);
    const char* path = (flags & GRND_RANDOM) ? "/dev/random" : "/dev/urandom";
    errno = 0;
    int fd = open(path, mode);
    if (fd < 0 && !(flags & GRND_RANDOM) && errno == ELOOP) {
        errno = 0;
        fd = open("/dev/random", mode);
    }
    if (fd < 0) return errno ? errno : EIO;

    struct stat identity = {0};
    int error = 0;
    errno = 0;
    if (fstat(fd, &identity) != 0) error = errno ? errno : EIO;
    else if (!S_ISCHR(identity.st_mode)) error = ENODEV;
    while (!error && length) {
        errno = 0;
        ssize_t got = read(fd, p, length);
        if (got < 0) error = errno ? errno : EIO;
        else if (got == 0) error = EIO;
        else if ((size_t)got > length) error = EOVERFLOW;
        else {
            p += got;
            length -= (size_t)got;
        }
    }
    errno = 0;
    if (close(fd) != 0 && !error) error = errno ? errno : EIO;
    return error;
}

static int unavailable(int error) {
    return error == ENOSYS || error == ENOENT || error == EPERM ||
           error == EACCES || error == ENOTSUP;
}

static int fill(void* buffer, size_t length, unsigned flags) {
    if (!length) return 0;
    if (!buffer) {
        errno = EFAULT;
        return -1;
    }

    // Conserver kern.arandom comme première source, notamment pour le
    // démarrage Python. Son comportement non bloquant sur Orbis doit
    // encore être confirmé ; le repli périphérique respecte O_NONBLOCK.
    int error = fromSysctl(buffer, length);
    if (unavailable(error) || (error == EAGAIN && !(flags & GRND_NONBLOCK)))
        error = fromDevice(buffer, length, flags);
    if (!error) return 0;
    errno = error;
    return -1;
}

int getentropy(void* buffer, size_t length) {
    if (length > 256) {
        errno = EIO;
        return -1;
    }
    return fill(buffer, length, 0);
}

ssize_t getrandom(void* buffer, size_t length, unsigned flags) {
    if ((flags & ~(GRND_NONBLOCK | GRND_RANDOM)) || length > (size_t)SSIZE_MAX) {
        errno = EINVAL;
        return -1;
    }
    return fill(buffer, length, flags) ? -1 : (ssize_t)length;
}
