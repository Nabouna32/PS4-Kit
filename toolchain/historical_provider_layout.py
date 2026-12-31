# SPDX-License-Identifier: MIT
"""Résoudre une identité historique sans substituer une version plus récente."""
import hashlib
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys

# Déplacements octet pour octet attestés dans #710/#712 et #719.
# Le SHA de fabrication reste celui des verrous historiques, jamais celui
# de main actuel. Seuls ces couples explicites autorisent la relocalisation.
RELOCATIONS = {
    "ps4-kit-microhttpd": ("206ebe397b49195e1cc159fb404c7ef705e96d88", "microhttpd"),
    "ps4-kit-pugixml": ("fa9357a13fd06313140db4d5b0ce94c92566ab17", "pugixml"),
    "ps4-kit-tls": ("da67dc9b4132c17db1aa4fec9fbc6c494ad056da", "tls"),
    "ps4-kit-libdvdnav": ("62ef10add0f1f5e3fe9991ea8142b2ea6cd21ccd", "dvdnav"),
    "ps4-kit-libdvdread": ("da92cc0be606d882bb726f43cc5b74f14711275f", "dvdread"),
    "ps4-kit-liblzma": ("ad73f8399674021b823f1f2fffeae5b38a883426", "xz"),
    "ps4-kit-libudfread": ("797c0cfe099b41223eef8699e544f29f8f0b94c1", "libudfread"),
    "ps4-kit-fmt": ("b7fe9cb716789a8c462170ab7c7a2675e2b5e868", "fmt"),
    "ps4-kit-spdlog": ("40b346dd32a5ca712e983172c78f4f27acc04662", "spdlog"),
    "ps4-kit-sqlite": ("f3bd082294bd89e02ecc95a0de677cc1b6293701", "sqlite"),
    "ps4-kit-pcre2": ("0a31024c564a2cd150b4e42b935199f2abc2d889", "pcre2"),
    "ps4-kit-dav1d": ("03df973bfda7618f5f01fda00b56602f4084d488", "dav1d"),
    "ps4-kit-zstd": ("431aa4fccaed67c3d752deb07f36b28e0e675ce8", "zstd"),
    "ps4-kit-libwebp": ("f099fb8080117ae390d4a9bf154e2545719e553b", "libwebp"),
    "ps4-kit-lerc": ("14b75368dc81e7b2ac66567fc6783bde186ce640", "lerc"),
    "ps4-kit-libdeflate": ("7704d0f92788d6188860d218d3d44fba4ae923de", "libdeflate"),
    "ps4-kit-fribidi": ("d6024ab942dbf7d6b9dfc6216ea85b1e6ea0ded9", "fribidi"),
    "ps4-kit-libunibreak": ("8133b52bd74f6d36b558756c7b8712df1e8d1d4e", "libunibreak"),
    "ps4-kit-tinyxml": ("429b3ec697649d8a53a623c219683577cf4e1fb6", "tinyxml"),
    "ps4-kit-tinyxml2": ("7c0f2b57d0c62281f77191a0626f9e10e0a117c9", "tinyxml2"),
    "ps4-kit-lzo": ("adbe4a4016625c8dfc45746f5e417300fa9e2eb3", "lzo"),
    "ps4-kit-fstrcmp": ("f01e86e47312694dea7a20c8f9678e8de73ca00f", "fstrcmp"),
    "ps4-kit-flatbuffers": ("25f5297a66f745117e809201908f195052cfa599", "flatbuffers"),
    "ps4-kit-libopusenc": ("df6540e339ea117116cdeec2815aa3f632ca7c7e", "libopusenc"),
    "ps4-kit-soxr": ("f4d7eea267c793befd8c1d235a68ac3f9607b3bd", "soxr"),
    "ps4-kit-speexdsp": ("974627033cafe0849017a3699e6ba2ed84f9c301", "speexdsp"),
    "ps4-kit-mpg123": ("adb7e8d2d02c1ecfafaa6fc71063cf34f554a44f", "mpg123"),
    "ps4-kit-wavpack": ("4b7b6dbf3a1eb66f8a258da1bc274277f549af45", "wavpack"),
    "ps4-kit-libvpx": ("e68e24c48ea59098bb430062f8ab72af2b0dfbb3", "libvpx"),
    "ps4-kit-libaom": ("4209e77d9ae2ea4cfc445f9f994314ae06a15bae", "aom"),
    "ps4-kit-lz4": ("9ba81d410a21a25667e5f489b7dcb53c92cf470d", "lz4"),
    "ps4-kit-libcdio": ("b5a90f49ac5e760253737c6fec577a077baa8b5f", "libcdio"),
}


# Ces promotions ont également copié et attesté le profil hôte (#741, #759).
HOST_RELOCATIONS = {"ps4-kit-libopusenc", "ps4-kit-soxr", "ps4-kit-speexdsp", "ps4-kit-mpg123", "ps4-kit-wavpack", "ps4-kit-libvpx", "ps4-kit-libaom", "ps4-kit-lz4", "ps4-kit-flatbuffers", "ps4-kit-lzo", "ps4-kit-fstrcmp", "ps4-kit-tinyxml", "ps4-kit-tinyxml2", "ps4-kit-lerc", "ps4-kit-libdeflate", "ps4-kit-fmt", "ps4-kit-spdlog", "ps4-kit-pcre2", "ps4-kit-libcdio", "ps4-kit-libwebp"}


