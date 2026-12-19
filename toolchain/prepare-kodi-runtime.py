#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compatibility entry for the locked LLVM build recipe."""
import runpy
from pathlib import Path

runpy.run_path(str(Path(__file__).with_name("prepare-runtime.py")), run_name="__main__")
