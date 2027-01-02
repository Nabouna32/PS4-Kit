#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relayer les contrats consommateurs existants, sans inventer une compatibilité."""
from pathlib import Path
import json
import re
import runpy
import subprocess

ROOT=Path(__file__).resolve().parents[1]
FAMILIES={"xiph","libavif-decode","libwebp","libtiff","libtiff-rich","freetype-rich","flatbuffers","flatbuffers-piers","lz4","libarchive-lz4","libvpx","libaom","mpg123","wavpack","soxr","speexdsp","libopusenc","libffi","libtheora","libzip","libsodium","bzip2","liblzma","zstd","ffmpeg-rich","libcurl-8-22","matroska","mbedtls","taglib","libmpq","sqlite","libjpeg-turbo"}


def dependency_pc(roots,inputs):
    result={}
    verified=set(inputs)
    for root in roots:
        for path in sorted(Path(root).glob("lib/pkgconfig/*.pc")):
            if str(path) not in verified or path.resolve()!=path:
                raise ValueError(f"Métadonnée de dépendance non attestée : {path}")
            if path.stem in result and result[path.stem]!=str(path):
                raise ValueError(f"Métadonnée de dépendance ambiguë : {path.stem}")
            result[path.stem]=str(path)
    return result


def curl_receipt_state(api, active, state):
    """The receipt is not a new identity: bind it to the active archives."""
    if (api["identity"](active)!=state.get("identity") or
            api["fingerprint"]("libcurl-8-22",active)!=state.get("artifacts")):
        raise ValueError("Reçu cURL différent du fournisseur actif")
    origin=state["inputs"].get("sdk")
    if not isinstance(origin,str) or not re.fullmatch(r"[a-f0-9]{64}",origin):
        raise ValueError("Identité SDK historique cURL invalide")
    return origin


def curl_consumer(sdk,mode):
    """Validate the existing managed provider, without building any library."""
    provider=sdk.parent/"ps4-kit-libcurl-8-22"
    active=provider/"active"
    receipt=provider/".port-cache.json"
    if (active.resolve()!=active or not active.is_dir() or receipt.resolve()!=receipt or not receipt.is_file()):
        raise ValueError("Reçu du fournisseur cURL actif absent ou redirigé")
    raw=receipt.read_bytes()
    state=json.loads(raw)
    api=runpy.run_path(str(ROOT/"toolchain/port-cache.py"))
    origin=curl_receipt_state(api,active,state)
    archive=sdk.parent.parent/"archives/curl-8.22.0.tar.xz"
    before=dict(state["inputs"])
    # create-fself was an original OELF test tool, not a static library
    # compilation input nor a prerequisite for an application's new link.
    before.pop("fself",None)
    after=api["key"]("libcurl-8-22",sdk,archive,active)
    if not api["compatible_inputs"]("libcurl-8-22",before,after,active,sdk,archive):
        raise ValueError("Entrées réellement différentes : réévaluer le fournisseur cURL")
    roots=after["roots"][mode]
    inspector=runpy.run_path(str(ROOT/"scripts/provider-inventory.py"))
    inputs=set()
    for name,value in roots.items():
        root=Path(value)
        rel="share/"+name+"-artifacts.sha256"
        files=inspector["verified_inventory"](root,{rel:after["dependencies"][mode][name]})
        inputs.update(str(root/f) for f in files)
    pc=dependency_pc(roots.values(),inputs)
    names={"openssl":"OPENSSL","zstd":"ZSTD","brotli":"BROTLI","nghttp2":"NGHTTP2","tls":"IDNA"}
    args=["-DCURL_"+names[name]+"_PREFIX="+path for name,path in roots.items()]
    args.extend(["-DCURL_ZLIB_LIBRARY="+str(sdk/"lib/libz.a"),"-DCURL_ZLIB_INCLUDE="+str(sdk/"include")])
    if receipt.read_bytes()!=raw or curl_receipt_state(api,active,state)!=origin:
        raise ValueError("Fournisseur cURL changé pendant la qualification")
    return {"cmake_args":args,"pkg_config_files":pc,"version":"8.22.0","build_sdk_manifest_sha256":origin}


