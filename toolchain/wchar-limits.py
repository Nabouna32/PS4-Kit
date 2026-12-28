#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Adapter les limites wchar_t des en-têtes OpenOrbis verrouillés."""
from pathlib import Path
import hashlib
import sys

DIGESTS = {
    "wchar.h": "4c9278135459b5aca30f1298f7eddbbfeb1516252f036bbaed29ce5c9afbca21",
    "stdint.h": "b6e77f1611e56cf499233172cab8bc09c0f7d937f3daa5ad552e1712fc6663e5",
}
OLD = br"""#if L'\0'-1 > 0
#define WCHAR_MAX (0xffffffffu+L'\0')
#define WCHAR_MIN (0+L'\0')
#else
#define WCHAR_MAX (0x7fffffff+L'\0')
#define WCHAR_MIN (-1-0x7fffffff+L'\0')
#endif"""
NEW = br"""/* PS4-Kit: limites du type choisi par le compilateur, distinctes de wint_t. */
#ifndef __WCHAR_MAX__
#error Missing compiler wchar_t limits
#endif
#define WCHAR_MAX (__WCHAR_MAX__+L'\0')
#ifdef __WCHAR_UNSIGNED__
#define WCHAR_MIN (0+L'\0')
#else
#define WCHAR_MIN (-1-__WCHAR_MAX__+L'\0')
#endif"""


def rewrite_limits(data):
    if data.count(OLD) != 1:
        raise ValueError("Unexpected wchar_t limit declarations")
    return data.replace(OLD, NEW)


def corrected_headers(source):
    headers = {}
    for name, expected in DIGESTS.items():
        data = (source / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != expected:
            raise ValueError(f"Unexpected OpenOrbis header: {name}")
        headers[name] = rewrite_limits(data)
    return headers


def write_overlay(headers, overlay):
    overlay.mkdir(parents=True, exist_ok=True)
    for name, data in headers.items():
        path = overlay / name
        if path.exists():
            if path.read_bytes() != data:
                raise ValueError(f"Unexpected wchar_t overlay: {path}")
            continue
        path.write_bytes(data)


def export_headers(output):
    headers = corrected_headers(output / "include")
    write_overlay(headers, output / "libc-overlay")
    for name, data in headers.items():
        (output / "include" / name).write_bytes(data)


if __name__ == "__main__":
    write_overlay(corrected_headers(Path(sys.argv[1])), Path(sys.argv[2]))
