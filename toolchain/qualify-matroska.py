#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Qualify the official static EBML/Matroska pair with the active UtfCpp provider."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import runpy
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
LOCK_PATH = ROOT / "toolchain/matroska.lock.json"
LOCK = json.loads(LOCK_PATH.read_text())


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def run(*args, **kwargs):
    return subprocess.run([str(x) for x in args], check=True, **kwargs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archives", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    sdk, archives, output = (p.absolute() for p in (args.sdk, args.archives, args.output))
    require(sdk.is_dir() and archives.is_dir() and output.parent.is_dir() and
            not output.exists() and not output.is_symlink() and
            all(p.resolve() == p for p in (sdk, archives, output)) and
            not output.is_relative_to(sdk), "Chemins réels et sortie neuve hors SDK requis")
    sdksha=digest(sdk/"sdk-manifest.json")
    verify_sdk=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))["verify"]
    verify_sdk(sdk,expect_manifest_sha256=sdksha)
    utf = sdk.parent/"ps4-kit-utfcpp/active/common"
    utf_manifest = utf/"share/utfcpp-artifacts.sha256"
    require(utf.resolve()==utf and utf_manifest.is_file() and not utf_manifest.is_symlink(),
            "UtfCpp actif absent ou redirigé")
    utfsha=digest(utf_manifest)
    inventory=runpy.run_path(str(ROOT/"scripts/promote-provider.py"))["verified_inventory"]
    inputs=inventory(utf,{"share/utfcpp-artifacts.sha256":utfsha})
    require({"share/utf8cpp/cmake/utf8cppConfig.cmake","lib/pkgconfig/utf8cpp.pc","share/utfcpp-profile"}<=inputs.keys()
            and (utf/"share/utfcpp-profile").read_text().strip()=="header-only","Fermeture UtfCpp incomplète")
    llvm_version=(sdk/"llvm-version.txt").read_text().strip()
    llvm=sdk.parent/f"llvm-{llvm_version}/bin"
    env=dict(os.environ,PATH=str(llvm)+":/usr/bin:/bin",LC_ALL="C")
    for key in ("CC","CXX","CFLAGS","CXXFLAGS","CPPFLAGS","LDFLAGS","LIBS",
                "PKG_CONFIG_PATH","PKG_CONFIG_LIBDIR","PKG_CONFIG_SYSROOT_DIR","CPATH",
                "C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","PS4_KIT_MODE"):
        env.pop(key,None)
    with tempfile.TemporaryDirectory(prefix="matroska-qualification-",dir=output.parent) as temp:
        work=Path(temp)
        candidate=work/"candidate";candidate.mkdir()
        sources={}
        for name,meta in LOCK["sources"].items():
            folder=f"{name}-{meta['version']}"
            archive=archives/f"{folder}.tar.xz"
            require(archive.resolve()==archive and digest(archive)==meta["sha256"],"Archive différente : "+name)
            with tarfile.open(archive) as tar:
                members=tar.getmembers()
                require(all(Path(m.name).parts and Path(m.name).parts[0]==folder and
                            ".." not in Path(m.name).parts and (m.isfile() or m.isdir()) for m in members),
                        "Archive non canonique : "+name)
                tar.extractall(work,filter="data")
            src=work/folder
            require(digest(src/"LICENSE.LGPL")==meta["license_sha256"],"Licence différente : "+name)
            sources[name]=src
        test=work/"consumer";test.mkdir()
        shutil.copyfile(ROOT/"toolchain/test-matroska.cpp",test/"main.cpp")
        (test/"CMakeLists.txt").write_text("""
cmake_minimum_required(VERSION 3.16)
project(kit_matroska_consumer LANGUAGES CXX)
find_package(utf8cpp CONFIG REQUIRED)
find_package(Matroska CONFIG REQUIRED)
add_executable(witness main.cpp)
target_compile_features(witness PRIVATE cxx_std_14)
target_link_libraries(witness PRIVATE Matroska::matroska)
""")
        for mode in ("host","debug","release"):
            prefix=candidate/mode
            mode_env=dict(env)
            if mode=="host":
                options=[f"-DCMAKE_C_COMPILER={llvm}/clang",f"-DCMAKE_CXX_COMPILER={llvm}/clang++"]
            else:
                mode_env["PS4_KIT_MODE"]=mode
                options=[f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/ps4-kit.cmake"]
            common=["-G","Ninja",*options,
                    f"-DCMAKE_BUILD_TYPE={'Release' if mode=='host' else mode.capitalize()}",
                    "-DBUILD_SHARED_LIBS=OFF","-DCMAKE_POSITION_INDEPENDENT_CODE=ON",
                    "-DCMAKE_INSTALL_LIBDIR=lib","-DCMAKE_INSTALL_INCLUDEDIR=include",
                    "-DFETCHCONTENT_FULLY_DISCONNECTED=ON","-DCMAKE_FIND_PACKAGE_PREFER_CONFIG=ON",
                    f"-Dutf8cpp_DIR:PATH={utf}/share/utf8cpp/cmake", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"]
            for name in ("libebml","libmatroska"):
                build=work/(mode+"-"+name)
                flags=[f"-DCMAKE_INSTALL_PREFIX={prefix}"]
                if name=="libmatroska":
                    flags.extend([f"-DEBML_DIR={prefix}/lib/cmake/EBML","-DBUILD_EXAMPLES=OFF"])
                run("cmake","-S",sources[name],"-B",build,*common,*flags,env=mode_env)
                if name=="libebml":
                    cache=(build/"CMakeCache.txt").read_text()
                    actual = [line.split("=", 1)[1] for line in cache.splitlines()
                              if line.startswith("utf8cpp_DIR:")]
                    commands = (build/"compile_commands.json").read_text()
                    require(actual == [str(utf/"share/utf8cpp/cmake")] and
                            str(utf/"include/utf8cpp") in commands,
                            "UtfCpp concurrent ou téléchargement implicite : " + str(actual))
                run("cmake","--build",build,"--parallel","4",env=mode_env)
                run("cmake","--install",build,env=mode_env)
                if name=="libebml":
                    # The installed static target has LINK_ONLY:utf8cpp::utf8cpp,
                    # but 1.4.7 does not declare the dependency in its Config.
                    config=prefix/"lib/cmake/EBML/EBMLConfig.cmake"
                    content=config.read_text()
                    marker="include(${CMAKE_CURRENT_LIST_DIR}/EBMLTargets.cmake)"
                    require(content.count(marker)==1,"Contrat CMake EBML changé")
                    config.write_text(content.replace(marker,
                        "include(CMakeFindDependencyMacro)\nfind_dependency(utf8cpp CONFIG REQUIRED)\n"+marker,1))
                notice=prefix/"share/licenses"/name
                notice.mkdir(parents=True)
                shutil.copyfile(sources[name]/"LICENSE.LGPL",notice/"LICENSE.LGPL")
            for name in ("libebml","libmatroska"):
                pc=prefix/"lib/pkgconfig"/(name+".pc")
                lines=pc.read_text().splitlines()
                require(sum(l.startswith("prefix=") for l in lines)==1,"pkg-config invalide")
                pc.write_text("\n".join("prefix=${pcfiledir}/../.." if l.startswith("prefix=")
                    else l+" -DMATROSKA_STATIC_DEFINE" if name=="libmatroska" and l.startswith("Cflags:")
                    else l for l in lines)+"\n")
            shutil.copytree(utf/"share/licenses/utfcpp",prefix/"share/licenses/utfcpp")
            shutil.copyfile(LOCK_PATH,prefix/"share/matroska.lock.json")
            (prefix/"share/matroska-profile").write_text(mode+"\n")
            (prefix/"share/sdk-manifest.sha256").write_text(sdksha+"\n")
            (prefix/"share/utfcpp-manifest.sha256").write_text(utfsha+"\n")
            require(not any(f.is_symlink() or ".so" in f.name for f in prefix.rglob("*")), "Paquet non statique")
            for f in [*(prefix/"lib/pkgconfig").glob("*.pc"),*(prefix/"lib/cmake").rglob("*.cmake")]:
                require(str(work) not in f.read_text(),"Métadonnée non relocalisable : "+f.name)
            env_pc=dict(mode_env,PKG_CONFIG_LIBDIR=str(prefix/"lib/pkgconfig"))
            flags=subprocess.check_output(["pkg-config","--static","--libs","libmatroska"],env=env_pc,text=True).split()
            require("-lmatroska" in flags and "-lebml" in flags and
                    all(Path(x[2:]).resolve()==prefix/"lib" for x in flags if x.startswith("-L")),
                    "Fermeture pkg-config incomplète")
            # Consume only the relocated installed pair plus the exact UtfCpp header provider.
            consumer=work/(mode+"-consumer")
            run("cmake","-S",test,"-B",consumer,*common,
                f"-DEBML_DIR={prefix}/lib/cmake/EBML",
                f"-DMatroska_DIR={prefix}/lib/cmake/Matroska",env=mode_env)
            run("cmake","--build",consumer,"--parallel","4",env=mode_env)
            flags_all=subprocess.check_output(["pkg-config","--cflags","--libs","--static","libmatroska"],env=env_pc,text=True).split()
            pc_binary=work/(mode+"-pc-witness")
            compiler=llvm/"clang++" if mode=="host" else sdk/"bin/ps4-kit-c++"
            run(compiler,"-std=c++14",test/"main.cpp",*flags_all,"-o",pc_binary,env=mode_env)
            if mode=="host":
                run(consumer/"witness")
                run(pc_binary)
            else:
                dyn=subprocess.check_output([llvm/"llvm-readelf","-d",consumer/"witness"],text=True)
                require("libebml.so" not in dyn and "libmatroska.so" not in dyn,"Archive hôte dynamique")
            files=sorted(f for f in prefix.rglob("*") if f.is_file())
            manifest=prefix/"share/matroska-artifacts.sha256"
            manifest.write_text("".join(f"{digest(f)}  {f.relative_to(prefix).as_posix()}\n" for f in files))
            run("sha256sum","-c","--quiet",manifest,cwd=prefix)
            print("PASS",mode,len(files),digest(manifest),flush=True)
        verify_sdk(sdk,expect_manifest_sha256=sdksha)
        inventory(utf,{"share/utfcpp-artifacts.sha256":utfsha})
        require(not output.exists() and not output.is_symlink(),"Sortie apparue pendant le build")
        candidate.rename(output)
    print("Candidat Matroska H/D/R qualifié hors SDK : ",output,flush=True)


if __name__=="__main__":
    main()
