#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercer la branche Orbis réelle du correctif avec des doubles hôtes."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

TOOLS = Path(__file__).resolve().parent
LOCK = json.loads((TOOLS / "libsodium.lock.json").read_text())
PATCH = TOOLS / "libsodium-1.0.23-orbis-profile.patch"


def extract(start, end):
    lines = PATCH.read_text().splitlines()
    a = lines.index(start)
    b = lines.index(end, a + 1)
    assert all(line.startswith("+") for line in lines[a:b])
    return "\n".join(line[1:] for line in lines[a:b]) + "\n"


def main():
    assert hashlib.sha256(PATCH.read_bytes()).hexdigest() == LOCK["patch_sha256"]
    entropy = extract("+/* Use the Kit's standard system entropy, never seed an alternative RNG. */",
                      "+#elif defined(HAVE_SAFE_ARC4RANDOM)")
    allocate = extract("+    (void) size;", "+#else")
    release = extract("+    if (ptr != NULL) {", "+#else")
    source = r"""
#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
static int scenario, calls, fail_at;
static size_t requested;
static ssize_t getrandom(void *buf, size_t count, unsigned flags)
{
    assert(count > 0 && count <= 256 && flags == 0);
    calls++;
    if (scenario == 1 && calls <= 3) { errno = EINTR; return -1; }
    if (scenario == 2) { assert(calls <= 8); errno = EINTR; return -1; }
    if (calls == fail_at) {
        if (scenario == 3) { errno = EIO; return -1; }
        if (scenario == 4) return (ssize_t)(count - 1);
        if (scenario == 5) return 0;
        if (scenario == 6) { errno = EAGAIN; return -1; }
    }
    requested += count;
    memset(buf, 0x7b, count);
    return (ssize_t) count;
}
static _Noreturn void sodium_misuse(void)
{
    if (scenario == 2) assert(calls == 8);
    if (scenario >= 3 && scenario <= 6) assert(calls == fail_at);
    _Exit(91);
}
""" + entropy + r"""
static void *guarded_alloc(size_t size)
{
""" + allocate + r"""
}
static void guarded_free(void *ptr)
{
""" + release + r"""
}
int main(int argc, char **argv)
{
    unsigned char bytes[513] = {0};
    if (argc > 1) {
        scenario = atoi(argv[1]);
        fail_at = 2;
        if (scenario == 7) guarded_free(bytes);
        else randombytes_sysrandom_buf(bytes, sizeof bytes);
        return 99;
    }
    randombytes_sysrandom_stir();
    randombytes_sysrandom_buf(NULL, 0);
    assert(calls == 0);
    randombytes_sysrandom_buf(bytes, sizeof bytes);
    assert(calls == 3 && requested == sizeof bytes);
    for (size_t i = 0; i < sizeof bytes; i++) assert(bytes[i] == 0x7b);
    assert(randombytes_sysrandom() == UINT32_C(0x7b7b7b7b));
    assert(randombytes_sysrandom_close() == 0);
    scenario = 1;
    calls = 0;
    requested = 0;
    randombytes_sysrandom_buf(bytes, sizeof bytes);
    assert(calls == 6 && requested == sizeof bytes);
    assert(guarded_alloc(32) == NULL && errno == ENOSYS);
    assert(guarded_alloc(0) == NULL && errno == ENOSYS);
    guarded_free(NULL);
    puts("Sodium Orbis : fragments exacts, chunks, EINTR et refus allocation PASS");
    return 0;
}
"""
    with tempfile.TemporaryDirectory(prefix="sodium-faults-") as directory:
        root = Path(directory)
        c = root / "faults.c"
        c.write_text(source)
        binary = root / "faults"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                        "-Werror", "-UNDEBUG", str(c), "-o", str(binary)], check=True)
        subprocess.run([binary], check=True)
        for scenario in range(2, 8):
            assert subprocess.run([binary, str(scenario)]).returncode == 91, scenario
        print("6 parcours d'échec explicite PASS ; aucune entropie faible ni faux succès")


if __name__ == "__main__":
    main()
