#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Admission des écritures lourdes Linux et WSL2. Voir disk-guard.md."""
import argparse
import ctypes
import fcntl
import os
from pathlib import Path
import shutil
import signal
import stat
import subprocess
import sys

GB = 10**9
OWNER = 0
LOCKS = Path("/var/lib/ps4-kit")
TOKEN = "PS4_KIT_DISK_FD"
SIGNALS = (signal.SIGTERM, signal.SIGINT, signal.SIGHUP)


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def volume(destination):
    path = Path(destination).resolve()
    while True:
        try:
            dev = path.stat().st_dev
            break
        except FileNotFoundError:
            path = path.parent
    require(path.is_dir(), "destination invalide")
    wsl = ("microsoft" in os.uname().release.lower()
           or "WSL_DISTRO_NAME" in os.environ or "WSL_INTEROP" in os.environ)
    if wsl:
        require(dev == os.stat("/").st_dev and os.environ.get("WSL_DISTRO_NAME")
                and "wsl2" in os.uname().release.lower(), "destination WSL2 inconnue")
        return path, "windows-C"
    key = f"{os.major(dev)}:{os.minor(dev)}"
    block = (Path("/sys/dev/block") / key).resolve(strict=True)
    require("virtual" not in block.parts, "volume virtuel non qualifié")
    return path, key


def windows_free():
    # Profil WSL2 standard uniquement. Contrôler le VHDX, pas la lettre du cwd.
    script = r"""
$ErrorActionPreference = 'Stop'
$d = @(Get-ChildItem HKCU:\Software\Microsoft\Windows\CurrentVersion\Lxss |
       Get-ItemProperty | Where-Object DistributionName -eq $env:WSL_DISTRO_NAME)
if ($d.Count -ne 1 -or $d[0].Version -ne 2) { throw 'WSL2' }
$name = $d[0].VhdFileName
if (!$name) { $name = 'ext4.vhdx' }
if ($name -ne 'ext4.vhdx') { throw 'VHDX' }
$file = Get-Item -LiteralPath (Join-Path $d[0].BasePath $name)
if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'reparse' }
$c = Get-Volume -DriveLetter C
$v = Get-Volume -FilePath $file.FullName
if (!$c.UniqueId -or @($v).Count -ne 1 -or $v.UniqueId -ne $c.UniqueId) { throw 'volume' }
[IO.DriveInfo]::new('C').AvailableFreeSpace
"""
    env = dict(os.environ, WSLENV="WSL_DISTRO_NAME/w")
    output = subprocess.check_output(
        ["/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe",
         "-NoProfile", "-NonInteractive", "-Command", script],
        env=env, timeout=20, stdin=subprocess.DEVNULL).strip()
    require(output.isdigit(), "mesure Windows inconnue")
    return int(output)


def acquire(key):
    directory = LOCKS.lstat()
    require(stat.S_ISDIR(directory.st_mode) and directory.st_uid == OWNER
            and not directory.st_mode & 0o022, "répertoire de verrou non fiable")
    name = LOCKS / (key + ".lock")
    info = name.lstat()
    require(stat.S_ISREG(info.st_mode) and info.st_uid == OWNER and info.st_nlink == 1
            and stat.S_IMODE(info.st_mode) == 0o640, "verrou non fiable")
    if TOKEN in os.environ:
        fd = int(os.environ[TOKEN])
        require(fd >= 3 and os.path.samestat(info, os.fstat(fd)), "mauvais volume")
        rows = Path(f"/proc/self/fdinfo/{fd}").read_text().splitlines()
        require(any(row.startswith("lock:") and row.split()[2:5] ==
                    ["FLOCK", "ADVISORY", "WRITE"] and row.split()[-2:] == ["0", "EOF"]
                    for row in rows), "verrou hérité invalide")
        return fd
    fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW)
    require(os.path.samestat(info, os.fstat(fd)), "verrou remplacé")
    fcntl.flock(fd, fcntl.LOCK_EX)
    return fd


def check(host, guest, peak, margin):
    require(type(host) is int and host >= 0, "mesure hôte inconnue")
    if host < 200 * GB:
        print(f"Attention, hôte sous 200 Go ({host} octets libres)", file=sys.stderr)
    require(type(guest) is int and guest >= 0, "mesure destination inconnue")
    require(peak > 0 and margin > 0 and host >= 100 * GB
            and min(host, guest) >= peak + margin,
            f"espace insuffisant ou budget invalide ({host=}, {guest=}, {peak=}, {margin=})")


