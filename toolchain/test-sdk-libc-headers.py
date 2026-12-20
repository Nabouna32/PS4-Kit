#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check that SDK declarations do not overwrite the locked runtime headers."""
from pathlib import Path
import runpy
import tempfile

here = Path(__file__).resolve().parent
copy_libc_headers = runpy.run_path(str(here / "export-sdk.py"))["copy_libc_headers"]
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    base = root / "runtime/sysroot/libc-overlay"
    base.mkdir(parents=True)
    (base / "fcntl.h").write_text("runtime\n")
    output = root / "sdk"
    copy_libc_headers(root / "runtime", output)
    overlay = output / "libc-overlay"
    assert (overlay / "fcntl.h").read_text() == "runtime\n"
    for name in ("stdlib.h", "string.h"):
        assert not (base / name).exists()
        assert (overlay / name).read_bytes() == (here / "sdk-libc-overlay" / name).read_bytes()
    (base / "string.h").write_text("conflict\n")
    try:
        copy_libc_headers(root / "runtime", root / "conflicting-sdk")
    except (ValueError, RuntimeError, SystemExit) as exc:
        assert "Duplicate export path" in str(exc), exc
    else:
        raise AssertionError("SDK declaration must not overwrite a runtime header")
print("SDK libc: runtime headers preserved; duplicate paths rejected")
