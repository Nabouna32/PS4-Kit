#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les fournisseurs intacts avec le SDK aux limites wchar corrigées."""
import json
from pathlib import Path
import subprocess
import sys

toolchain = Path(__file__).resolve().parent
if len(sys.argv) not in (5,6) or (len(sys.argv)==6 and sys.argv[5] != "--archives-only"):
    raise SystemExit("Usage: test-wchar-sdk-compatibility.py OLD_SDK NEW_SDK PACKAGES_ROOT CREATE_FSELF [--archives-only]")
old, sdk, root, fself = (Path(arg).resolve(strict=True) for arg in sys.argv[1:5])
subprocess.run([sys.executable, "-B", str(toolchain / "verify-wchar-sdk-compatibility.py"),
                str(old), str(sdk), str(root)], check=True)
lock = json.loads((toolchain / "wchar-sdk-compatibility.json").read_text())
def prefix(package, profile, subprefix=None):
    matches = [root / path for path in lock["packages"]
               if Path(path).parts[0] == "ps4-kit-" + package
               and (profile is None or profile in Path(path).parts)
               and (subprefix is None or subprefix in Path(path).parts[3:])
               and Path(path).parent.name == "share"]
    if len(matches) != 1:
        raise SystemExit(f"Préfixe ambigu ou absent : {package} {profile} {subprefix}")
    return matches[0].parent.parent

def test(name, *args):
    print(f"Relier {mode}: {name}", flush=True)
    subprocess.run(["bash", str(toolchain / ("test-" + name + ".sh")),
                    mode, str(sdk), *(str(arg) for arg in args)], check=True)

for mode in ("debug", "release"):
    def p(package, subprefix=None):
        return prefix(package, mode, subprefix)

    test("lz4", p("lz4"), fself)
    archive_deps = (sdk, p("bzip2"), p("liblzma"), p("zstd"), p("expat"), p("openssl"))
    test("libarchive", p("libarchive"), fself, *archive_deps)
    test("libarchive", p("libarchive-lz4"), fself, *archive_deps, p("lz4"))
    if len(sys.argv) == 6:
        continue

    for name in ("bzip2", "expat", "sqlite", "openssl", "brotli", "nghttp2",
                 "zstd", "libxml2", "dav1d", "libpng", "fribidi", "libunibreak",
                 "pugixml", "libudfread", "liblzma", "libdvdread", "libplist"):
        test(name, p(name), fself)
    test("tls-prefix", p("tls"), fself)
    test("microhttpd", p("microhttpd"), p("tls"), fself)
    test("libxslt", p("libxslt"), p("libxml2"), fself)
    test("libsmb2", p("libsmb2"), p("openssl"), fself)
    test("librtmp", p("librtmp"), p("openssl"), fself)
    test("libdvdnav", p("libdvdnav"), p("libdvdread"), fself)
    utfcpp = prefix("utfcpp", None)
    test("utfcpp", utfcpp, fself)
    test("taglib", p("taglib"), utfcpp, sdk, fself)
    test("exiv2", p("exiv2"), p("brotli"), sdk, fself)
    ft, hb = (p("freetype-rich", part) for part in ("freetype", "harfbuzz"))
    fc, bz, png, br, ep = (p(name) for name in ("fontconfig-rich", "bzip2", "libpng", "brotli", "expat"))
    test("freetype-pair", ft, hb, sdk, bz, png, br, fself)
    test("fontconfig", fc, ft, ep, fself, hb, sdk, bz, png, br)
    test("libass", p("libass"), fself, ft, ep, hb, sdk, bz, png, br, fc, p("fribidi"), p("libunibreak"))
    test("libbluray", p("libbluray-rich"), p("libudfread"), ft, fc, ep, p("libxml2"), fself, hb, bz, png, br)
print("Archives intactes : reliaisons Debug et Release PASS" if len(sys.argv) == 6
      else "Fournisseurs intacts : reliaisons Debug et Release PASS")
