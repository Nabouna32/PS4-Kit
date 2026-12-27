/* SPDX-License-Identifier: MIT */
#include <ps4-kit/fd.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/socket.h>
#include <netinet/in.h>
#ifdef __ORBIS__
#include <orbis/libkernel.h>
#endif

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "FD contrat ligne %d: %s errno=%d\n", __LINE__, #test, errno); return 1; } } while (0)

static int ordinary_flags, status_flags, calls, set_calls, close_calls;
static int fail_command, fail_errno, fail_read_after_set, ignore_set, close_fails;
static int mock_control(int fd, int command, int arg)
{
    ++calls;
    if (fd != 42) { errno = EBADF; return -1; }
    if (command == fail_command || (fail_read_after_set && set_calls && command == F_GETFD)) {
        errno = fail_errno;
        return -1;
    }
    if (command == F_GETFD || command == F_GETFL) {
        if (arg != 0) { errno = EINVAL; return -1; }
        return command == F_GETFD ? ordinary_flags : status_flags;
    }
    if (command == F_SETFD || command == F_SETFL) {
        ++set_calls;
        if (!ignore_set) {
            if (command == F_SETFD) ordinary_flags = arg;
            else status_flags = arg;
        }
        return 0;
    }
    errno = EINVAL;
    return -1;
}

static int mock_close(int fd)
{
    ++close_calls;
    if (fd != 42 || close_fails) { errno = EIO; return -1; }
    return 0;
}

static void reset(void)
{
    ordinary_flags = 0x10; status_flags = O_APPEND;
    calls = set_calls = close_calls = 0;
    fail_command = -1; fail_errno = EINVAL;
    fail_read_after_set = ignore_set = close_fails = 0;
}

static int mock_tests(void)
{
    int close_error;
    reset();
    CHECK(ps4_kit_fd_set_inheritable_with(42, 0, mock_control) == 0);
    CHECK(ordinary_flags == (0x10 | FD_CLOEXEC) && calls == 3 && set_calls == 1);
    CHECK(ps4_kit_fd_set_inheritable_with(42, 0, mock_control) == 0 && calls == 4 && set_calls == 1);
    CHECK(ps4_kit_fd_set_inheritable_with(42, 1, mock_control) == 0 && ordinary_flags == 0x10);
    CHECK(ps4_kit_fd_set_nonblocking_with(42, 1, mock_control) == 0 && status_flags == (O_APPEND | O_NONBLOCK));
    CHECK(ps4_kit_fd_set_nonblocking_with(42, 0, mock_control) == 0 && status_flags == O_APPEND);

    reset(); fail_command = F_GETFD;
    CHECK(ps4_kit_fd_set_inheritable_with(42, 0, mock_control) == -1 && errno == EINVAL && calls == 1 && set_calls == 0);
    reset(); fail_command = F_SETFD; fail_errno = EACCES;
    CHECK(ps4_kit_fd_set_inheritable_with(42, 0, mock_control) == -1 && errno == EACCES && calls == 2);
    reset(); fail_read_after_set = 1; fail_errno = EBADF;
    CHECK(ps4_kit_fd_set_inheritable_with(42, 0, mock_control) == -1 && errno == EBADF && calls == 3);
    reset(); ignore_set = 1;
    CHECK(ps4_kit_fd_set_inheritable_with(42, 0, mock_control) == -1 && errno == EIO && calls == 3);
    reset(); fail_command = F_GETFL; fail_errno = 0;
    CHECK(ps4_kit_fd_set_nonblocking_with(42, 1, mock_control) == -1 && errno == EIO);
    reset(); fail_command = F_SETFL; fail_errno = EINVAL;
    CHECK(ps4_kit_fd_prepare_new_with(42, 1, &close_error, mock_control, mock_close) == -1);
    CHECK(errno == EINVAL && close_error == 0 && close_calls == 1);
    reset(); ignore_set = 1; close_fails = 1;
    CHECK(ps4_kit_fd_prepare_new_with(42, -1, &close_error, mock_control, mock_close) == -1);
    CHECK(errno == EIO && close_error == EIO && close_calls == 1);
    reset(); fail_command = F_GETFD; fail_errno = EACCES; close_fails = 1;
    CHECK(ps4_kit_fd_prepare_new_with(42, -1, &close_error, mock_control, mock_close) == -1);
    CHECK(errno == EACCES && close_error == EIO && close_calls == 1);
    reset();
    CHECK(ps4_kit_fd_prepare_new_with(42, 1, &close_error, mock_control, mock_close) == 42);
    CHECK(close_error == 0 && close_calls == 0 && (ordinary_flags & FD_CLOEXEC) && (status_flags & O_NONBLOCK));
    CHECK(ps4_kit_fd_set_inheritable_with(-1, 0, mock_control) == -1 && errno == EBADF);
    CHECK(ps4_kit_fd_set_nonblocking_with(42, 2, mock_control) == -1 && errno == EINVAL);
    puts("FD contrat : refus EINVAL/EACCES/EBADF, état non appliqué EIO, fermeture contrôlée");
    return 0;
}