def libmpq_consumer(sdk, mode, prefix):
    args,pc=[],{}
    inspector=runpy.run_path(str(ROOT/"scripts/provider-inventory.py"))
    manifest=prefix/"share/libmpq-artifacts.sha256"
    fingerprint=inspector["digest"](manifest)
    inspector["verified_inventory"](prefix,{"share/libmpq-artifacts.sha256":fingerprint})
    if (prefix/"share/libmpq-profile").read_text().strip()!=mode:
        raise ValueError("Profil libmpq différent")
    origin=(prefix/"share/sdk-manifest.sha256").read_text().strip()
    sdk_api=runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
    transition=runpy.run_path(str(ROOT/"toolchain/verify-sdk-additive.py"))
    transition["verify_provider_sdk"](sdk,origin,sdk_api["verify"],ROOT/"toolchain/sdk-provider-additions.json",
                                      provider=prefix,package_manifest=fingerprint)
    identities=json.loads((prefix/"share/libmpq-dependencies.json").read_text())
    codec=runpy.run_path(str(ROOT/"toolchain/libzip-codec-providers.py"))
    for dep in ("bzip2","liblzma"):
        data=codec["qualify_independent"](sdk,mode,dep)
        if identities[dep]!=data["manifest_sha256"]:
            raise ValueError("Fermeture libmpq différente : "+dep)
        dep_root=Path(data["prefix"])
        pc.update(dependency_pc((dep_root,),{str(dep_root/"lib/pkgconfig"/(dep+".pc"))}))
        args.append("-DLIBMPQ_"+dep.upper()+"_ROOT="+str(dep_root))
    names=("lib/libz.a","include/zlib.h","include/zconf.h")
    if identities["zlib"]!={name:inspector["digest"](sdk/name) for name in names}:
        raise ValueError("Zlib libmpq différente")
    args.append("-DLIBMPQ_ZLIB_ROOT="+str(sdk))
    version=json.loads((prefix/"share/libmpq.lock.json").read_text())["version"]
    if version!="0.9.2":
        raise ValueError("Version libmpq non attendue")
    return {"cmake_args":args,"pkg_config_files":pc,"version":version,"build_sdk_manifest_sha256":origin}


