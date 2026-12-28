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

export_ipv4 = runpy.run_path(str(here / "export-sdk.py"))["export_ipv4_multicast"]
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    original = (here / "libc-overlay/netinet/in.h").read_text()
    paths = [root / name / "netinet/in.h" for name in ("include", "libc-overlay")]
    for path in paths:
        path.parent.mkdir(parents=True)
        path.write_text(original)
    export_ipv4(root)
    for path in paths:
        header = path.read_text()
        assert "#define IP_MULTICAST_IF    9\n" in header
        assert "#define IP_MULTICAST_TTL   10\n" in header
        assert "#define IP_ADD_MEMBERSHIP  12\n" in header
        assert "#define IP_DROP_MEMBERSHIP 13\n" in header
        names = {line.split()[1] for line in header.splitlines() if line.startswith("#define IP_")}
        assert names.isdisjoint({"IP_PKTOPTIONS", "IP_PMTUDISC", "IP_MTU_DISCOVER",
                                 "IP_RECVTTL", "IP_RECVTOS"})
    for changed in paths:
        for declaration in ("IP_MULTICAST_IF", "IP_MULTICAST_TTL", "IP_MTU_DISCOVER"):
            for path in paths:
                path.write_text(original)
            changed.write_text(original.replace(declaration, "UNEXPECTED"))
            try:
                export_ipv4(root)
            except (ValueError, RuntimeError, SystemExit) as exc:
                assert "Unexpected multicast declaration" in str(exc)
                assert declaration in str(exc)
            else:
                raise AssertionError("Une entrée modifiée doit être refusée")
print("Multicast IPv4 : deux chemins et refus des entrées inattendues vérifiés")

wchar = runpy.run_path(str(here / "wchar-limits.py"))
original = b"before\n" + wchar["OLD"] + b"\nafter\n"
corrected = wchar["rewrite_limits"](original)
assert corrected == b"before\n" + wchar["NEW"] + b"\nafter\n"
assert b"__WCHAR_MAX__" in corrected and b"__WCHAR_UNSIGNED__" in corrected
for unexpected in (b"", original + original):
    try:
        wchar["rewrite_limits"](unexpected)
    except ValueError:
        pass
    else:
        raise AssertionError("Une déclaration inattendue doit être refusée")
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    headers = {"wchar.h": corrected, "stdint.h": corrected}
    wchar["write_overlay"](headers, root)
    wchar["write_overlay"](headers, root)
    (root / "stdint.h").write_bytes(original)
    try:
        wchar["write_overlay"](headers, root)
    except ValueError:
        pass
    else:
        raise AssertionError("Un overlay incompatible doit être refusé")
print("Limites wchar_t : remplacement ciblé, overlay idempotent et conflits refusés")
