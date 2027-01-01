#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Select the complete native POSIX semaphore family in an isolated SDK export."""
import hashlib
from pathlib import Path
import subprocess
import tempfile

# Exact OpenOrbis 0.5.4 archive members; none defines unrelated symbols.
MEMBERS = {
    "sem_init.lo": ("33cb132d4f191c5ed71f14ecab5cf993583d9d27ac07fdab5b295db45071bd8a", {"sem_init"}),
    "sem_destroy.lo": ("1109f4e6d42d89ad8ba38953c4a9b5a3576cbab06aec89569e42050d77e52024", {"sem_destroy"}),
    "sem_post.lo": ("f10abda234561bdef74a2b08547e6c864acd5b24052efe0bc5b7e80d5de2d8b6", {"sem_post"}),
    "sem_wait.lo": ("7e3b0f67e012f60e230f7f9bf3941149aab182e250f8c5316992c1502e367159", {"sem_wait"}),
    "sem_timedwait.lo": ("323eb1404dea5bb494f7e957fd676fce0b74dc73565ac5d37f56d919b19ebf29", {"sem_timedwait"}),
    "sem_trywait.lo": ("26b115cf820d55174570e0e2afdd7ad6a48799ddced83675ca8e3fc30298e475", {"sem_trywait"}),
    "sem_getvalue.lo": ("c735f461a9821b643d88d0c4976ad7b1a9cfd62d2083362be44cd45cc5259f5d", {"sem_getvalue"}),
    "sem_open.lo": ("1127aa2d6a03144bfb6bfaf195a3434225be5f79b2ea8fb58d43b56526726a31", {"sem_open", "sem_close"}),
    "sem_unlink.lo": ("ea563d1ab5e16e27c83c8359dd20c14f22fd8f59adcf906530aee87ea3b5e94b", {"sem_unlink"}),
}
SYMBOLS = set().union(*(names for _, names in MEMBERS.values()))


def command(*args, **kwargs):
    return subprocess.check_output(list(map(str, args)), **kwargs)


def apply(sdk, llvm_major):
    sdk = sdk.resolve(strict=True)
    lib = sdk / "lib/libc.a"
    ar, nm = f"llvm-ar-{llvm_major}", f"llvm-nm-{llvm_major}"
    native = command(f"llvm-readelf-{llvm_major}", "--dyn-syms", "-W",
                     sdk / "lib/libkernel.so", text=True)
    exported = {row.split()[-1] for row in native.splitlines()
                if "GLOBAL" in row and "UND" not in row and "FUNC" in row}
    if not SYMBOLS <= exported:
        raise ValueError(f"Famille POSIX sem incomplète dans libkernel : {sorted(SYMBOLS - exported)}")
    before = command(ar, "t", lib, text=True).splitlines()
    with tempfile.TemporaryDirectory(prefix="ps4-kit-semaphore-") as directory:
        for member, (expected, names) in MEMBERS.items():
            if before.count(member) != 1:
                raise ValueError(f"Membre semaphore absent ou ambigu : {member}")
            content = command(ar, "p", lib, member)
            if hashlib.sha256(content).hexdigest() != expected:
                raise ValueError(f"Membre semaphore inattendu : {member}")
            path = Path(directory) / member
            path.write_bytes(content)
            definitions = {row.split()[-1] for row in command(
                nm, "--defined-only", "--extern-only", path, text=True).splitlines() if row}
            if definitions != names:
                raise ValueError(f"Contrat des symboles modifié : {member}")
        # Validate all inputs before changing only the staged archive.
        subprocess.run([ar, "d", str(lib), *MEMBERS], check=True)
        subprocess.run([ar, "sD", str(lib)], check=True)
    after = command(ar, "t", lib, text=True).splitlines()
    if after != [member for member in before if member not in MEMBERS]:
        raise ValueError("Inventaire de la libc inattendu après retrait")
    return {"provider": "libkernel", "symbols": sorted(SYMBOLS),
            "removed_member_sha256": {member: digest for member, (digest, _) in MEMBERS.items()},
            "archive_sha256": hashlib.sha256(lib.read_bytes()).hexdigest()}
