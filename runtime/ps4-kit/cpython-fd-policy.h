// SPDX-License-Identifier: MIT
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <sys/socket.h>

typedef enum {
    PS4_KIT_PYTHON_FD_READONLY_FILE = 1,
    PS4_KIT_PYTHON_FD_NEW_SOCKET = 2
} Ps4KitPythonFdKind;

typedef struct {
    Ps4KitPythonFdKind kind;
    int fd;
    const char *path; // Borrowed only for the duration of a callback.
    int open_flags;
    int family;
    int socket_type;
    int protocol;
} Ps4KitPythonFdRequest;

// Application-specific decision. Return exactly 1 to accept the documented
// limitation; all other values refuse. Never close, mutate or retain the fd,
// retain path, invoke Python APIs or claim that CLOEXEC was verified.
typedef int (*Ps4KitPythonFdPolicy)(const Ps4KitPythonFdRequest *, void *);

// Only the two owned, newly opened sites in CPython may call this helper.
// No general fd, custom opener, write, accept or socketpair exemption.
static inline int ps4_kit_python_fd_allow_compatibility(
    const Ps4KitPythonFdRequest *request, int failure,
    Ps4KitPythonFdPolicy policy, void *userdata)
{
    if (failure != EINVAL || !request || request->fd < 0 || !policy)
        return 0;
    if (request->kind == PS4_KIT_PYTHON_FD_READONLY_FILE) {
#ifdef O_CLOEXEC
        if (!request->path || !request->path[0] ||
            (request->open_flags & O_ACCMODE) != O_RDONLY ||
            !(request->open_flags & O_CLOEXEC) ||
            (request->open_flags & (O_CREAT | O_TRUNC | O_APPEND | O_EXCL)))
            return 0;
#else
        return 0;
#endif
    } else if (request->kind == PS4_KIT_PYTHON_FD_NEW_SOCKET) {
        if ((request->family != AF_INET && request->family != AF_INET6) ||
            (request->socket_type != SOCK_STREAM && request->socket_type != SOCK_DGRAM))
            return 0;
    } else {
        return 0;
    }
    const int saved = errno;
    const int accepted = policy(request, userdata);
    errno = saved;
    return accepted == 1;
}
