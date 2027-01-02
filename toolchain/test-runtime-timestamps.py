#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tester les dates POSIX et le contrat de liaison sans SDK ni console."""
import os
from pathlib import Path
import runpy
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
policy = runpy.run_path(str(ROOT / "toolchain/export-sdk.py"))["runtime_link_wrap_policy"]
required = ("exit open close stat lstat access mkdir rmdir unlink rename getcwd chdir fchdir "
            "fstatat openat faccessat mkdirat renameat unlinkat fchmodat realpath readlink "
            "readlinkat").split()
defined = {"__wrap_" + name: "T" for name in required}
flags = shlex.split(policy(defined))
assert "-Wl,--wrap=utimensat" not in flags
assert len(flags) == len(required)
assert "__wrap_utimensat" not in (ROOT / "runtime/ps4_fileat.cpp").read_text()
try:
    policy({**defined, "__wrap_utimensat": "T"})
except ValueError as error:
    assert "utimensat" in str(error)
else:
    raise AssertionError("Le wrapper récursif a été accepté")

CC = shlex.split(os.environ.get("CC", "cc"))
CFLAGS = ["-std=c11", "-D_GNU_SOURCE", "-Wall", "-Wextra", "-Werror", "-UNDEBUG"]

# Modèle borné du comportement libc constaté : utimes -> futimesat -> utimensat.
# Le faux wrapper historique s'arrête explicitement au deuxième passage.
# L'implémentation native de la fixture signale ENOSYS, sans accès à un fichier.
LIBC = r"""
#include <sys/stat.h>
#include <sys/time.h>
#include <errno.h>
#include <fcntl.h>
int native_calls, wrap_calls;
int futimesat(int fd, const char* path, const struct timeval times[2]) {
    (void)times;
    return utimensat(fd, path, 0, 0);
}
int utimes(const char* path, const struct timeval times[2]) {
    return futimesat(AT_FDCWD, path, times);
}
"""
NATIVE = r"""
#include <sys/stat.h>
#include <sys/time.h>
#include <errno.h>
extern int native_calls, wrap_calls;
int utimensat(int fd, const char* path, const struct timespec times[2], int flags) {
    (void)fd; (void)path; (void)times; (void)flags;
    ++native_calls; errno = ENOSYS; return -1;
}
int __wrap_utimensat(int fd, const char* path, const struct timespec times[2], int flags) {
    (void)fd; (void)times; (void)flags;
    if (++wrap_calls == 2) { errno = ELOOP; return -1; }
    return utimes(path, 0);
}
"""
MAIN = r"""
#include <sys/time.h>
#include <errno.h>
#include <assert.h>
extern int native_calls, wrap_calls;
int main(int argc, char** argv) {
    (void)argv;
    assert(utimes("fixture", 0) == -1);
    if (argc == 2) {
        assert(errno == ELOOP && wrap_calls == 2 && native_calls == 0);
    } else {
        assert(errno == ENOSYS && wrap_calls == 0 && native_calls == 1);
    }
    return 0;
}
"""
HOST = r"""
#include <sys/stat.h>
#include <sys/time.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <assert.h>
#include <time.h>
int main(int argc, char** argv) {
    assert(argc == 2);
    int fd = open(argv[1], O_WRONLY | O_CREAT | O_EXCL, 0600);
    assert(fd >= 0);
    assert(close(fd) == 0);
    struct timeval tv[2] = {{100000, 0}, {100001, 0}};
    assert(utimes(argv[1], tv) == 0);
    struct stat st;
    assert(stat(argv[1], &st) == 0 && st.st_mtime == 100001);
    struct timespec ts[2] = {{100002, 0}, {100003, 0}};
    assert(utimensat(AT_FDCWD, argv[1], ts, 0) == 0);
    assert(stat(argv[1], &st) == 0 && st.st_mtime == 100003);
    assert(unlink(argv[1]) == 0);
    return 0;
}
"""
with tempfile.TemporaryDirectory(prefix="kit-timestamps-") as tmp:
    path = Path(tmp)
    for name, source in (("libc.c", LIBC), ("native.c", NATIVE),
                         ("main.c", MAIN), ("host.c", HOST)):
        (path / name).write_text(source)
    source_files = [str(path / n) for n in ("libc.c", "native.c", "main.c")]
    subprocess.run([*CC, *CFLAGS, *source_files, "-Wl,--wrap=utimensat",
                    "-o", str(path / "legacy")], check=True)
    subprocess.run([str(path / "legacy"), "legacy"], check=True, timeout=5)
    timestamp_flags = [f for f in flags if f.endswith("=utimensat")]
    subprocess.run([*CC, *CFLAGS, *source_files, *timestamp_flags,
                    "-o", str(path / "fixed")], check=True)
    subprocess.run([str(path / "fixed")], check=True, timeout=5)
    subprocess.run([*CC, *CFLAGS, str(path / "host.c"), *timestamp_flags,
                    "-o", str(path / "host")], check=True)
    subprocess.run([str(path / "host"), str(path / "timestamps")],
                   check=True, timeout=5)
print("PASS ancien cycle borné, erreur native préservée, dates hôte et garde de liaison.")
