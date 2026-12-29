// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <sys/socket.h>

// Explicit Orbis socket ABI used by the native Kodi transport. Do not
// substitute this option for POSIX file or pipe flags. The option setter
// acknowledges the request; this alone does not establish hardware behavior.
#define PS4_KIT_ORBIS_SOCKET_NONBLOCK_OPTION 0x1200
typedef int (*Ps4KitSocketSetOption)(int, int, int, const void *, socklen_t);

static inline int ps4_kit_socket_request_nonblocking_with(
    int fd, int enabled, Ps4KitSocketSetOption set_option)
{
    if (fd < 0) { errno = EBADF; return -1; }
    if (!set_option || (enabled != 0 && enabled != 1)) {
        errno = EINVAL; return -1;
    }
    const int saved = errno;
    errno = 0;
    int rc = set_option(fd, SOL_SOCKET, PS4_KIT_ORBIS_SOCKET_NONBLOCK_OPTION,
                        &enabled, sizeof(enabled));
    if (rc != 0) {
        if (rc > 0 || !errno) errno = EIO;
        return -1;
    }
    errno = saved;
    return 0;
}

#ifdef __ORBIS__
static inline int ps4_kit_socket_request_nonblocking(int fd, int enabled)
{
    return ps4_kit_socket_request_nonblocking_with(fd, enabled, setsockopt);
}
#endif
