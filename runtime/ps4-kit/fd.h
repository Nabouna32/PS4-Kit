// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

// Contrat POSIX exclusivement : un OrbisNetId sceNet n'est pas assimilé à un fd.
// L'appelant possède le descripteur et garantit l'absence de mutation concurrente.
typedef int (*Ps4KitFdControl)(int fd, int command, int argument);
typedef int (*Ps4KitFdClose)(int fd);

// Toujours passer le troisième argument : le wrapper libc Orbis 0.5.4 le lit
// même pour F_GETFD/F_GETFL. Aucune présomption de support d'une primitive.
static inline int ps4_kit_fd_control_posix(int fd, int command, int argument)
{
    return fcntl(fd, command, argument);
}

static inline int ps4_kit_fd_error(void)
{
    if (!errno) errno = EIO;
    return -1;
}

static inline int ps4_kit_fd_set_flag_with(int fd, int enabled, int get_command,
                                          int set_command, int mask, Ps4KitFdControl control)
{
    if (fd < 0) { errno = EBADF; return -1; }
    if (!control || (enabled != 0 && enabled != 1) || !mask) {
        errno = EINVAL;
        return -1;
    }
    int saved = errno;
    errno = 0;
    int flags = control(fd, get_command, 0);
    if (flags < 0) return ps4_kit_fd_error();
    int wanted = enabled ? flags | mask : flags & ~mask;
    if (wanted != flags) {
        errno = 0;
        int rc = control(fd, set_command, wanted);
        if (rc < 0) return ps4_kit_fd_error();
        if (rc != 0) { errno = EIO; return -1; }
        // Un retour 0 du setter ne prouve pas l'état du descripteur.
        errno = 0;
        flags = control(fd, get_command, 0);
        if (flags < 0) return ps4_kit_fd_error();
        if ((flags & mask) != (wanted & mask)) { errno = EIO; return -1; }
    }
    errno = saved;
    return 0;
}

// 0 : état demandé effectivement observé ; -1 et errno : état non prouvé.
static inline int ps4_kit_fd_set_inheritable_with(int fd, int inheritable, Ps4KitFdControl control)
{
    if (inheritable != 0 && inheritable != 1) { errno = EINVAL; return -1; }
    return ps4_kit_fd_set_flag_with(fd, !inheritable, F_GETFD, F_SETFD, FD_CLOEXEC, control);
}

static inline int ps4_kit_fd_set_inheritable(int fd, int inheritable)
{
    return ps4_kit_fd_set_inheritable_with(fd, inheritable, ps4_kit_fd_control_posix);
}

static inline int ps4_kit_fd_set_nonblocking_with(int fd, int enabled, Ps4KitFdControl control)
{
    return ps4_kit_fd_set_flag_with(fd, enabled, F_GETFL, F_SETFL, O_NONBLOCK, control);
}

static inline int ps4_kit_fd_set_nonblocking(int fd, int enabled)
{
    return ps4_kit_fd_set_nonblocking_with(fd, enabled, ps4_kit_fd_control_posix);
}

// Prendre en charge exclusivement un fd neuf détenu par l'appelant. Vérifier
// non-héritage et éventuellement non-blocage (-1 : non demandé).
// Sur échec, appeler close exactement une fois et conserver l'erreur principale.
// close_error doit être fourni : une fermeture ratée reste visible au caller.
static inline int ps4_kit_fd_prepare_new_with(int fd, int nonblocking, int *close_error,
                                             Ps4KitFdControl control, Ps4KitFdClose close_fd)
{
    if (!close_error || !control || !close_fd ||
        (nonblocking != -1 && nonblocking != 0 && nonblocking != 1)) {
        errno = EINVAL;
        return -1;
    }
    *close_error = 0;
    if (fd < 0) return ps4_kit_fd_error();
    if (ps4_kit_fd_set_inheritable_with(fd, 0, control) == 0 &&
        (nonblocking == -1 || ps4_kit_fd_set_nonblocking_with(fd, nonblocking, control) == 0))
        return fd;
    int error = errno ? errno : EIO;
    errno = 0;
    if (close_fd(fd) != 0) *close_error = errno ? errno : EIO;
    errno = error;
    return -1;
}

static inline int ps4_kit_fd_prepare_new(int fd, int nonblocking, int *close_error)
{
    return ps4_kit_fd_prepare_new_with(fd, nonblocking, close_error, ps4_kit_fd_control_posix, close);
}
