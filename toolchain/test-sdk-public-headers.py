#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inventory every SDK runtime header and exercise generated Mouse target metadata."""
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
EXPORT = runpy.run_path(str(HERE / "export-sdk.py"))
copy_headers = EXPORT["copy_runtime_headers"]
public = EXPORT["PUBLIC_RUNTIME_HEADERS"]
private = EXPORT["PRIVATE_PROVIDER_HEADERS"]
source = HERE.parent / "runtime/ps4-kit"


def rejected(src, dst, message):
    try:
        copy_headers(src, dst)
    except (ValueError, RuntimeError, SystemExit) as exc:
        assert message in str(exc), exc
    else:
        raise AssertionError(message)


with tempfile.TemporaryDirectory(prefix="kit-public-headers-") as temporary:
    root = Path(temporary)
    out = root / "fixture"
    copy_headers(source, out)
    headers = out / "include/ps4-kit"
    assert {p.name for p in headers.iterdir()} == public
    assert {"audio_port.h", "mouse.h", "mouse_events.h", "pad_sensors.h", "pad_haptics.h", "system_icons.h"} <= public and private == {"cpython-fd-policy.h"}
    for name in public:
        assert (headers / name).read_bytes() == (source / name).read_bytes()
    assert not (headers / "cpython-fd-policy.h").exists()
    assert headers / "capabilities.h" == out / EXPORT["verifier"].CAPABILITY_HEADER
    # The sample must not use a permanently local source include override.
    cmake = (HERE.parent / "samples/mouse-check/CMakeLists.txt").read_text()
    assert "find_package(PS4Kit CONFIG REQUIRED)" in cmake
    assert "PS4Kit::Mouse" in cmake and "../../runtime" not in cmake
    (out / "lib").mkdir()
    EXPORT["metadata"](out, ["libEGL.a", "libGLESv2.a"])
    consumer = root / "consumer"
    consumer.mkdir()
    (consumer / "CMakeLists.txt").write_text('''cmake_minimum_required(VERSION 3.20)
project(contract NONE)
find_package(PS4Kit CONFIG REQUIRED)
get_target_property(libs PS4Kit::Mouse INTERFACE_LINK_LIBRARIES)
get_target_property(inc PS4Kit::Mouse INTERFACE_INCLUDE_DIRECTORIES)
if(NOT libs STREQUAL "-lSceMouse;-lSceSysmodule;-lSceUserService")
  message(FATAL_ERROR "Mouse dependency contract changed: ${libs}")
endif()
if(NOT EXISTS "${inc}/ps4-kit/mouse.h")
  message(FATAL_ERROR "Exported Mouse header absent")
endif()
''' )
    subprocess.run(["cmake", "-S", consumer, "-B", root / "cmake",
                    f"-DPS4Kit_DIR={out}/lib/cmake/PS4Kit"], check=True,
                   stdout=subprocess.DEVNULL)

    mock = root / "mock"
    shutil.copytree(source, mock)
    missing = root / "missing"
    (mock / "mouse.h").unlink()
    rejected(mock, missing, "Unclassified/missing")
    assert not missing.exists()
    shutil.copyfile(source / "mouse.h", mock / "mouse.h")
    (mock / "new.h").write_text("unclassified")
    rejected(mock, root / "extra", "Unclassified/missing")
    (mock / "new.h").unlink()
    (mock / "mouse.h").unlink()
    (mock / "mouse.h").symlink_to(source / "mouse.h")
    rejected(mock, root / "symlink", "Invalid runtime header input")
    (mock / "mouse.h").unlink()
    shutil.copyfile(source / "mouse.h", mock / "mouse.h")
    rejected(mock, out, "Duplicate export path")
    redirected = root / "redirected"
    redirected.mkdir()
    (redirected / "include").symlink_to(out / "include", target_is_directory=True)
    rejected(mock, redirected, "Redirected public header directory")

print(f"PASS {len(public)} public headers, {len(private)} private provider header, Mouse metadata, five rejection cases")