def supervise(command, fd):
    # Deux sous-récolteurs. Si l'un disparaît, l'autre conserve le FD
    # et adopte les descendants, même si les outils ferment leurs FD.
    require(ctypes.CDLL(None).prctl(36, 1, 0, 0, 0) == 0, "subreaper indisponible")
    old = signal.pthread_sigmask(signal.SIG_BLOCK, SIGNALS)
    pid = os.fork()
    if not pid:
        os.setsid()
        require(ctypes.CDLL(None).prctl(36, 1, 0, 0, 0) == 0, "subreaper indisponible")
        worker = os.fork()
        if not worker:
            for sig in (*SIGNALS, signal.SIGPIPE):
                signal.signal(sig, signal.SIG_DFL)
            signal.pthread_sigmask(signal.SIG_SETMASK, old)
            os.set_inheritable(fd, True)
            os.environ[TOKEN] = str(fd)
            if command is None:
                # Continuer le CLI Python dans le seul processus de travail.
                return None
            os.execvp(command[0], command)
        target = worker
    else:
        target = pid
    interrupted = 0

    def stop(sig, frame):
        nonlocal interrupted
        interrupted = 128 + sig
        if pid:
            try:
                os.killpg(pid, sig)
            except ProcessLookupError:
                try:
                    os.kill(pid, sig)
                except ProcessLookupError:
                    pass

    for sig in SIGNALS:
        signal.signal(sig, stop)
    signal.pthread_sigmask(signal.SIG_SETMASK, old)
    failed = False
    result = 75
    while True:
        try:
            child, status = os.wait()
        except ChildProcessError:
            break
        if child == target:
            result = os.waitstatus_to_exitcode(status)
        elif status:
            failed = True
    return interrupted or (128 - result if result < 0 else result) or int(failed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kit-build", action="store_true")
    parser.add_argument("--dest", required=True)
    budget = parser.add_mutually_exclusive_group(required=True)
    budget.add_argument("--peak-bytes", type=int)
    budget.add_argument("--copy-tree")
    parser.add_argument("--margin-bytes", type=int)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    require(len(args.command) >= 2 and args.command[0] == "--", "commande manquante")
    if args.kit_build:
        require(args.peak_bytes and args.margin_bytes is None, "budget Kit invalide")
        admit_build(args.dest, args.peak_bytes, command=args.command[1:])
        return
    require(args.margin_bytes is not None, "marge manquante")
    peak = args.peak_bytes
    if args.copy_tree is not None:
        def peak():
            return int(subprocess.check_output(
                ["du", "-sb", "--count-links", "--", args.copy_tree]).split(b"\t", 1)[0])
    return supervise(args.command[1:], admit(args.dest, peak, args.margin_bytes))


def admit(dest, peak, margin, extra=()):
    path, key = volume(dest)
    fd = acquire(key)
    for target in (dest, *extra):
        require(volume(target)[1] == key, "volume modifié ou destinations distinctes")
    if callable(peak):
        peak = peak()
    host = windows_free() if key == "windows-C" else shutil.disk_usage(path).free
    check(host, shutil.disk_usage(path).free, peak, margin)
    info = os.fstat(fd)
    print(f"Admission active — {key} dev={info.st_dev} inode={info.st_ino} "
          f"groupe={info.st_gid} hôte={host} pic={peak} marge={margin}", file=sys.stderr)
    return fd


def installed_guard():
    """L'installation administrateur existante implique l'admission obligatoire.

    Un dossier incomplet ou redirigé n'est pas une désactivation : admit()
    vérifiera sa topologie, ses droits et le verrou réel, puis refusera.
    """
    try:
        LOCKS.lstat()
        return True
    except FileNotFoundError:
        return False


def admit_build(dest, peak, extra=(), command=None):
    """Un garde installé ou un FD hérité impose toujours la validation."""
    try:
        mode = os.environ.get("PS4_KIT_DISK_GUARD")
        require(mode in (None, "required"), "PS4_KIT_DISK_GUARD invalide")
        if mode is None and TOKEN not in os.environ and not installed_guard():
            print("Attention, admission disque inactive (voir scripts/disk-guard.md)",
                  file=sys.stderr)
            if command:
                os.execvp(command[0], command)
            return
        temporary = os.path.abspath(os.environ.get("TMPDIR") or "/tmp")
        require(Path(temporary).is_dir() and os.access(temporary, os.W_OK | os.X_OK), "TMPDIR inaccessible")
        fd = admit(dest, peak, 5 * GB, (*extra, temporary))
        # Éviter les replis de tempfile et des compilateurs sur un autre volume.
        for name in ("TMPDIR", "TEMP", "TMP"):
            os.environ[name] = temporary
        result = supervise(command, fd)
        if result is not None:
            sys.exit(result)
    except (OSError, ValueError, OverflowError, subprocess.SubprocessError) as error:
        print(f"Admission refusée — {error}", file=sys.stderr)
        sys.exit(75)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"Admission refusée — {error}", file=sys.stderr)
        sys.exit(75)
