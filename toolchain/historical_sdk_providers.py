# SPDX-License-Identifier: MIT
"""Matrice commune des témoins historiques ; les appelants vérifient leur verrou SDK."""
from pathlib import Path
import subprocess
from historical_provider_layout import resolve_manifest

toolchain = Path(__file__).resolve().parent

def run(root, sdk, fself, packages, modes, archives_only=False, cdio_image=None):
    def prefix(package, profile, subprefix=None):
        matches = [path for path in packages
                   if Path(path).parts[0] == "ps4-kit-" + package
                   and (profile is None or profile in Path(path).parts)
                   and (subprefix is None or subprefix in Path(path).parts[3:])
                   and Path(path).parent.name == "share"]
        if len(matches) != 1:
            raise SystemExit(f"Préfixe ambigu ou absent : {package} {profile} {subprefix}")
        return resolve_manifest(root, matches[0], packages[matches[0]]).parent.parent

    def test(name, *args):
        print(f"Relier {mode}: {name}", flush=True)
        subprocess.run(["bash", str(toolchain / ("test-" + name + ".sh")),
                        mode, str(sdk), *(str(arg) for arg in args)], check=True)

    for mode in modes:
        def p(package, subprefix=None):
            return prefix(package, mode, subprefix)

        test("lz4", p("lz4"), fself)
        archive_deps = (sdk, p("bzip2"), p("liblzma"), p("zstd"), p("expat"), p("openssl"))
        test("libarchive", p("libarchive"), fself, *archive_deps)
        test("libarchive", p("libarchive-lz4"), fself, *archive_deps, p("lz4"))
        if archives_only:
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
        if cdio_image is not None:
            test("lcms2", p("lcms2"), fself)
            test("exiv2", p("exiv2-rich"), br, sdk, fself, "rich", ep)
            test("libcdio", p("libcdio"), cdio_image, fself, "stat-copy")
            test("nlohmann-json", prefix("nlohmann-json", None), fself)
