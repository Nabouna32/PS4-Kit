#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Contrat de lien CMake, sans matériel ni lecture de fichiers propriétaires."""
from pathlib import Path
import runpy
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
metadata=runpy.run_path(str(root/"toolchain/export-sdk.py"))["metadata"]
with tempfile.TemporaryDirectory(prefix="kit-graphics-cmake-") as directory:
    work=Path(directory)
    sdk=work/"sdk"
    (sdk/"lib").mkdir(parents=True)
    metadata(sdk,["libEGL.a","libGLESv2.a","libgallium-26.0.8.a","libvulkan_radeon.a"])
    project=work/"project";project.mkdir()
    (project/"CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.20)
project(graphics NONE)
include("@CONFIG@")
get_target_property(libs PS4Kit::Graphics INTERFACE_LINK_LIBRARIES)
get_target_property(opts PS4Kit::Graphics INTERFACE_LINK_OPTIONS)
file(WRITE "@BUILD@/link.txt" "@LIBS@\n@OPTS@")
""".replace("@CONFIG@",str(sdk/"lib/cmake/PS4Kit/PS4KitConfig.cmake"))
        .replace("@BUILD@",chr(36)+"{CMAKE_BINARY_DIR}")
        .replace("@LIBS@",chr(36)+"{libs}").replace("@OPTS@",chr(36)+"{opts}"))
    for mode in ("debug","release"):
        build=work/mode
        args=["cmake","-S",str(project),"-B",str(build),"-DPS4_KIT_MODE="+mode]
        if mode=="release":
            args.append("-DPS4_KIT_GRAPHICS_PROVIDERS="+str(work/"providers"))
        subprocess.run(args,check=True,stdout=subprocess.DEVNULL)
        libs,opts=(build/"link.txt").read_text().splitlines()
        libs=libs.split(";")
        provider=work if mode=="debug" else work/"providers"
        assert libs[0]==str(provider/"ps4-kit-zink-cache-guard/active/debug/lib/zink_screen.o")
        assert libs[-1]==str(provider/f"ps4-kit-orbis-egl-compat/active/{mode}/lib/libps4-kit-egl-compat.a")
        assert libs.index(str(sdk/"lib/libgallium-26.0.8.a"))>0
        assert opts.split(";")==["LINKER:--wrap=sysconf","LINKER:--wrap=vk_icdGetInstanceProcAddr"]
        assert libs.count(libs[0])==libs.count(libs[-1])==1
    # Le contrat pkg-config historique n'est pas modifié dans ce lot.
    pc=(sdk/"lib/pkgconfig/ps4kit-graphics.pc").read_text()
    assert "zink_screen.o" not in pc and "--wrap=sysconf" not in pc
print("PASS: CMake Debug/Release, objet Zink avant Gallium, wrappers EGL, chemin relogeable")
