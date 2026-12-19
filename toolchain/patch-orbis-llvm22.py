#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Apply the PS4 Kit's libc compatibility rules to the locked LLVM 22 source.

The upstream LLVM files remain under Apache-2.0 WITH LLVM-exception.
Operate on a fresh extracted candidate, never on a shared upstream tree.
"""
import argparse
from pathlib import Path
import re


def replace_once(path, old, new):
    text = path.read_text()
    if text.count(old) != 1:
        raise ValueError(f"{path.name}: expected exactly one matching source rule")
    path.write_text(text.replace(old, new))


def patch(root):
    # Same compatibility rule as the kit's LLVM 21 script: OpenOrbis uses
    # a musl C library despite the FreeBSD target triple.
    changes = 0
    for directory in ("libcxx/include", "libcxx/src"):
        for path in sorted((root / directory).rglob("*")):
            if not path.is_file() or path.is_symlink():
                continue
            try:
                text = path.read_text()
            except UnicodeDecodeError:
                continue
            new = text.replace("defined(__FreeBSD__)",
                               "(defined(__FreeBSD__) && !defined(__PS4__))")
            new = re.sub(r"^(#[ ]*)ifdef __FreeBSD__\b",
                         r"\1if defined(__FreeBSD__) && !defined(__PS4__)",
                         new, flags=re.MULTILINE)
            if new != text:
                path.write_text(new)
                changes += 1
    if not changes:
        raise ValueError("No libc++ FreeBSD platform branches matched")
    replace_once(root / "libcxxabi/src/cxa_guard_impl.h",
                 "#elif defined(SYS_gettid) && _LIBCPP_HAS_THREAD_API_PTHREAD",
                 "#elif defined(SYS_gettid) && _LIBCPP_HAS_THREAD_API_PTHREAD && !defined(__PS4__)")
    replace_once(root / "libcxx/src/filesystem/operations.cpp",
                 "#if __has_include(<sys/sendfile.h>)",
                 "#if __has_include(<sys/sendfile.h>) && !defined(__PS4__)")
    replace_once(root / "libcxx/include/__locale_dir/locale_base_api.h",
                 "#  elif defined(__linux__)",
                 "#  elif defined(__linux__) || defined(__PS4__)")
    # Our target needs the compiler-facing entry point. The kit supplies
    # __cxa_thread_atexit_impl; configure libc++abi to require it strongly.
    replace_once(root / "libcxxabi/src/cxa_thread_atexit.cpp",
                 "#if defined(__linux__) || defined(__Fuchsia__)\nextern",
                 "#if defined(__linux__) || defined(__Fuchsia__) || defined(__PS4__)\nextern")
    return changes


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    args = parser.parse_args()
    print(f"Patched libc++ platform branches in {patch(args.source)} files")
