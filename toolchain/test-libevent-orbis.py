#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercer exactement les deux branches Orbis du correctif avec des doubles hôtes."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

TOOLS = Path(__file__).resolve().parent
LOCK = json.loads((TOOLS / "libevent.lock.json").read_text())
PATCH = TOOLS / "libevent-2.1.13-orbis-descriptors-entropy.patch"


def extract(start, end):
    lines = PATCH.read_text().splitlines()
    a = lines.index(start)
    b = lines.index(end, a + 1)
    assert all(line.startswith("+") for line in lines[a:b])
    return "\n".join(line[1:] for line in lines[a:b]) + "\n"


def main():
    assert hashlib.sha256(PATCH.read_bytes()).hexdigest() == LOCK["patch_sha256"]
    descriptor = extract("+static int", "+#endif")
    entropy = extract("+/* Use the Kit's system entropy API, not the bundled legacy userspace PRNG.",
                      "+#elif defined(EVENT__HAVE_ARC4RANDOM)")
    source = r"""
#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
typedef int evutil_socket_t;
static int scenario, socket_calls, fd_calls, rng_calls, fail_at;
static size_t requested;
static int fake_getsockopt(int fd, int level, int name, void *val, socklen_t *len)
{
    assert(fd == 7 && level == SOL_SOCKET && name == SO_TYPE);
    assert(*len == sizeof(int));
    *(int *)val = SOCK_STREAM;
    if (scenario == 1) { *len = 1; return 0; }
    if (scenario == 2) { errno = ENOTSOCK; return -1; }
    if (scenario == 3) { errno = EACCES; return -1; }
    if (scenario == 4) return -1;
    if (scenario == 5) { errno = ENOTSOCK; return 1; }
    return 0;
}
static int ps4_kit_socket_request_nonblocking(int fd, int enabled)
{
    assert(fd == 7 && enabled == 1); ++socket_calls;
    if (scenario == 6) { errno = EIO; return -1; }
    return 0;
}
static int ps4_kit_fd_set_nonblocking(int fd, int enabled)
{
    assert(fd == 7 && enabled == 1); ++fd_calls; return 0;
}
#define getsockopt fake_getsockopt
static ssize_t getrandom(void *buffer, size_t count, unsigned flags)
{
    assert(count <= 256 && count > 0 && flags == 0);
    ++rng_calls; requested += count;
    if (rng_calls == fail_at) {
        if (scenario == 8) { errno = ENOSYS; return -1; }
        return (ssize_t)(count - 1);
    }
    memset(buffer, 0x7b, count); return (ssize_t)count;
}
static _Noreturn void event_err(int code, const char *description)
{
    (void)description;
    assert(code == 1);
    _Exit(errno == EIO ? 21 : errno == ENOSYS ? 22 : 29);
}
static _Noreturn void event_errx(int code, const char *description)
{
    (void)description; assert(code == 1); _Exit(23);
}
""" + descriptor + entropy + r"""
int main(int argc, char **argv)
{
    if (argc > 1) {
        unsigned char bytes[513] = {0};
        scenario = atoi(argv[1]); fail_at = 2;
        if (scenario == 9) ev_arc4random_buf(NULL, 1);
        else ev_arc4random_buf(bytes, sizeof(bytes));
        return 99;
    }
    for (scenario = 0; scenario <= 6; ++scenario) {
        socket_calls = fd_calls = 0;
        int rc = orbis_nonblocking(7);
        assert(rc == ((scenario == 0 || scenario == 2) ? 0 : -1));
        assert(socket_calls == (scenario == 0 || scenario == 6));
        assert(fd_calls == (scenario == 2));
        if (scenario == 3) assert(errno == EACCES);
        if (scenario == 1 || scenario >= 4) assert(errno == EIO);
    }
    unsigned char bytes[513] = {0};
    assert(evutil_secure_rng_init() == 0);
    assert(evutil_secure_rng_global_setup_locks_(1) == 0);
    assert(evutil_secure_rng_set_urandom_device_file(NULL) == -1);
    evutil_free_secure_rng_globals_locks();
    rng_calls = 0; requested = 0;
    ev_arc4random_buf(NULL, 0);
    assert(rng_calls == 0);
    ev_arc4random_buf(bytes, sizeof(bytes));
    assert(rng_calls == 3 && requested == sizeof(bytes));
    for (size_t i = 0; i < sizeof(bytes); ++i) assert(bytes[i] == 0x7b);
    fail_at = rng_calls + 1;
    assert(evutil_secure_rng_init() == -1);
    puts("Libevent Orbis : 7 scénarios descripteurs, entropy chunks et init PASS");
}
"""
    with tempfile.TemporaryDirectory(prefix="libevent-faults-") as temp:
        path = Path(temp)
        c = path / "faults.c"
        c.write_text(source)
        binary = path / "faults"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                        "-Werror", "-UNDEBUG", str(c), "-o", str(binary)], check=True)
        subprocess.run([binary], check=True)
        for scenario, expected in ((7, 21), (8, 22), (9, 23)):
            actual = subprocess.run([binary, str(scenario)]).returncode
            assert actual == expected, (scenario, actual, expected)
        print("3 fautes d'entropie : arrêt explicite PASS")


if __name__ == "__main__":
    main()
