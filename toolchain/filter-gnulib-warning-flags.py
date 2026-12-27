#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Filtre les sorties du préprocesseur dans le détecteur de drapeaux gnulib."""
import pathlib
import sys

BEFORE = "gl_options=`grep -v '#' conftest.out`"
AFTER = "gl_options=`grep -E '^[[:space:]]*-W[a-zA-Z0-9=-]+[[:space:]]*$' conftest.out`"

def filter_configure(path: pathlib.Path) -> None:
    content = path.read_text()
    if content.count(BEFORE) != 1 or AFTER in content:
        raise ValueError(f"{path}: détecteur gnulib inattendu")
    path.write_text(content.replace(BEFORE, AFTER))
    print(f"{path}: détecteur de drapeaux gnulib filtré")

if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("Usage: filter-gnulib-warning-flags.py CONFIGURE...")
    try:
        for name in sys.argv[1:]:
            filter_configure(pathlib.Path(name))
    except (OSError, ValueError) as error:
        sys.exit(str(error))
