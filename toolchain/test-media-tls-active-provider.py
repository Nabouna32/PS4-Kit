#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Consumer closure fixtures: no installed SDK or network required."""
import hashlib
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

API = runpy.run_path(str(Path(__file__).with_name("media-tls-active-provider.py")))
resolve = API["resolve"]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(data)


def seal(prefix, name):
    manifest = prefix / "share" / (name+"-artifacts.sha256")
    files = sorted(p for p in prefix.rglob("*") if p.is_file() and p != manifest)
    write(manifest, "".join(f"{sha(p)}  {p.relative_to(prefix).as_posix()}\n" for p in files))
    return sha(manifest)


class ClosureTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.repo = self.root / "repo"
        self.sdk = self.root / "ps4-kit"
        write(self.sdk/"sdk-manifest.json", "{}")
        self.identity = sha(self.sdk/"sdk-manifest.json")
        def verify_sdk(sdk, digest, *unused, **kwargs):
            if sha(sdk/"sdk-manifest.json") != digest:
                raise ValueError("SDK fixture divergent")
        recorded=API["ADDITIVE"]["verify_recorded_provider_sdk"]
        def fixture_verify(sdk, **kwargs):
            if sha(sdk/"sdk-manifest.json")!=self.identity:
                raise ValueError("SDK fixture divergent")
        self.enterContext(patch.dict(recorded.__globals__,verify_provider_sdk=verify_sdk))
        self.enterContext(patch.dict(resolve.__globals__, ROOT=self.repo,
                                      SDK={"verify":fixture_verify},
                                      ADDITIVE={"verify_recorded_provider_sdk": recorded}))

    def prefix(self, family, mode):
        return self.root / ("ps4-kit-"+family) / "active" / mode

    def seal_profile(self, family, mode, label, record):
        source = self.repo / "toolchain" / (label+".lock.json")
        text = json.dumps(record)
        write(source,text)
        p = self.prefix(family, mode)
        write(p / "share" / (label+".lock.json"),text)
        write(p / "share" / (family+"-profile"),mode+"\n")
        write(p / "share/sdk-manifest.sha256",self.identity+"\n")
        digest=seal(p,family)
        proof={"schema_version":1,"version":record["version"],"source_lock_sha256":sha(source),
               "profiles":{key:digest for key in ("host","debug","release")}}
        write(self.repo/"toolchain"/(label+"-active.lock.json"),json.dumps(proof))
        return p

    def matroska(self):
        mode="debug"; p=self.prefix("matroska",mode)
        for name in ("lib/libebml.a","lib/libmatroska.a","lib/pkgconfig/libebml.pc",
                     "lib/pkgconfig/libmatroska.pc","lib/cmake/EBML/EBMLConfig.cmake",
                     "lib/cmake/Matroska/MatroskaConfig.cmake"):
            write(p/name,"fixture")
        sources={}
        for name in ("libebml","libmatroska"):
            license=p/"share/licenses"/name/"LICENSE.LGPL"
            write(license,"fixture license")
            sources[name]={"license_sha256":sha(license)}
        utf=self.prefix("utfcpp","common")
        write(utf/"share/utf8cpp/cmake/utf8cppConfig.cmake","fixture")
        write(utf/"lib/pkgconfig/utf8cpp.pc","fixture")
        write(utf/"share/utfcpp-profile","header-only\n")
        write(utf/"include/utf8.h","fixture")
        digest=seal(utf,"utfcpp")
        record={"version":"1.7.2","sdk_manifest_sha256":self.identity,
                "utfcpp_manifest_sha256":digest,"sources":sources}
        self.seal_profile("matroska",mode,"matroska",record)
        return p,utf

    def mbedtls(self, mode="debug"):
        p=self.prefix("mbedtls",mode)
        for name in ("lib/libmbedtls.a","lib/libmbedx509.a","lib/libmbedcrypto.a",
                     "lib/libtfpsacrypto.a","lib/pkgconfig/mbedcrypto.pc","lib/pkgconfig/mbedx509.pc",
                     "lib/pkgconfig/tfpsacrypto.pc","lib/cmake/MbedTLS/MbedTLSConfig.cmake",
                     "lib/cmake/TF-PSA-Crypto/TF-PSA-CryptoConfig.cmake"):
            write(p/name,"fixture")
        write(p/"lib/pkgconfig/mbedtls.pc","Libs.private: -lSceNet\n" if mode!="host" else "fixture")
        write(p/"include/psa/crypto_config.h",
              "#define MBEDTLS_PSA_DRIVER_GET_ENTROPY\n" if mode!="host" else "#define MBEDTLS_PSA_BUILTIN_GET_ENTROPY\n")
        licenses={}
        for name in ("LICENSE","tf-psa-crypto/LICENSE"):
            path=p/"share/licenses/mbedtls"/name
            write(path,"fixture license")
            licenses[name]=sha(path)
        record={"version":"4.3.0","sdk_manifest_sha256":self.identity,"license_sha256":licenses}
        return self.seal_profile("mbedtls",mode,"mbedtls-4.3",record),record

    def test_current_mbedtls_origin_is_inventoried(self):
        p,record=self.mbedtls()
        record["sdk_manifest_sha256"]="a"*64  # old source lock
        self.seal_profile("mbedtls","debug","mbedtls-4.3",record)
        self.assertEqual(resolve(self.sdk,"mbedtls","debug")["version"],"4.3.0")
        write(p/"share/sdk-manifest.sha256","b"*64+"\n")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"mbedtls","debug")

    def test_current_matroska_header_origin(self):
        p,utf=self.matroska()
        record=json.loads((self.repo/"toolchain/matroska.lock.json").read_text())
        record["sdk_manifest_sha256"]="a"*64
        record["utfcpp_manifest_sha256"]="b"*64
        write(p/"share/utfcpp-manifest.sha256",sha(utf/"share/utfcpp-artifacts.sha256")+"\n")
        self.seal_profile("matroska","debug","matroska",record)
        self.assertEqual(resolve(self.sdk,"matroska","debug")["version"],"1.7.2")
        write(utf/"include/utf8.h","modified")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"matroska","debug")

    def test_matroska_transitive_contract(self):
        _,utf=self.matroska()
        result=resolve(self.sdk,"matroska","debug")
        self.assertEqual(result["cmake_args"],["-Dutf8cpp_DIR="+str(utf/"share/utf8cpp/cmake")])
        self.assertEqual(result["pkg_config_files"],{"utf8cpp":str(utf/"lib/pkgconfig/utf8cpp.pc")})
        write(utf/"include/utf8.h","unqualified replacement")
        with self.assertRaises(ValueError):
            resolve(self.sdk,"matroska","debug")

    def test_mbedtls_strict_profile_and_alias(self):
        p,record=self.mbedtls()
        self.assertEqual(resolve(self.sdk,"mbedtls","debug")["version"],"4.3.0")
        write(p/"include/psa/crypto_config.h","#define MBEDTLS_PSA_BUILTIN_GET_ENTROPY\n")
        self.seal_profile("mbedtls","debug","mbedtls-4.3",record)
        with self.assertRaisesRegex(ValueError,"entropie"):
            resolve(self.sdk,"mbedtls","debug")

    def test_mbedtls_host_and_sdk_drift(self):
        self.mbedtls("host")
        self.assertEqual(resolve(self.sdk,"mbedtls","host")["version"],"4.3.0")
        write(self.sdk/"sdk-manifest.json","divergent")
        with self.assertRaisesRegex(ValueError,"SDK fixture"):
            resolve(self.sdk,"mbedtls","host")

    def test_mbedtls_rejects_resealed_alias_mismatch(self):
        p,record=self.mbedtls()
        write(p/"lib/libmbedcrypto.a","wrong")
        self.seal_profile("mbedtls","debug","mbedtls-4.3",record)
        with self.assertRaisesRegex(ValueError,"Alias"):
            resolve(self.sdk,"mbedtls","debug")


if __name__=="__main__":
    unittest.main()
