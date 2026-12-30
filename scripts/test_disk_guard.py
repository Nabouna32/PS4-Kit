#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tests Linux, processus et verrous réels, capacités et topologie simulées."""
import fcntl
import os
import lzma
import runpy
from pathlib import Path
import signal
import subprocess as sp
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

import disk_guard as guard

HERE = [sys.executable, "-B", str(Path(__file__).resolve())]
C = Path("windows-C.lock")
D = Path("D.lock")


def wait_for(name):
    deadline = time.monotonic() + 6
    while not Path(name).exists():
        if time.monotonic() > deadline:
            raise TimeoutError(name)
        time.sleep(.01)


def busy(path):
    with path.open() as stream:
        try:
            fcntl.flock(stream, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return True
    return False


def fixture(mode):
    guard.OWNER = os.getuid()
    guard.LOCKS = Path.cwd()
    guard.volume = lambda dest: (Path.cwd(), "windows-C")
    guard.shutil.disk_usage = lambda path: type("Usage", (), {"free": 250 * guard.GB})

    def measure():
        free = Path("free").read_text()
        Path(mode + ".measured").write_text(free)
        return int(free) * guard.GB

    guard.windows_free = measure
    original = guard.acquire

    def acquire(key):
        Path(mode + ".waiting").touch()
        return original(key)

    guard.acquire = acquire
    sys.argv = ["guard", "--dest", ".", "--peak-bytes", str(125 * guard.GB),
                "--margin-bytes", str(25 * guard.GB), "--", *HERE, "work", mode]
    try:
        return guard.main()
    except ValueError:
        return 75


def work(mode):
    if mode == "writer":
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        Path("live").touch()
        wait_for("finish")
        Path("finished").touch()
    elif mode == "worker":
        Path("guardian").write_text(str(os.getppid()))
        sp.Popen([*HERE, "work", "writer"], close_fds=True)
        time.sleep(4)
    elif mode == "first":
        fd = int(os.environ[guard.TOKEN])
        sp.run([*HERE, "nested"], pass_fds=(fd,), check=True, timeout=5)
        Path("ready").touch()
        wait_for("consume")
        Path("free").write_text("130")
    elif mode == "error":
        return 42
    return 0


class Tests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.addCleanup(os.chdir, Path.cwd())
        os.chdir(tmp.name)
        for lock in (C, D):
            lock.touch()
            lock.chmod(0o640)
        env = patch.dict(os.environ)
        env.start()
        self.addCleanup(env.stop)
        for key in (guard.TOKEN, "PS4_KIT_DISK_GUARD"):
            os.environ.pop(key, None)
        Path("free").write_text("210")

    def test_budget(self):
        g = guard.GB
        with patch("builtins.print") as warn:
            guard.check(200*g, 150*g, 125*g, 25*g)
            warn.assert_not_called()
            guard.check(100*g, 100*g, 90*g, 10*g)
            warn.assert_called_once()
        for h, d in [(99, 200), (149, 200), (220, 149), (None, 200), (220, None)]:
            with self.assertRaises(ValueError):
                guard.check(h and h*g, d and d*g, 125*g, 25*g)
        with self.assertRaises(ValueError):
            guard.check(99*g, 200*g, g, g)

    def test_nested_and_contention(self):
        with sp.Popen([*HERE, "first"]) as first:
            wait_for("ready")
            with sp.Popen([*HERE, "second"]) as second:
                wait_for("second.waiting")
                self.assertFalse(Path("second.measured").exists())
                self.assertTrue(busy(C))
                self.assertFalse(busy(D))
                self.assertEqual(Path("free").read_text(), "210")
                Path("consume").touch()
                self.assertEqual(first.wait(8), 0)
                self.assertEqual(second.wait(8), 75)
                self.assertEqual(Path("second.measured").read_text(), "130")

    def test_invalid_fd(self):
        for path in (C, D):
            with path.open() as stream:
                fd = stream.fileno()
                if path == D:
                    fcntl.flock(fd, fcntl.LOCK_EX)
                result = sp.run([*HERE, "bad"], env=dict(os.environ, PS4_KIT_DISK_FD=str(fd)),
                                pass_fds=(fd,), timeout=5)
                self.assertEqual(result.returncode, 75)
                self.assertFalse(Path("bad.measured").exists())

    def test_permissions(self):
        with patch.object(guard, "LOCKS", Path.cwd()), patch.object(guard, "OWNER", os.getuid()):
            C.chmod(0o644)
            with self.assertRaises(ValueError):
                guard.acquire("windows-C")
            Path("link.lock").symlink_to(C)
            with self.assertRaises(ValueError):
                guard.acquire("link")
            with self.assertRaises(FileNotFoundError):
                guard.acquire("missing")

    def seed_fixture(self):
        scripts = Path("scripts")
        scripts.mkdir()
        seed = scripts / "seed-build-tree.sh"
        # Isoler l'installation de garde réelle de la machine d'exécution.
        text = Path(__file__).with_name(seed.name).read_text()
        text = text.replace("/var/lib/ps4-kit", str(Path("configured-guard").absolute()))
        seed.write_text(text)
        Path("ps4-kit").write_text("#!/bin/sh\n[ \"$1\" = verify ] && [ -f \"$3/item\" ]\n")
        Path("ps4-kit").chmod(0o700)
        Path("source").mkdir()
        Path("source/item").write_text("sdk")
        Path("toolchain").mkdir()
        unified = Path("toolchain/test-unified-sdk.sh")
        unified.write_bytes((Path(__file__).resolve().parents[1] / unified).read_bytes())
        return seed, ["bash", unified, str(Path("source").resolve()), "--seed-only"]

    def test_unified_legacy(self):
        seed, command = self.seed_fixture()
        # Sans module ni verrou, notamment en conteneur CI.
        result = sp.run(command, capture_output=True, text=True, check=True, timeout=8)
        self.assertIn("admission disque inactive", result.stderr)
        self.assertIn("copie et refus", result.stdout)
        bad = dict(os.environ, PS4_KIT_DISK_GUARD="typo", PSB="new", SEED_SYSROOT="source")
        self.assertEqual(sp.run(["bash", seed], env=bad).returncode, 75)
        self.assertFalse(Path("new").exists())

    def test_seed(self):
        seed, command = self.seed_fixture()
        (seed.parent / "disk_guard.py").write_text(
            f"import sys, os\nsys.path.insert(0, {str(Path(__file__).parent.resolve())!r})\n"
            "import disk_guard as g\ng.OWNER = os.getuid()\ng.LOCKS = g.Path.cwd()\n"
            "g.volume = lambda d: (g.Path.cwd(), 'windows-C')\n"
            "g.windows_free = lambda: int(g.Path('free').read_text()) * g.GB\n"
            "g.shutil.disk_usage = lambda p: type('Usage', (), {'free': 250*g.GB})\n"
            "try: sys.exit(g.main())\nexcept (OSError, ValueError): sys.exit(75)\n")
        env = dict(os.environ, SEED_SYSROOT="source", PSB="new tree",
                   PS4_KIT_DISK_GUARD="required")
        result = sp.run(command, env=env, capture_output=True, text=True, check=True, timeout=8)
        self.assertIn(f"inode={C.stat().st_ino}", result.stderr)
        self.assertNotIn("inactive", result.stderr)
        nested = dict(env, PS4_KIT_DISK_FD="99999")
        nested.pop("PS4_KIT_DISK_GUARD")
        self.assertEqual(sp.run(["bash", seed], env=nested).returncode, 75)
        self.assertFalse(Path("new tree").exists())
        Path("free").write_text("99")
        self.assertEqual(sp.run(["bash", seed], env=env, timeout=6).returncode, 75)
        self.assertFalse(Path("new tree").exists())
        Path("free").write_text("210")
        sp.run(["bash", seed], env=env, check=True, timeout=6)
        self.assertEqual(Path("new tree/sysroot/item").read_text(), "sdk")
        self.assertFalse(busy(C))
        Path("configured-guard").mkdir()
        automatic = dict(os.environ, SEED_SYSROOT="source", PSB="auto tree")
        Path("free").write_text("99")
        self.assertEqual(sp.run(["bash", seed], env=automatic, timeout=6).returncode, 75)
        self.assertFalse(Path("auto tree").exists())
        Path("free").write_text("210")
        result = sp.run(["bash", seed], env=automatic, capture_output=True, text=True, check=True, timeout=6)
        self.assertIn(f"inode={C.stat().st_ino}", result.stderr)
        self.assertNotIn("inactive", result.stderr)
        self.assertEqual(Path("auto tree/sysroot/item").read_text(), "sdk")
        self.assertFalse(busy(C))

    def test_build_entries(self):
        repo = Path(__file__).resolve().parents[1]
        kit = repo / "ps4-kit"
        output = str(Path("absent tree").absolute())
        commands = [
            [kit, "prepare", "--llvm-archive", "missing", "--openorbis-archive",
             "missing", "--output", output],
            [kit, "runtime", "--sdk", "missing", "--output", output],
            [kit, "export", "--workspace", ".", "--runtime", ".", "--c-inputs",
             ".", "--openorbis-archive", "missing", "--qualified", ".", "--output", output],
            [kit, "check"],
            ["bash", repo / "samples/kit-test/build.sh", "Debug", output],
        ]
        for command in commands:
            with self.subTest(command=command):
                result = sp.run(command, env=dict(os.environ, PS4_KIT_DISK_FD="99999"),
                                capture_output=True, timeout=5)
                self.assertEqual(result.returncode, 75, result.stderr)
                self.assertFalse(Path(output).exists())
        for action in ("prepare", "runtime", "export", "check", "verify"):
            sp.run([kit, action, "--help"], env=dict(os.environ, PS4_KIT_DISK_FD="99999"),
                   capture_output=True, check=True, timeout=5)
        result = sp.run([kit, "verify", "--output", "missing"],
                        env=dict(os.environ, PS4_KIT_DISK_FD="99999"), capture_output=True)
        self.assertEqual(result.returncode, 1, result.stderr)

    def test_prepare_peak(self):
        repo = Path(__file__).resolve().parents[1]
        archive = Path("test.xz")
        archive.write_bytes(lzma.compress(bytes(12345)))
        peak = runpy.run_path(str(repo / "toolchain/prepare-runtime.py"))["prepare_peak"]
        self.assertEqual(peak(archive), 500012345)

    def test_python_build_worker(self):
        script = f"""
import os, sys, subprocess
sys.path.insert(0, {str(Path(__file__).resolve().parent)!r})
import disk_guard as g
g.OWNER = os.getuid()
g.LOCKS = g.Path.cwd()
g.volume = lambda d: (g.Path.cwd(), 'windows-C')
g.windows_free = lambda: int(g.Path('free').read_text()) * g.GB
g.shutil.disk_usage = lambda p: type('Usage', (), {{'free': 250*g.GB}})
g.admit_build('.', 1000000000)
fd = int(os.environ[g.TOKEN])
assert g.acquire('windows-C') == fd
g.Path('result').write_text('ok')
sys.exit(42)
"""
        for env in (dict(os.environ, PS4_KIT_DISK_GUARD="required"), dict(os.environ)):
            for free, status in (("99", 75), ("210", 42)):
                Path("result").unlink(missing_ok=True)
                Path("free").write_text(free)
                result = sp.run([sys.executable, "-B", "-c", script], env=env, timeout=5)
                self.assertEqual(result.returncode, status)
                self.assertEqual(Path("result").exists(), status == 42)
                self.assertFalse(busy(C))

    def test_installed_guard_never_falls_back(self):
        missing=Path("unconfigured")
        with patch.object(guard,"LOCKS",missing), patch.object(guard,"admit") as admission:
            guard.admit_build(".",1)
            admission.assert_not_called()
        broken=Path("broken-configuration")
        broken.symlink_to(missing)
        with patch.object(guard,"LOCKS",broken), patch.object(guard,"admit",side_effect=ValueError("lock invalid")) as admission:
            with self.assertRaises(SystemExit) as failure:
                guard.admit_build(".",1)
            self.assertEqual(failure.exception.code,75)
            admission.assert_called_once()

    def test_failure(self):
        self.assertEqual(sp.run([*HERE, "error"], timeout=5).returncode, 42)
        self.assertFalse(busy(C))

    def interrupt(self, sig, inner=False):
        with sp.Popen([*HERE, "worker"]) as outer:
            wait_for("live")
            guardian = int(Path("guardian").read_text())
            os.kill(guardian if inner else outer.pid, sig)
            if sig == signal.SIGKILL:
                if not inner:
                    self.assertEqual(outer.wait(5), -sig)
                os.killpg(guardian, signal.SIGTERM)
            time.sleep(.15)
            self.assertTrue(busy(C))
            Path("finish").touch()
            wait_for("finished")
            if outer.returncode is None:
                self.assertIn(outer.wait(5), (137, 143))
            for _ in range(200):
                if not busy(C):
                    return
                time.sleep(.01)
            self.fail("verrou non libéré")

    def test_term(self):
        self.interrupt(signal.SIGTERM)

    def test_kill_outer(self):
        self.interrupt(signal.SIGKILL)

    def test_kill_inner(self):
        self.interrupt(signal.SIGKILL, True)


if __name__ == "__main__":
    if sys.argv[1:2] == ["work"]:
        sys.exit(work(sys.argv[2]))
    if len(sys.argv) == 2 and not sys.argv[1].startswith("-"):
        sys.exit(fixture(sys.argv[1]))
    unittest.main()
