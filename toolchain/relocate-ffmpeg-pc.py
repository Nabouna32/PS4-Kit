#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relocalise les PC amont statiques sans cacher de nouvelle dépendance."""
import pathlib
import sys

prefix = pathlib.Path(sys.argv[1])
mode = (prefix / "share/ffmpeg-profile").read_text().strip()
if mode not in ("host", "debug", "release"):
    raise SystemExit("Profil inconnu")
deps = {
    "-lssl": "openssl = 3.5.10", "-lcrypto": "openssl = 3.5.10",
    "-ldav1d": "dav1d = 1.5.5", "-llzma": "liblzma = 5.8.5",
    "-lbz2": "bzip2 = 1.0.8",
    "-lz": "zlib = " + ("1.3.1" if mode == "host" else "1.3"),
}
expected = {
    "libavcodec": {"dav1d", "liblzma", "zlib"},
    "libavformat": {"openssl", "bzip2", "zlib"},
    "libavfilter": {"zlib"}, "libavutil": {"openssl", "zlib"},
    "libswscale": set(), "libswresample": set(),
}
feature_file = prefix / "share/ffmpeg-feature-profile"
rich = feature_file.is_file() and feature_file.read_text().strip() == "rich"
if rich:
    deps["-lz"] = "zlib = 1.4"
    deps.update({
        "-laom": "aom = 3.15.3", "-lvpx": "vpx = 1.17.0",
        "-lopus": "opus = 1.6.1", "-lvorbis": "vorbis = 1.3.7",
        "-lvorbisenc": "vorbisenc = 1.3.7", "-logg": "ogg = 1.3.6",
        "-lsoxr": "soxr = 0.1.3", "-lass": "libass = 0.17.5",
        "-lfontconfig": "fontconfig = 2.18.2", "-lexpat": "expat = 2.11.0",
        "-lfreetype": "freetype2 = 26.7.20", "-lharfbuzz": "harfbuzz = 15.2.0",
        "-lfribidi": "fribidi = 1.0.18", "-lunibreak": "libunibreak = 8.0.1",
        "-lpng16": "libpng = 1.6.59", "-lbrotlidec": "libbrotlidec = 1.2.1",
        "-lbrotlicommon": "libbrotlicommon = 1.2.1",
    })
    expected["libavcodec"] |= {"aom", "vpx", "opus", "vorbis", "vorbisenc", "ogg"}
    expected["libavfilter"] |= {"libass", "fontconfig", "expat", "freetype2", "harfbuzz",
        "fribidi", "libunibreak", "bzip2", "libpng", "libbrotlidec", "libbrotlicommon"}
    expected["libswresample"] |= {"soxr"}
for module, wanted in expected.items():
    pc = prefix / "lib/pkgconfig" / (module + ".pc")
    lines = pc.read_text().splitlines()
    result = []
    requires = []
    libs = []
    for line in lines:
        if line.startswith("Libs: "):
            for flag in line[6:].split():
                if rich and flag == "-lpthread":
                    flag = "-pthread"
                if flag in deps:
                    if deps[flag] not in requires:
                        requires.append(deps[flag])
                elif flag.startswith("-L/"):
                    if not pathlib.Path(flag[2:]).is_dir():
                        raise SystemExit("Répertoire fournisseur absent : " + flag)
                    # Le choix des préfixes appartient au PKG_CONFIG_LIBDIR explicite.
                elif flag in ("-L${libdir}", "-l" + module[3:], "-lm", "-pthread",
                              "-latomic", "-ldl", "-lSceNet"):
                    if flag not in libs:
                        libs.append(flag)
                else:
                    raise SystemExit("Option de liaison amont inattendue : " + flag)
            result.append("Libs: " + " ".join(libs))
        elif line.startswith("Requires.private:"):
            if line.split(":", 1)[1].strip():
                raise SystemExit("Requires.private amont non vide")
            result.append(line)
        elif line.startswith("Libs.private:"):
            if line.split(":", 1)[1].strip():
                raise SystemExit("Libs.private amont non vide")
            result.append(line)
        else:
            result.append(line)
    found = {req.split(" ", 1)[0] for req in requires}
    if found != wanted:
        raise SystemExit(f"{module}: dépendances {found}, attendu {wanted}")
    # Raw libass transitive flags have all been verified above. Keep its
    # canonical .pc as the unique authority for the typographic closure.
    if rich and module == "libavfilter":
        requires = [r for r in requires if r.split(" ", 1)[0] in {"zlib", "libass"}]
    if mode == "host" and "-lSceNet" in libs:
        raise SystemExit("SceNet dans le profil hôte")
    if mode != "host" and set(libs) & {"-latomic", "-ldl"}:
        raise SystemExit("Dépendance hôte dans le profil Orbis")
    for i, line in enumerate(result):
        if line.startswith("Requires.private:"):
            result[i] = "Requires.private: " + ", ".join(requires)
    pc.write_text("\n".join(result) + "\n")
