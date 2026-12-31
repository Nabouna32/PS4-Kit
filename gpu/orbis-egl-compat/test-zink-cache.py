#!/usr/bin/env python3
import runpy
from pathlib import Path
m = runpy.run_path(str(Path(__file__).with_name("zink-cache.py")))
old, new = m["ORIGINAL"], m["REPLACEMENT"]
actual = m["transform"]("prefix\n" + old + "\nsuffix")
assert actual == "prefix\n" + new + "\nsuffix"
assert new.index("if (!note)") < new.index("build_id_length(note)")
for invalid in ("", old + old, new):
    try:
        m["transform"](invalid)
    except ValueError:
        pass
    else:
        raise AssertionError("Transformation non unique acceptée")
print("Garde Zink : identité manquante/invalide, transformation unique")
