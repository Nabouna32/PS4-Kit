/* SPDX-License-Identifier: MIT */
#include <ps4-kit/socket.h>
#include <ps4-kit/cpython-fd-policy.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FD policy line %d: %s errno=%d\n", __LINE__, #x, errno); return 1; } } while (0)

static int calls, setter_calls, setter_rc, setter_error, expected_value;
static int mock_setter(int fd, int level, int option, const void *value, socklen_t len)
{
    ++setter_calls;
    if (fd != 42 || level != SOL_SOCKET ||
        option != PS4_KIT_ORBIS_SOCKET_NONBLOCK_OPTION ||
        len != sizeof(int) || *(const int *)value != expected_value) {
        errno = EINVAL; return -1;
    }
    errno = setter_error;
    return setter_rc;
}

static int application_policy(const Ps4KitPythonFdRequest *request, void *data)
{
    ++calls;
    const int *answer = (const int *)data;
    if (request->kind == PS4_KIT_PYTHON_FD_READONLY_FILE &&
        strcmp(request->path, "/fixture/resource") != 0)
        return 0;
    errno = EIO; // Callback must not alter the original error.
    return *answer;
}

int main(void)
{
    errno = ENOENT;
    expected_value = 1;
    CHECK(ps4_kit_socket_request_nonblocking_with(42, 1, mock_setter) == 0 && errno == ENOENT);
    expected_value = 0;
    CHECK(ps4_kit_socket_request_nonblocking_with(42, 0, mock_setter) == 0);
    setter_rc = -1; setter_error = EACCES;
    CHECK(ps4_kit_socket_request_nonblocking_with(42, 0, mock_setter) == -1 && errno == EACCES);
    setter_error = 0;
    CHECK(ps4_kit_socket_request_nonblocking_with(42, 0, mock_setter) == -1 && errno == EIO);
    setter_rc = 1;
    CHECK(ps4_kit_socket_request_nonblocking_with(42, 0, mock_setter) == -1 && errno == EIO);
    CHECK(setter_calls == 5);
    CHECK(ps4_kit_socket_request_nonblocking_with(-1, 0, mock_setter) == -1 && errno == EBADF);
    CHECK(ps4_kit_socket_request_nonblocking_with(42, 2, mock_setter) == -1 && errno == EINVAL);
    CHECK(ps4_kit_socket_request_nonblocking_with(42, 0, NULL) == -1 && errno == EINVAL);
    CHECK(setter_calls == 5);
#ifdef O_CLOEXEC
    int yes = 1, no = 0, invalid = -1;
    Ps4KitPythonFdRequest file = {
        PS4_KIT_PYTHON_FD_READONLY_FILE, 42, "/fixture/resource", O_RDONLY | O_CLOEXEC, 0, 0, 0
    };
    errno = EINVAL;
    CHECK(!ps4_kit_python_fd_allow_compatibility(&file, EINVAL, NULL, NULL));
    CHECK(!ps4_kit_python_fd_allow_compatibility(&file, EACCES, application_policy, &yes));
    CHECK(!ps4_kit_python_fd_allow_compatibility(&file, EBADF, application_policy, &yes));
    CHECK(!ps4_kit_python_fd_allow_compatibility(&file, 0, application_policy, &yes));
    CHECK(calls == 0);
    CHECK(ps4_kit_python_fd_allow_compatibility(&file, EINVAL, application_policy, &yes) == 1 && errno == EINVAL);
    CHECK(!ps4_kit_python_fd_allow_compatibility(&file, EINVAL, application_policy, &no));
    CHECK(!ps4_kit_python_fd_allow_compatibility(&file, EINVAL, application_policy, &invalid));
    CHECK(calls == 3);
    file.path = "/outside";
    CHECK(!ps4_kit_python_fd_allow_compatibility(&file, EINVAL, application_policy, &yes));
    CHECK(calls == 4);
    file.path = "/fixture/resource";
    int forbidden[] = {O_WRONLY | O_CLOEXEC, O_RDWR | O_CLOEXEC, O_RDONLY,
                       O_RDONLY | O_CLOEXEC | O_CREAT, O_RDONLY | O_CLOEXEC | O_TRUNC,
                       O_RDONLY | O_CLOEXEC | O_APPEND, O_RDONLY | O_CLOEXEC | O_EXCL};
    for (unsigned i = 0; i < sizeof(forbidden) / sizeof(forbidden[0]); ++i) {
        file.open_flags = forbidden[i];
        CHECK(!ps4_kit_python_fd_allow_compatibility(&file, EINVAL, application_policy, &yes));
    }
    file.open_flags = O_RDONLY | O_CLOEXEC;
    file.fd = -1;
    CHECK(!ps4_kit_python_fd_allow_compatibility(&file, EINVAL, application_policy, &yes));
    CHECK(calls == 4);
    Ps4KitPythonFdRequest sock = {
        PS4_KIT_PYTHON_FD_NEW_SOCKET, 42, NULL, 0, AF_INET, SOCK_STREAM, 0
    };
    CHECK(ps4_kit_python_fd_allow_compatibility(&sock, EINVAL, application_policy, &yes) == 1);
    sock.family = AF_INET6; sock.socket_type = SOCK_DGRAM;
    CHECK(ps4_kit_python_fd_allow_compatibility(&sock, EINVAL, application_policy, &yes) == 1);
    sock.family = AF_UNIX;
    CHECK(!ps4_kit_python_fd_allow_compatibility(&sock, EINVAL, application_policy, &yes));
    sock.family = AF_INET; sock.socket_type = SOCK_RAW;
    CHECK(!ps4_kit_python_fd_allow_compatibility(&sock, EINVAL, application_policy, &yes));
    CHECK(calls == 6);
#endif
    puts("CPython FD policy: strict default, scoped EINVAL, explicit socket option");
    return 0;
}