static int real_file(const char *path)
{
    int error = 0;
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW, 0);
    CHECK(fd >= 0);
#ifdef __ORBIS__
    /* Observation séparée, sans substitution ni conversion d'erreur arbitraire. */
    errno = 0;
    int posix = fcntl(fd, F_GETFD, 0);
    int posix_errno = errno;
    int32_t kernel = sceKernelFcntl(fd, F_GETFD, 0);
    printf("FD file : POSIX F_GETFD=%d errno=%d sceKernelFcntl=0x%08x\n",
           posix, posix_errno, (unsigned)kernel);
#endif
    fd = ps4_kit_fd_prepare_new(fd, -1, &error);
    if (fd < 0) fprintf(stderr, "FD file : fermeture errno=%d\n", error);
    CHECK(fd >= 0);
    int flags = fcntl(fd, F_GETFD, 0);
    CHECK(flags >= 0 && (flags & FD_CLOEXEC) != 0);
    char data[5];
    CHECK(read(fd, data, sizeof(data)) == (ssize_t)sizeof(data));
    CHECK(!memcmp(data, "probe", sizeof(data)));
    CHECK(lseek(fd, 0, SEEK_SET) == 0);
    CHECK(read(fd, data, sizeof(data)) == (ssize_t)sizeof(data));
    CHECK(!memcmp(data, "probe", sizeof(data)));
    CHECK(close(fd) == 0);
    CHECK(ps4_kit_fd_set_inheritable(fd, 0) == -1 && errno == EBADF);
    return 0;
}

static int loopback(void)
{
    int close_error = 0;
    int socket_type = SOCK_STREAM;
#ifdef SOCK_CLOEXEC
    socket_type |= SOCK_CLOEXEC;
#endif
    int listener = ps4_kit_fd_prepare_new(socket(AF_INET, socket_type, 0), 0, &close_error);
    if (listener < 0) fprintf(stderr, "FD socket : fermeture errno=%d\n", close_error);
    CHECK(listener >= 0);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
#ifdef __ORBIS__
    addr.sin_len = sizeof(addr);
#endif
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    CHECK(bind(listener, (const struct sockaddr *)&addr, sizeof(addr)) == 0);
    CHECK(listen(listener, 1) == 0);
    socklen_t len = sizeof(addr);
    CHECK(getsockname(listener, (struct sockaddr *)&addr, &len) == 0);
    int client = ps4_kit_fd_prepare_new(socket(AF_INET, socket_type, 0), 0, &close_error);
    CHECK(client >= 0);
    CHECK(connect(client, (const struct sockaddr *)&addr, sizeof(addr)) == 0);
    int peer = ps4_kit_fd_prepare_new(accept(listener, NULL, NULL), 0, &close_error);
    CHECK(peer >= 0);
    CHECK(ps4_kit_fd_set_nonblocking(client, 1) == 0);
    char ch = 0;
    CHECK(recv(client, &ch, 1, 0) == -1 && (errno == EAGAIN || errno == EWOULDBLOCK));
    CHECK(ps4_kit_fd_set_nonblocking(client, 0) == 0);
    CHECK(send(peer, "Q", 1, 0) == 1);
    CHECK(recv(client, &ch, 1, 0) == 1 && ch == 'Q');
    CHECK(close(peer) == 0 && close(client) == 0 && close(listener) == 0);
    puts("FD contrat : TCP loopback et états bloquant/non bloquant observés");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    if (mock_tests() || real_file(argv[1]) || loopback()) return 1;
    return 0;
}