# Les cibles D/R de TIFF ont été reconstruites ; seul le paquet hôte
# est déplacé octet pour octet, sans prétendre une identité D/R égale.
HOST_ONLY_RELOCATIONS = {
    "ps4-kit-libtiff-rich": ("6f3d87d3f7cf513e438b38a8a0694af14d675c16", "libtiff"),
    "ps4-kit-libtiff": ("dc96b6edea1780157951b825d38ee4662db416c7", "libtiff"),
    "ps4-kit-lcms2": ("a4df7d829029dbb1b37bea3e450c38004c24ecd5", "lcms2"),
}


# Racines header-only promues à l'identique vers active/common (#726).
COMMON_ROOT_RELOCATIONS = {
    "ps4-kit-nlohmann-json": ("a691d9b19bba195b518436a7124d3c76253d1594", "nlohmann-json"),
    "ps4-kit-utfcpp": ("d8ba989b7c742c96593c8f1ec7aaaccfecb1b23c", "utfcpp"),
}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def historical_path(root, relative):
    path = PurePosixPath(relative)
    require(root.is_absolute() and root.is_dir() and root.resolve() == root,
            "Racine historique non canonique")
    require(path.as_posix() == relative and not path.is_absolute()
            and ".." not in path.parts and len(path.parts) >= 4
            and re.fullmatch(r"ps4-kit-[a-z0-9][a-z0-9-]*", path.parts[0])
            and re.fullmatch(r"[a-f0-9]{40}", path.parts[1])
            and path.name.endswith(".sha256"),
            "Chemin historique invalide : " + relative)
    file = root / path
    require(file.resolve() == file, "Manifeste historique redirigé : " + relative)
    return file, path


def relocated_path(root, relative):
    _, path = historical_path(root, relative)
    common = COMMON_ROOT_RELOCATIONS.get(path.parts[0])
    if path.parts[0] == "ps4-kit-xiph":
        require(path.parts[1] == "497fd748f4c8b6dfb1feda637c366ade3f2d1750"
                and len(path.parts) == 6 and path.parts[2] in ("host","debug","release")
                and path.parts[3] in ("ogg","opus","vorbis","opusfile","flac")
                and path.parts[4:] == ("share", path.parts[3] + "-artifacts.sha256"),
                "Relocalisation historique Xiph non attestée : " + relative)
        file = root / path.parts[0] / "active" / Path(*path.parts[2:])
    elif path.parts[0] in HOST_ONLY_RELOCATIONS:
        revision, name = HOST_ONLY_RELOCATIONS[path.parts[0]]
        require(path.parts[1] == revision and path.parts[2:] == ("host","share",name+"-artifacts.sha256"),
                "Relocalisation historique non attestée : " + relative)
        file = root / path.parts[0] / "active" / Path(*path.parts[2:])
    elif common is not None:
        require(path.parts[1] == common[0]
                and path.parts[2:] == ("share", common[1] + "-artifacts.sha256"),
                "Relocalisation historique common non attestée : " + relative)
        file = root / path.parts[0] / "active/common" / Path(*path.parts[2:])
    else:
        mapping = RELOCATIONS.get(path.parts[0])
        modes = ("host", "debug", "release") if path.parts[0] in HOST_RELOCATIONS else ("debug", "release")
        require(mapping is not None and path.parts[1] == mapping[0]
                and len(path.parts) == 5 and path.parts[2] in modes
                and path.parts[3:] == ("share", mapping[1] + "-artifacts.sha256"),
                "Relocalisation historique non attestée : " + relative)
        file = root / path.parts[0] / "active" / Path(*path.parts[2:])
    require(file.resolve() == file, "Manifeste actif redirigé : " + relative)
    return file


def verify_digest(file, expected):
    require(re.fullmatch(r"[a-f0-9]{64}", expected) and file.is_file()
            and not file.is_symlink(),
            "Manifeste historique absent ou invalide : " + str(file))
    with file.open("rb") as stream:
        require(hashlib.file_digest(stream, "sha256").hexdigest() == expected,
                "Manifeste historique différent : " + str(file))
    return file


def resolve_manifest(root, relative, expected):
    old, _ = historical_path(root, relative)
    # Une installation historique exacte reste reproductible. Une source
    # présente mais divergente est une erreur, jamais un prétexte de repli.
    if old.exists():
        return verify_digest(old, expected)
    active = relocated_path(root, relative)
    verified = verify_digest(active, expected)
    print(f"Relocalisation attestée : {relative} -> {active.relative_to(root)}",
          file=sys.stderr)
    return verified


def verify_contents(manifest):
    prefix = manifest.parent.parent if manifest.parent.name == "share" else manifest.parent
    subprocess.run(["sha256sum", "--quiet", "-c", str(manifest)], cwd=prefix, check=True)
    return prefix


def verify_manifest(root, relative, expected):
    return verify_contents(resolve_manifest(root, relative, expected))
