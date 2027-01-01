#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Attester les fournisseurs média facultatifs reliés avec le SDK courant."""
import argparse
import json
from pathlib import Path
import runpy

ROOT = Path(__file__).resolve().parents[1]
P = runpy.run_path(str(ROOT/"scripts/promote-provider.py"))
SDK = runpy.run_path(str(ROOT/"toolchain/verify-orbis-sdk.py"))
ADDITIVE=runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))
SPECS = {
    "libvpx": ("libvpx","vpx", "lib/cmake/vpx/vpx-config.cmake", "include/vpx/vpx_codec.h","libvpx.a"),
    "libaom": ("aom","aom", "lib/cmake/AOM/AOMConfig.cmake", "include/aom/aom_codec.h","libaom.a"),
    "mpg123": ("mpg123","libmpg123","lib/cmake/MPG123/MPG123Config.cmake","include/mpg123.h","libmpg123.a"),
    "libopusenc": ("libopusenc","libopusenc","lib/cmake/OpusEnc/OpusEncConfig.cmake","include/opus/opusenc.h","libopusenc.a"),
    "soxr": ("soxr","soxr","lib/cmake/soxr/soxr-config.cmake","include/soxr.h","libsoxr.a"),
    "speexdsp": ("speexdsp","speexdsp","lib/cmake/SpeexDSP/SpeexDSPConfig.cmake","include/speex/speex_resampler.h","libspeexdsp.a"),
    "wavpack": ("wavpack","wavpack","lib/cmake/WavPack/WavPackConfig.cmake","include/wavpack/wavpack.h","libwavpack.a"),
}


def resolve(sdk,family,mode,prefix=None):
    if (family not in SPECS or mode not in ("host","debug","release")
            or not sdk.is_absolute() or sdk.resolve()!=sdk):
        raise ValueError("Famille, profil ou SDK codec invalide")
    proof=json.loads((ROOT/"toolchain/codec-active-providers.json").read_text())
    record=proof["families"][family]
    lock=ROOT/"toolchain"/(family+".lock.json")
    if (proof["schema_version"]!=1 or P["digest"](lock)!=record["source_lock_sha256"]
            or json.loads(lock.read_text())["version"]!=record["version"]):
        raise ValueError("Source codec différente")
    ADDITIVE["verify_provider_sdk"](sdk, proof["consumer_sdk_manifest_sha256"], SDK["verify"],
        ROOT/"toolchain/sdk-provider-additions.json",
        provider=prefix or sdk.parent/("ps4-kit-"+family)/"active"/mode, package_manifest=record["profiles"][mode])
    family_root=sdk.parent/("ps4-kit-"+family)
    active=family_root/"active"/mode
    # Avant promotion, les témoins peuvent explicitement utiliser le paquet
    # historique attesté. En consommation normale, seul active est sélectionné.
    if prefix is None:
        prefix=active
    elif prefix not in (active,family_root/record["source_revision"]/mode):
        raise ValueError("Préfixe codec étranger")
    stem,pc,cmake,header,archive=SPECS[family]
    manifest="share/"+stem+"-artifacts.sha256"
    files=P["verified_inventory"](prefix,{manifest:record["profiles"][mode]})
    required={cmake,header,"lib/"+archive,"lib/pkgconfig/"+pc+".pc",
              "share/"+stem+"-profile","share/"+family+".lock.json"}
    if (not required<=files.keys() or files["share/"+family+".lock.json"]!=record["source_lock_sha256"]
            or (prefix/"share"/(stem+"-profile")).read_text().strip()!=mode):
        raise ValueError("Paquet codec incomplet ou profil différent")
    with (prefix/"lib"/archive).open("rb") as stream:
        if stream.read(8)!=b"!<arch>\n":
            raise ValueError("Archive codec invalide")
    result={"version":record["version"],"prefix":str(prefix)}
    if family=="libopusenc":
        xiph=sdk.parent/"ps4-kit-xiph"/"active"/mode
        api=runpy.run_path(str(ROOT/"toolchain/verify-xiph-provider.py"))
        api["qualify"](xiph,mode,sdk)
        opus=xiph/"opus"
        identity=P["digest"](opus/"share/opus-artifacts.sha256")
        if ("share/libopusenc-opus.identity" not in files
                or (prefix/"share/libopusenc-opus.identity").read_text().strip()!=identity
                or json.loads(lock.read_text())["opus_manifest_sha256"][mode]!=identity):
            raise ValueError("Fermeture Opus de libopusenc différente")
        result["opus_root"]=str(opus)
    return result


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk",type=Path)
    parser.add_argument("family",choices=SPECS)
    parser.add_argument("mode",choices=("host","debug","release"))
    parser.add_argument("prefix",type=Path)
    args=parser.parse_args()
    print(json.dumps(resolve(args.sdk,args.family,args.mode,args.prefix)))
