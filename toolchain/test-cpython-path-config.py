#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Tester getpath avec les mocks POSIX amont, sans sonde du système de fichiers réel."""
import argparse
import errno
from pathlib import Path
import runpy

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path)
parser.add_argument("--expect-upstream", action="store_true")
args = parser.parse_args()
source = args.source.resolve(strict=True)
upstream = runpy.run_path(str(source / "Lib/test/test_getpath.py"))
Mock = upstream["MockPosixNamespace"]
getpath = compile((source / "Modules/getpath.py").read_bytes(), "getpath.py", "exec")

base = "/fixture/runtime"
exe = "/fixture/application/bin/runner"
venv = "/fixture/application"
paths = [base + "/lib/python314.zip"]
outputs = dict(executable=exe, base_executable=exe, prefix=base, exec_prefix=base,
               base_prefix=base, base_exec_prefix=base, module_search_paths_set=1,
               module_search_paths=paths)
explicit = dict(outputs, isolated=1, use_environment=0, home=base,
                program_name=exe, stdlib_dir=base+"/lib")

def setup(config, injected=None, sentinel=True):
    ns = Mock(config=config, argv0=exe, real_executable=exe)
    ns.add_known_xfile(exe)
    ns.add_known_dir(base)
    if sentinel:
        ns.add_known_file(venv + "/pyvenv.cfg", [f"home = {base}"])
    reads = []
    original = ns.readlines
    def readlines(path):
        if path.endswith("/pyvenv.cfg"):
            reads.append(path)
            if injected is not None:
                raise OSError(injected, "synthetic getpath I/O error")
        return original(path)
    ns["readlines"] = readlines
    return ns, reads

def run(config, injected=None, sentinel=True):
    ns, reads = setup(config, injected, sentinel)
    exec(getpath, ns)
    return ns["config"], reads

def expect_error(config, code):
    ns, reads = setup(config, code)
    try:
        exec(getpath, ns)
    except OSError as error:
        assert error.errno == code and reads == [venv + "/pyvenv.cfg"]
    else:
        raise AssertionError(f"getpath hid error {code}")

actual, reads = run(explicit)
if args.expect_upstream:
    assert actual["prefix"] == actual["exec_prefix"] == venv
    assert reads == [venv + "/pyvenv.cfg"]
    expect_error(explicit, errno.EINVAL)
    print("CPython amont : configuration explicite écrasée ; sonde facultative EINVAL reproduite")
else:
    assert not reads
    assert all(actual[key] == expected for key, expected in outputs.items())
    for code in (errno.EINVAL, errno.EIO, errno.EACCES):
        actual, reads = run(explicit, code)
        assert not reads and all(actual[key] == expected for key, expected in outputs.items())
    actual, reads = run(explicit, sentinel=False)
    assert not reads and all(actual[key] == expected for key, expected in outputs.items())
    print("CPython isolé complet : aucune lecture pyvenv.cfg, sorties exactes")
# La découverte ordinaire ou partielle reste identique.
for config in (dict(explicit, isolated=0), dict(explicit, use_environment=1),
               dict(explicit, home=None), dict(explicit, base_prefix=None), dict(explicit, base_executable=""),
               dict(explicit, module_search_paths_set=0)):
    actual, reads = run(config)
    assert reads == [venv + "/pyvenv.cfg"]
    assert actual["prefix"] == actual["exec_prefix"] == venv
    for code in (errno.EINVAL, errno.EIO):
        expect_error(config, code)
# PermissionError est déjà un refus facultatif traité par l'amont ; ne pas
# changer cette règle dans les configurations ordinaires. Aucun accès réel.
actual, reads = run(dict(explicit, base_prefix=None), errno.EACCES)
assert reads == [venv + "/pyvenv.cfg", venv + "/bin/pyvenv.cfg"]
assert actual["prefix"] == actual["exec_prefix"] == base
print("CPython normal/partiel : découverte préservée, EINVAL/EIO propagés, PermissionError amont inchangé")