def data_consumer(sdk, mode, family, prefix):
    """Check the existing SQLite/JPEG contracts; keep historical origin unknown."""
    inspector=runpy.run_path(str(ROOT/"scripts/provider-inventory.py"))
    manifest=f"share/{family}-artifacts.sha256"
    files=inspector["verified_inventory"](prefix,{manifest:inspector["digest"](prefix/manifest)})
    if (prefix/"share"/f"{family}-profile").read_text().strip()!=mode:
        raise ValueError(f"Profil {family} différent")
    recipes=ROOT/"toolchain"
    args=[]
    if family=="sqlite":
        version=re.search(r"project\(ps4kit_sqlite VERSION ([0-9.]+) ",(recipes/"sqlite/CMakeLists.txt").read_text())[1]
        source=re.search(r'<<\'EOF\'\n(# https://www\.sqlite\.org/.*?\n)EOF\n',
                         (recipes/"build-sqlite.sh").read_text(),re.S)[1]
        if (prefix/"share/sqlite-source.sha256").read_text()!=source:
            raise ValueError("Source SQLite différente")
        if ((prefix/"share/sqlite-vfs-contract").read_text().strip()!="orbis-vfs-identity-v1" or
                (prefix/"share/sqlite-3.55.0-orbis-vfs.patch").read_bytes()!=(recipes/"sqlite-3.55.0-orbis-vfs.patch").read_bytes()):
            raise ValueError("Contrat VFS SQLite différent")
        modules={"sqlite3":"sqlite3"}
        required={"include/sqlite3.h","include/sqlite3ext.h","lib/cmake/SQLite3/SQLite3Config.cmake",
                  "lib/cmake/SQLite3/SQLite3ConfigVersion.cmake","lib/cmake/SQLite3/SQLite3Targets.cmake",
                  f"lib/cmake/SQLite3/SQLite3Targets-{mode}.cmake"}
    else:
        lock=recipes/"libjpeg-turbo.lock.json"
        version=json.loads(lock.read_text())["version"]
        if (prefix/"share/libjpeg-turbo.lock.json").read_bytes()!=lock.read_bytes():
            raise ValueError("Source libjpeg-turbo différente")
        contract=re.search(r"'(libjpeg-turbo [^'\r\n]+)' >\"\$prefix/share/libjpeg-turbo-build-contract\"",
                           (recipes/"package-libjpeg-turbo.sh").read_text())[1]
        if (prefix/"share/libjpeg-turbo-build-contract").read_text().strip()!=contract:
            raise ValueError("Contrat libjpeg-turbo différent")
        if (prefix/"lib/cmake/libjpeg-turbo/libjpeg-turboConfig.cmake").read_bytes()!=(recipes/"libjpeg-turboConfig.cmake").read_bytes():
            raise ValueError("Configuration libjpeg-turbo différente")
        zlib=subprocess.check_output(["bash",str(recipes/"check-zlib-provider.sh"),mode,str(sdk)])
        if zlib!=(prefix/"share/libjpeg-turbo-zlib.identity").read_bytes():
            raise ValueError("Zlib libjpeg-turbo différente")
        args=["-DLIBJPEG_TURBO_ZLIB_LIBRARY="+str(sdk/"lib/libz.a"),
              "-DLIBJPEG_TURBO_ZLIB_HEADER_DIR="+str(sdk/"include")]
        modules={"libjpeg":"jpeg","libturbojpeg":"turbojpeg"}
        required={"include/jpeglib.h","include/turbojpeg.h",
                  "lib/cmake/libjpeg-turbo/libjpeg-turboConfig.cmake","lib/cmake/libjpeg-turbo/libjpeg-turboConfigVersion.cmake"}
    for module,archive in modules.items():
        required.update({f"lib/lib{archive}.a",f"lib/pkgconfig/{module}.pc"})
    if not required.issubset(files):
        raise ValueError(f"Fermeture {family} incomplète")
    for module in modules:
        pc=(prefix/"lib/pkgconfig"/f"{module}.pc").read_text()
        if re.findall(r"(?m)^Version:\s*(\S+)\s*$",pc)!=[version]:
            raise ValueError(f"Version {module} différente")
    return {"cmake_args":args,"version":version}


