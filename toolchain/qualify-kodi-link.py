# SPDX-License-Identifier: MIT
"""Compatibility import for the hash-pinned VideoOut presenter check."""
import runpy
from pathlib import Path

globals().update({k: v for k, v in runpy.run_path(str(Path(__file__).with_name("link_tools.py"))).items()
                  if not k.startswith("_")})