def qualify(sdk,family,mode):
    if family not in FAMILIES or mode not in ("debug","release"):
        raise ValueError("Famille/profil de qualification non reconnu")
    sdk=sdk.absolute()
    prefix=sdk.parent/("ps4-kit-"+family)/"active"/mode
    args=[]
    pc={}
    config_selection=None
    version=None
    origin=None
    if family=="xiph":
        api=runpy.run_path(str(ROOT/"toolchain/verify-xiph-provider.py"))
        api["qualify"](prefix,mode,sdk)
        args=["-DXIPH_OGG_ROOT="+str(prefix/"ogg"),"-DXIPH_OPUS_ROOT="+str(prefix/"opus")]
    elif family=="libwebp":
        api=runpy.run_path(str(ROOT/"toolchain/image-webp-provider.py"))
        api["resolve"](sdk,mode)
    elif family=="libavif-decode":
        api=runpy.run_path(str(ROOT/"toolchain/image-avif-provider.py"))
        data=api["resolve"](sdk,mode)
        args=["-DAVIF_FEATURE_PROFILE=decode","-DAVIF_DAV1D_ROOT="+data["dav1d"]]
        pc=dependency_pc((data["dav1d"],),data["inputs"])
    elif family=="libtheora":
        api=runpy.run_path(str(ROOT/"toolchain/theora-active-provider.py"))
        data=api["resolve"](sdk,mode)
        ogg=Path(data["ogg"])
        args=["-DTHEORA_OGG_ROOT="+str(ogg)]
        pc=dependency_pc((ogg,),{str(ogg/"lib/pkgconfig/ogg.pc")})
    elif family=="libzip":
        api=runpy.run_path(str(ROOT/"toolchain/libzip-active-provider.py"))
        data=api["resolve"](sdk,mode)
        args=["-DLIBZIP_ZLIB_ROOT="+data["zlib"]]
        args.extend("-DLIBZIP_"+name.upper()+"_ROOT="+root for name,root in data["roots"].items())
        pc=dependency_pc(data["roots"].values(),data["inputs"])
    elif family=="ffmpeg-rich":
        api=runpy.run_path(str(ROOT/"toolchain/ffmpeg-rich-active-provider.py"))
        data=api["resolve"](sdk,mode)
        args=data["cmake_args"]
        version=data["version"]
        pc=dependency_pc((value for name,value in data["roots"].items() if name!="zlib"),data["inputs"])
    elif family=="libcurl-8-22":
        data=curl_consumer(sdk,mode)
        args=data["cmake_args"]
        pc=data["pkg_config_files"]
        version=data["version"]
        origin=data["build_sdk_manifest_sha256"]
    elif family in ("bzip2","liblzma","zstd"):
        api=runpy.run_path(str(ROOT/"toolchain/libzip-codec-providers.py"))
        api["qualify_independent"](sdk,mode,family)
    elif family=="libmpq":
        data=libmpq_consumer(sdk,mode,prefix)
        args=data["cmake_args"]
        pc=data["pkg_config_files"]
        version=data["version"]
        origin=data["build_sdk_manifest_sha256"]
    elif family in ("sqlite","libjpeg-turbo"):
        data=data_consumer(sdk,mode,family,prefix)
        args=data["cmake_args"]
        version=data["version"]
    elif family=="taglib":
        # Vérifier les dépendances réellement utilisées ; l'identité de
        # construction absente de l'ancien paquet reste absente.
        api=runpy.run_path(str(ROOT/"scripts/provider-inventory.py"))
        manifest=prefix/"share/taglib-artifacts.sha256"
        fingerprint=api["digest"](manifest)
        api["verified_inventory"](prefix,{"share/taglib-artifacts.sha256":fingerprint})
        if (prefix/"share/taglib-profile").read_text().strip()!=mode:
            raise ValueError("Profil TagLib différent")
        utf=sdk.parent/"ps4-kit-utfcpp/active/common"
        utf_manifest=utf/"share/utfcpp-artifacts.sha256"
        utf_sha=api["digest"](utf_manifest)
        api["verified_inventory"](utf.parent,{"common/share/utfcpp-artifacts.sha256":utf_sha})
        if (utf/"share/utfcpp-profile").read_text().strip()!="header-only" or (prefix/"share/taglib-utfcpp-manifest.sha256").read_text().strip()!=utf_sha:
            raise ValueError("UtfCpp TagLib différent")
        zlib=subprocess.check_output(["bash",str(ROOT/"toolchain/check-zlib-provider.sh"),mode,str(sdk)])
        if zlib!=(prefix/"share/taglib-zlib.identity").read_bytes():
            raise ValueError("Zlib TagLib différente")
        args=["-DTAGLIB_ZLIB_ROOT="+str(sdk),"-DTAGLIB_UTFCPP_ROOT="+str(utf)]
        version=json.loads((prefix/"share/taglib.lock.json").read_text())["version"]
        if version!="2.3.2": raise ValueError("Version TagLib non attendue")
    elif family in ("matroska", "mbedtls"):
        api=runpy.run_path(str(ROOT/"toolchain/media-tls-active-provider.py"))
        data=api["resolve"](sdk,family,mode)
        args=data["cmake_args"]
        pc=data["pkg_config_files"]
        version=data["version"]
    elif family=="libsodium":
        api=runpy.run_path(str(ROOT/"toolchain/libsodium-active-provider.py"))
        api["resolve"](sdk,mode)
    elif family=="libffi":
        api=runpy.run_path(str(ROOT/"toolchain/libffi-active-provider.py"))
        api["resolve"](sdk,mode)
    elif family=="libopusenc":
        api=runpy.run_path(str(ROOT/"toolchain/codec-active-provider.py"))
        data=api["resolve"](sdk,family,mode)
        opus=Path(data["opus_root"])
        args=["-DOPUSENC_OPUS_ROOT="+str(opus)]
        # Le résolveur atteste l'inventaire Xiph intégral avant tout export.
        pc=dependency_pc((opus,),{str(opus/"lib/pkgconfig/opus.pc")})
    elif family in ("libvpx","libaom","mpg123","wavpack","soxr","speexdsp"):
        api=runpy.run_path(str(ROOT/"toolchain/codec-active-provider.py"))
        api["resolve"](sdk,family,mode)
    elif family=="libarchive-lz4":
        api=runpy.run_path(str(ROOT/"toolchain/libarchive-lz4-active-provider.py"))
        data=api["resolve"](sdk,mode)
        args=["-DLIBARCHIVE_ZLIB_ROOT="+str(sdk)]
        args.extend("-DLIBARCHIVE_"+name.upper()+"_ROOT="+root for name,root in data["roots"].items())
        pc=dependency_pc(data["roots"].values(),data["inputs"])
    elif family=="lz4":
        api=runpy.run_path(str(ROOT/"toolchain/lz4-active-provider.py"))
        api["resolve"](sdk,mode)
    elif family in ("flatbuffers","flatbuffers-piers"):
        api=runpy.run_path(str(ROOT/"toolchain/flatbuffers-active-provider.py"))
        data=api["resolve"](sdk,family,mode)
        args=["-DFLATBUFFERS_HOST_ROOT="+data["host_root"],
              "-DFLATBUFFERS_HOST_MANIFEST_SHA256="+data["host_manifest"]]
    elif family=="freetype-rich":
        api=runpy.run_path(str(ROOT/"toolchain/ttf-active-provider.py"))
        data=api["resolve"](sdk,mode)
        roots=data["roots"]
        args=["-DFREETYPE_FEATURE_PROFILE=rich-final","-DFREETYPE_ZLIB_ROOT="+str(sdk)]
        names={"harfbuzz":"HARFBUZZ","bzip2":"BZIP2","libpng":"PNG","brotli":"BROTLI"}
        args.extend("-DFREETYPE_"+names[name]+"_ROOT="+roots[name] for name in names)
        pc=dependency_pc((roots[name] for name in ("bzip2","libpng","brotli")),data["inputs"])
        final=Path(roots["freetype"])
        configs=[str(final/"lib/cmake/freetype/freetype-config.cmake"),
                 str(final/"lib/cmake/harfbuzz/harfbuzz-config.cmake")]
        if not set(configs).issubset(data["inputs"]):
            raise ValueError("Configurations finales de la paire de polices non attestées")
        # La configuration dans le paquet HB est réservée au bootstrap.
        # Seul le paquet FT final exporte le CONFIG HarfBuzz consommateur.
        config_selection={"freetype":configs,"harfbuzz":[]}
    else:
        api=runpy.run_path(str(ROOT/"toolchain/image-tiff-provider.py"))
        rich=family=="libtiff-rich"
        data=api["resolve"](sdk,mode,rich=rich)
        names={"xz":"XZ","zstd":"ZSTD","libjpeg-turbo":"JPEG","libwebp":"WEBP"}
        if rich:
            names.update({"lerc":"LERC","libdeflate":"LIBDEFLATE"})
        args=["-DTIFF_FEATURE_PROFILE="+("rich" if rich else "core"),"-DTIFF_ZLIB_ROOT="+str(sdk)]
        args.extend("-DTIFF_"+names[name]+"_ROOT="+data["roots"][name] for name in names)
        pc=dependency_pc(data["roots"].values(),data["inputs"])
    result={"state":"qualified","cmake_args":args,"pkg_config_files":pc}
    if version is not None:
        result["version"]=version
    if config_selection is not None:
        result["cmake_config_selection"]=config_selection
    if origin is not None:
        result["build_sdk_manifest_sha256"]=origin
    return result
