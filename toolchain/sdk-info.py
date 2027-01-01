#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Inventaire local vérifié, sans compiler ni exécuter de code du SDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shlex
import shutil
import stat

VERIFY = runpy.run_path(str(Path(__file__).with_name("verify-orbis-sdk.py")))
CONFIG = "lib/cmake/PS4Kit/PS4KitConfig.cmake"
QUALIFICATION = runpy.run_path(str(Path(__file__).with_name("sdk-provider-qualification.py")))
QUALIFIED_FAMILIES = QUALIFICATION["FAMILIES"]
ADDITIVE = runpy.run_path(str(Path(__file__).with_name("verify-sdk-additive.py")))
ADDITIONS = Path(__file__).with_name("sdk-provider-additions.json").absolute()


def sha(data):
    return hashlib.sha256(data).hexdigest()


def logical_file_sizes(root, paths):
    """Mesurer uniquement les fichiers du manifeste déjà vérifié."""
    sizes = {}
    for name in paths:
        path = root / name
        info = path.lstat()
        if path.resolve() != path or not stat.S_ISREG(info.st_mode):
            raise ValueError(f"Fichier absent ou redirigé pendant la mesure : {name}")
        sizes[name] = info.st_size
    return sizes


def format_bytes(size):
    return f"{size / (1024 ** 2):.2f} Mio ({size} octets)"


def inspect(root, *, expected_manifest=None, expected_commit=None):
    root = root.absolute()
    if not root.is_dir() or root.resolve() != root:
        raise ValueError("Racine SDK absente ou redirigée")
    manifest = root / "sdk-manifest.json"
    if not manifest.is_file() or manifest.is_symlink():
        raise ValueError("Manifeste absent ou redirigé")
    raw = manifest.read_bytes()
    identity = sha(raw)
    if expected_manifest is not None and identity != VERIFY["expected_hex"](
        expected_manifest, 64, "SDK manifest SHA-256"
    ):
        raise ValueError("Empreinte manifeste inattendue")
    record = VERIFY["verify"](root, expect_manifest_sha256=identity,
                              expect_kit_commit=expected_commit)
    files = record["files"]
    size_bytes = sum(logical_file_sizes(root, files).values())
    targets = []
    if CONFIG in files:
        config = root / CONFIG
        if config.is_symlink() or config.resolve() != config:
            raise ValueError("Configuration CMake redirigée")
        content = config.read_bytes()
        if sha(content) != files[CONFIG]["sha256"]:
            raise ValueError("Configuration CMake modifiée")
        # Lire les déclarations de l'export, ne jamais exécuter ce fichier.
        targets = sorted(set(re.findall(
            r"(?m)^[ \t]*add_library\((PS4Kit::[A-Za-z0-9_+.-]+)[ \t]+[^\n]*\)[ \t]*$",
            content.decode("utf-8"))))
    core_pc = {}
    for name in sorted(files):
        path = root / name
        if path.parent not in (root / "lib/pkgconfig", root / "share/pkgconfig") or path.suffix != ".pc":
            continue
        if path.stem in core_pc or path.resolve() != path or sha(path.read_bytes()) != files[name]["sha256"]:
            raise ValueError("Métadonnée pkg-config SDK ambiguë ou modifiée")
        core_pc[path.stem] = str(path)
    if manifest.is_symlink() or manifest.read_bytes() != raw:
        raise ValueError("Manifeste modifié pendant la consultation")
    return {
        "schema_version": 1,
        "kit_commit": VERIFY["expected_hex"](record["kit_commit"], 40, "kit commit"),
        "manifest_sha256": identity,
        "runtime_lock_sha256": record.get("runtime_lock_sha256"),
        "mesa_tree": record.get("mesa_tree"),
        "wchar_bits": record.get("prepared_runtime", {}).get("wchar_bits"),
        "inventory_verified": True,
        "file_count": len(files),
        "file_bytes": size_bytes,
        "manifest_bytes": len(raw),
        "logical_bytes": size_bytes + len(raw),
        "public_headers": sorted(p for p in files if p.startswith("include/ps4-kit/")
                                 and not p.startswith("include/ps4-kit/private/")),
        "private_headers": sorted(p for p in files if p.startswith("include/ps4-kit/private/")),
        "static_archives": sorted(p for p in files if p.startswith("lib/") and p.endswith(".a")),
        "link_modules": sorted(p for p in files if p.startswith("lib/") and p.endswith(".so")),
        "cmake_targets_declared": targets,
        "pkg_config_files": core_pc,
        "capabilities": record.get("capabilities", {}).get("features", {}),
        "target_execution": "NOT_PERFORMED",
    }


def discover_provider_layouts(sdk):
    """Lister les familles immédiates sans suivre une redirection ni un candidat."""
    layouts = {"active": [], "without_active": [], "redirected": []}
    for family in sdk.absolute().parent.iterdir():
        if not re.fullmatch(r"ps4-kit-[a-z0-9][a-z0-9-]*", family.name):
            continue
        name = family.name.removeprefix("ps4-kit-")
        if family.is_symlink():
            layouts["redirected"].append(name)
            continue
        if not family.is_dir():
            continue
        active = family / "active"
        key = "active" if active.is_symlink() or active.exists() else "without_active"
        layouts[key].append(name)
    return {key: sorted(names) for key, names in layouts.items()}


def provider_inventory(active, family, api):
    """Vérifier les trois dispositions existantes, sans modifier la promotion."""
    if family == "avc-gpl":
        # The existing optional GPL component predates the generic common
        # marker. Accept only the exact deterministic source package; do not
        # relax the generic header-only promotion rules for any other family.
        base = active / "common"
        relative = "share/avc-gpl-artifacts.sha256"
        fingerprint = api["digest"](base / relative)
        entries = api["verified_inventory"](base, {relative: fingerprint})
        component = Path(__file__).resolve().parents[1] / "components/avc-gpl/package.py"
        canonical = runpy.run_path(str(component))["expected_files"]()
        if entries != {**canonical, relative: fingerprint}:
            raise ValueError("Composant AVC GPL différent des sources attestées")
        for name in entries:
            if (base/name).stat().st_mode & 0o111:
                raise ValueError("Fichier AVC GPL exécutable")
        inventory = {"common/" + name: checksum for name, checksum in entries.items()}
        if api["files"](active) != inventory.keys():
            raise ValueError("Inventaire AVC GPL non attesté")
        return {"common/" + relative: fingerprint}, inventory
    if family == "openssl-host":
        name = "share/openssl-artifacts.sha256"
        specs = {name: api["digest"](active / name)}
        inventory = api["verified_inventory"](active, specs)
        marker = active / "share/openssl-profile"
        if inventory.get("share/openssl-profile") != api["digest"](marker) or marker.read_text().strip() != "host":
            raise ValueError("Profil OpenSSL hôte divergent")
        return specs, inventory
    if family == "freetype-rich":
        specs, inventory = {}, {}
        # Le manifeste extérieur lie les deux fournisseurs exacts, pas une
        # fermeture arbitraire. On refuse toute entrée additionnelle.
        for mode in ("debug", "release"):
            pair = active / mode / "pair.sha256"
            pair_hash = api["digest"](pair)
            lines = []
            for package in ("freetype", "harfbuzz"):
                base = active / mode / package
                relative = f"share/{package}-artifacts.sha256"
                fingerprint = api["digest"](base / relative)
                lines.append(f"{fingerprint}  {package}/{relative}")
                entries = api["verified_inventory"](base, {relative: fingerprint})
                prefix = f"{mode}/{package}/"
                specs[prefix + relative] = fingerprint
                inventory.update({prefix + k: v for k, v in entries.items()})
            if pair.read_text().splitlines() != lines or api["digest"](pair) != pair_hash:
                raise ValueError(f"Manifeste extérieur FT/HB divergent : {mode}")
            inventory[f"{mode}/pair.sha256"] = pair_hash
        if api["files"](active) != inventory.keys():
            raise ValueError("Inventaire de la paire FT/HB non attesté")
        return specs, inventory
    manifests = sorted(active.glob("*/**/share/*-artifacts.sha256"))
    specs = api["parse_specs"]([f"{p.relative_to(active).as_posix()}={api['digest'](p)}"
                                for p in manifests])
    return specs, api["verified_inventory"](active, specs)


def pc_version(content):
    """Lire seulement un champ Version littéral, sans interpréter de variables."""
    fields = [line.partition(":")[2].strip() for line in content.splitlines()
              if line.startswith("Version:")]
    if len(fields) != 1 or not re.fullmatch(r"[0-9][A-Za-z0-9.+_~\-]*", fields[0]):
        return None
    return fields[0]


def provider_identity(sdk, current, recorded, recipe=ADDITIONS):
    if recorded is None:
        return "not_recorded"
    if recorded == current:
        return "matches"
    if not recipe.is_file():
        return "differs"
    rule = ADDITIVE["provider_rule"](recipe, recorded)
    if rule is None:
        return "differs"
    raw = ADDITIVE["read_regular"](sdk / "sdk-manifest.json")
    if sha(raw) != current:
        raise ValueError("Identité SDK modifiée pendant l'inventaire")
    reconstructed = json.loads(raw)
    inventory = reconstructed["files"]
    if (len(inventory) != rule["unchanged_files"]+len(rule["added"]) or
            any(inventory.get(name) != metadata for name, metadata in rule["added"].items())):
        # Cet export n'est pas l'extension exacte décrite par cette règle.
        # Ce constat n'autorise aucun lien : la qualification consommateur
        # doit encore prouver les entrées réellement compatibles.
        return "differs"
    for name in rule["added"]:
        del inventory[name]
    reconstructed["kit_commit"]=rule["reference"]["commit"]
    if sha((json.dumps(reconstructed,indent=2)+"\n").encode()) != recorded:
        return "differs"
    # Une preuve applicable reste vérifiée physiquement ; une falsification
    # de l'inventaire n'est jamais transformée en compatibilité.
    ADDITIVE["verify_provider_addition"](sdk, recorded, VERIFY["verify"], recipe)
    if sha(ADDITIVE["read_regular"](sdk / "sdk-manifest.json")) != current:
        raise ValueError("Identité SDK modifiée pendant l'inventaire")
    return "additive"


class ProviderIdentitySession:
    """Réutiliser seulement les preuves positives pendant une consultation."""

    def __init__(self, sdk, current, recipe=ADDITIONS):
        self.sdk = sdk.absolute()
        self.current = current
        self.recipe = recipe
        self.catalogue = None
        self.verified = set()
        self.reused = False

    def check_identity(self):
        if sha(ADDITIVE["read_regular"](self.sdk / "sdk-manifest.json")) != self.current:
            raise ValueError("Identité SDK modifiée pendant l'inventaire")
        if self.catalogue is not None and ADDITIVE["read_regular"](self.recipe) != self.catalogue:
            raise ValueError("Catalogue SDK modifié pendant l'inventaire")

    def __call__(self, recorded):
        if recorded in self.verified:
            self.check_identity()
            self.reused = True
            return "additive"
        if recorded is None or recorded == self.current:
            return provider_identity(self.sdk, self.current, recorded, self.recipe)
        snapshot = ADDITIVE["read_regular"](self.recipe) if self.recipe.is_file() else None
        self.check_identity()
        result = provider_identity(self.sdk, self.current, recorded, self.recipe)
        if result == "additive":
            if snapshot is None or (self.catalogue is not None and self.catalogue != snapshot):
                raise ValueError("Catalogue SDK modifié pendant l'inventaire")
            self.catalogue = snapshot
            self.check_identity()
            self.verified.add(recorded)
        return result

    def finish(self):
        if self.reused:
            # La preuve de reconstruction est identique pour la même origine.
            # L'inventaire physique est vérifié de nouveau avant toute sortie.
            # Aucun cache disque ni permission d'ignorer un fichier modifié.
            self.check_identity()
            VERIFY["verify"](self.sdk, expect_manifest_sha256=self.current)
            self.check_identity()


def inspect_provider(sdk, family, sdk_identity, identity_session=None):
    """Sélection stricte du préfixe actif, sans recherche de versions historiques."""
    if not re.fullmatch(r"[a-z0-9][a-z0-9-]*", family):
        raise ValueError("Nom de famille fournisseur invalide")
    active = sdk.absolute().parent / ("ps4-kit-" + family) / "active"
    if active.is_symlink() or not active.is_dir() or active.resolve() != active:
        raise ValueError("Préfixe actif absent ou redirigé : " + family)
    api = runpy.run_path(str(Path(__file__).resolve().parents[1] / "scripts/promote-provider.py"))
    specs, inventory = provider_inventory(active, family, api)
    sizes = logical_file_sizes(active, inventory)
    packages = []
    identities = {}
    for name, fingerprint in sorted(specs.items()):
        manifest = active / name
        package = manifest.parent.parent
        label = manifest.name.removesuffix("-artifacts.sha256")
        lock_label = "mbedtls-4.3" if family == "mbedtls" and label == "mbedtls" else label
        lock = manifest.parent / (lock_label + ".lock.json")
        marker = manifest.parent / "sdk-manifest.sha256"
        def recorded(path):
            relative = path.relative_to(active).as_posix()
            if relative not in inventory:
                return None
            if api["digest"](path) != inventory[relative]:
                raise ValueError("Métadonnée fournisseur modifiée")
            return path.read_text()
        # Lister uniquement les métadonnées appartenant à ce manifeste,
        # pas celles d'un autre sous-paquet du même fournisseur.
        manifest_text = manifest.read_bytes()
        if sha(manifest_text) != fingerprint:
            raise ValueError("Manifeste fournisseur modifié")
        config_files = []
        package_names = [name]
        for line in manifest_text.decode("utf-8").splitlines():
            checksum, _, relative = line.partition("  ")
            path = package / api["canonical_rel"](relative.removeprefix("./"))
            package_names.append(path.relative_to(active).as_posix())
            if path.name.endswith(("Config.cmake", "-config.cmake")):
                if inventory.get(path.relative_to(active).as_posix()) != checksum or recorded(path) is None:
                    raise ValueError("Configuration CMake non attestée")
                config_files.append(str(path))
        lock_text, marker_text = recorded(lock), recorded(marker)
        # Les contrats existants n'utilisent pas tous un marqueur séparé.
        # Ne lire que les formats dont la provenance a été qualifiée.
        identity_text = None
        if family == "xiph":
            identity_text = recorded(manifest.parent / (label + "-identity.json"))
        elif family == "ffmpeg-rich":
            identity_text = recorded(manifest.parent / "ffmpeg-rich.lock.json")
        elif family == "libavif-decode":
            identity_text = lock_text
        elif family in ("libtiff","libtiff-rich"):
            active_lock = recorded(manifest.parent / "libtiff-active-providers.json")
            identity_text = active_lock if active_lock is not None else lock_text
        version = json.loads(lock_text).get("version") if lock_text else None
        if version is not None and not isinstance(version, str):
            raise ValueError("Version fournisseur invalide")
        version_source = "lock" if version is not None else "not_recorded"
        pc_versions = {}
        pc_files = {}
        for folder in (package / "lib/pkgconfig", package / "share/pkgconfig"):
            for path in sorted(folder.glob("*.pc")):
                content = recorded(path)
                if content is None or path.stem in pc_versions:
                    raise ValueError("Métadonnée pkg-config ambiguë ou non attestée")
                pc_versions[path.stem] = pc_version(content)
                pc_files[path.stem] = str(path)
        versions = set(pc_versions.values())
        if version is None and len(versions) == 1 and None not in versions:
            version = versions.pop()
            version_source = "pkg_config"
        sdk_manifest = marker_text.strip() if marker_text else None
        identity_record = json.loads(identity_text).get("sdk_manifest_sha256") if identity_text else None
        if identity_record is not None:
            if sdk_manifest is not None and sdk_manifest != identity_record:
                raise ValueError("Provenances SDK fournisseur incohérentes")
            sdk_manifest = identity_record
        if sdk_manifest is not None and not re.fullmatch(r"[0-9a-f]{64}", sdk_manifest):
            raise ValueError("Identité SDK fournisseur invalide")
        if sdk_manifest not in identities:
            identities[sdk_manifest] = (identity_session(sdk_manifest) if identity_session is not None
                                        else provider_identity(sdk, sdk_identity, sdk_manifest))
        packages.append({
            "profile": "host" if family == "openssl-host" else Path(name).parts[0],
            "name": label,
            "package": package.relative_to(active).as_posix(),
            "prefix": str(package),
            "file_count": len(package_names),
            "logical_bytes": sum(sizes[n] for n in package_names),
            "cmake_config_files": sorted(config_files),
            "pkg_config_files": pc_files,
            "version": version,
            "version_source": version_source,
            "pkg_config_versions": pc_versions,
            "manifest_sha256": fingerprint,
            "sdk_manifest_sha256": sdk_manifest,
            "sdk_identity": identities[sdk_manifest],
        })
    qualifications = {}
    if family not in QUALIFIED_FAMILIES:
        for entry in packages:
            if entry["sdk_identity"] != "differs" or entry["profile"] not in ("debug", "release"):
                continue
            try:
                ADDITIVE["verify_provider_sdk"](sdk, entry["sdk_manifest_sha256"], VERIFY["verify"], ADDITIONS,
                    provider=Path(entry["prefix"]), package_manifest=entry["manifest_sha256"])
                entry["sdk_identity"]="relink_required"
            except (OSError, KeyError, TypeError, ValueError):
                pass  # Keep the honest differing identity; no automatic admission.
    if family in QUALIFIED_FAMILIES:
        for mode in ("debug", "release"):
            if not any(row["profile"] == mode for row in packages):
                continue
            try:
                qualifications[mode] = QUALIFICATION["qualify"](sdk, family, mode)
                qualifications[mode]["sdk_manifest_sha256"]=sdk_identity
                # The provider's build identity remains unchanged. A positive
                # closure check on a new SDK requires an actual consumer link.
                for row in packages:
                    if row["profile"] == mode and row["sdk_identity"] == "differs":
                        row["sdk_identity"] = "relink_required"
                if family == "libcurl-8-22":
                    rows = [row for row in packages if row["profile"] == mode]
                    origin = qualifications[mode]["build_sdk_manifest_sha256"]
                    if len(rows) != 1 or rows[0]["version"] != qualifications[mode]["version"]:
                        raise ValueError("Version cURL consommateur divergente")
                    rows[0]["sdk_manifest_sha256"] = origin
                    rows[0]["sdk_identity"] = "matches" if origin == sdk_identity else "relink_required"
                if family == "ffmpeg-rich":
                    rows = [row for row in packages if row["profile"] == mode]
                    version = qualifications[mode]["version"]
                    if len(rows) != 1 or rows[0]["version"] not in (None, version):
                        raise ValueError("Version FFmpeg consommateur divergente")
                    rows[0]["version"] = version
                    rows[0]["version_source"] = "consumer_qualification"
            except (OSError, KeyError, TypeError, ValueError) as error:
                # L'inventaire physique reste utile, mais la génération des
                # arguments exige une attestation positive du consommateur.
                qualifications[mode] = {"state":"refused","error":str(error)}
    return {"family": family, "inventory_verified": True,
            "file_count": len(inventory), "logical_bytes": sum(sizes.values()),
            "packages": packages, "consumer_qualification":qualifications,
            "target_execution": "NOT_PERFORMED"}


def target_packages(providers, mode):
    """Sélection explicite commune à CMake et pkg-config."""
    if mode not in ("debug", "release") or not providers:
        raise ValueError("Fournisseurs explicites et profil Debug/Release requis")
    for provider in providers:
        packages = [entry for entry in provider["packages"] if entry["profile"] in (mode, "common")]
        if not provider["inventory_verified"] or not packages:
            raise ValueError(f"Profil cible indisponible : {provider['family']}")
        for entry in packages:
            identity = entry["sdk_identity"]
            if provider["family"] in QUALIFIED_FAMILIES:
                if provider.get("consumer_qualification",{}).get(mode,{}).get("state")!="qualified":
                    raise ValueError(f"Fermeture consommateur non qualifiée : {provider['family']} {mode}")
            elif identity not in ("matches", "additive", "relink_required") and not (entry["profile"] == "common" and identity == "not_recorded"):
                raise ValueError(f"Identité SDK non qualifiée : {provider['family']} {entry['profile']}")
            yield provider["family"], entry


def cmake_arguments(providers, mode, sdk_identity):
    """Sélectionner uniquement les fichiers CMake attestés du profil demandé."""
    selected, flags, names = [], [], set()
    closures={}
    config_selections={}
    values={}
    def append_flag(flag):
        key=flag.partition("=")[0]
        if key in values and values[key]!=flag:
            raise ValueError(f"Argument CMake concurrent : {key}")
        if key not in values:
            flags.append(flag)
            values[key]=flag
    for provider in providers:
        if provider["family"] in QUALIFIED_FAMILIES:
            qualification=provider.get("consumer_qualification",{}).get(mode,{})
            if qualification.get("state")=="qualified":
                closures[provider["family"]]=qualification["cmake_args"]
                if "cmake_config_selection" in qualification:
                    config_selections[provider["family"]]=qualification["cmake_config_selection"]
                for flag in qualification["cmake_args"]:
                    append_flag(flag)
    for family, entry in target_packages(providers, mode):
        identity = entry["sdk_identity"]
        configs = entry["cmake_config_files"]
        selection=config_selections.get(family)
        if selection is not None:
            allowed=selection.get(entry["name"])
            if allowed is None or not set(allowed).issubset(configs):
                raise ValueError(f"Configuration CMake qualifiée différente : {family} / {entry['name']}")
            configs=allowed
        elif not configs:
            raise ValueError(f"Configuration CMake absente : {family} / {entry['name']}")
        package_args = []
        for config in configs:
            path = Path(config)
            if not path.is_absolute() or path.resolve() != path or not path.is_file():
                raise ValueError("Configuration CMake redirigée ou absente")
            suffix = "-config.cmake" if path.name.endswith("-config.cmake") else "Config.cmake"
            if not path.name.endswith(suffix):
                raise ValueError("Nom de configuration CMake invalide")
            name = path.name.removesuffix(suffix)
            if family in ("libtiff","libtiff-rich") and name=="tiff":
                name="TIFF"
            elif family=="freetype-rich" and name=="freetype":
                name="Freetype"
            if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.+-]*", name) or name.casefold() in names:
                raise ValueError(f"Configuration CMake ambiguë : {name}")
            names.add(name.casefold())
            arg = f"-D{name}_DIR={path.parent}"
            package_args.append(arg)
            append_flag(arg)
        selected.append({"family": family, "name": entry["name"],
                         "profile": entry["profile"], "version": entry["version"],
                         "manifest_sha256": entry["manifest_sha256"],
                         "sdk_identity": identity, "args": package_args})
    return {"schema_version": 1, "mode": mode, "sdk_manifest_sha256": sdk_identity,
            "args": flags, "packages": selected, "closure_args":closures, "target_execution": "NOT_PERFORMED"}


def pkg_config_command(info, mode):
    """Préparer une commande statique sans héritage des chemins pkg-config hôte."""
    modules, dirs, selected = {}, [], []
    def add(files):
        for name, location in sorted(files.items()):
            path = Path(location)
            if (not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.+-]*", name)
                    or path.name != name + ".pc" or not path.is_absolute()
                    or path.resolve() != path or not path.is_file()
                    or any(char in str(path.parent) for char in (":", "\n", "\r"))):
                raise ValueError("Métadonnée pkg-config redirigée, absente ou chemin ambigu")
            if name in modules and modules[name] != str(path):
                raise ValueError(f"Module pkg-config ambigu : {name}")
            modules[name] = str(path)
            if str(path.parent) not in dirs:
                dirs.append(str(path.parent))
    add(info["pkg_config_files"])
    for provider in info["optional_providers"]:
        if provider["family"] in QUALIFIED_FAMILIES:
            qualification=provider.get("consumer_qualification",{}).get(mode,{})
            if qualification.get("state")=="qualified":
                add(qualification["pkg_config_files"])
    for family, entry in target_packages(info["optional_providers"], mode):
        pc = entry["pkg_config_files"]
        if not pc:
            raise ValueError(f"Métadonnée pkg-config absente : {family} / {entry['name']}")
        add(pc)
        selected.append({"family": family, "name": entry["name"], "profile": entry["profile"],
                         "version": entry["version"], "manifest_sha256": entry["manifest_sha256"],
                         "sdk_identity": entry["sdk_identity"], "modules": sorted(pc)})
    pkg_config = shutil.which("pkg-config")
    env = shutil.which("env")
    if not pkg_config or not env:
        raise ValueError("Outils hôte env et pkg-config requis")
    command = [str(Path(env).resolve(strict=True)), "-i",
               "PKG_CONFIG_LIBDIR=" + ":".join(dirs),
               str(Path(pkg_config).resolve(strict=True)), "--static"]
    return {"schema_version": 1, "mode": mode, "sdk_manifest_sha256": info["manifest_sha256"],
            "args": command, "search_dirs": dirs, "modules": modules, "packages": selected,
            "target_execution": "NOT_PERFORMED"}


def selected_sdk(explicit, environ=None, home=None):
    """Résoudre une seule racine, sans recherche de versions de secours."""
    if explicit is not None:
        return explicit.absolute()
    environ = os.environ if environ is None else environ
    if "PS4_KIT_SDK" in environ:
        value = environ["PS4_KIT_SDK"]
        if not value or not Path(value).is_absolute():
            raise ValueError("PS4_KIT_SDK doit désigner un dossier absolu")
        return Path(value)
    home = Path.home() if home is None else home
    return home / "dev/toolchains/ps4-kit"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", nargs="?", type=Path,
                        help="Export à consulter ; sinon PS4_KIT_SDK ou ~/dev/toolchains/ps4-kit")
    parser.add_argument("--json", action="store_true", help="Inventaire JSON stable")
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--provider", action="append", default=[], metavar="FAMILLE",
                        help="Vérifier aussi un fournisseur actif facultatif ; répétable")
    selection.add_argument("--all-providers", action="store_true",
                           help="Découvrir et vérifier tous les fournisseurs actifs")
    selection.add_argument("--find", metavar="NOM",
                           help="Rechercher les familles locales par nom, sans parcourir les autres paquets")
    operation = parser.add_mutually_exclusive_group()
    operation.add_argument("--cmake-args", choices=("debug", "release"),
                           help="Arguments CMake attestés des --provider explicites, par profil")
    operation.add_argument("--pkg-config-args", choices=("debug", "release"),
                           help="Commande pkg-config statique isolée des --provider explicites")
    VERIFY["add_pin_options"](parser)
    args = parser.parse_args()
    try:
        if (args.cmake_args or args.pkg_config_args) and (args.all_providers or not args.provider):
            raise ValueError("La génération d’arguments exige un ou plusieurs --provider explicites")
        if args.find is not None and not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9-]*", args.find):
            raise ValueError("Recherche par nom de famille non vide (lettres, chiffres, tirets)")
        args.sdk = selected_sdk(args.sdk)
        info = inspect(args.sdk, expected_manifest=args.expect_manifest_sha256,
                       expected_commit=args.expect_kit_commit)
        if len(set(args.provider)) != len(args.provider):
            raise ValueError("Famille fournisseur dupliquée")
        discovery = args.all_providers or args.find is not None
        layouts = discover_provider_layouts(args.sdk) if discovery else None
        if args.find is not None:
            query = args.find.casefold()
            layouts = {key: [name for name in values if query in name.casefold()]
                       for key, values in layouts.items()}
            info["provider_search"] = {"query": args.find, "scope": "local_family_names"}
        names = layouts["active"] if layouts is not None else sorted(args.provider)
        info["optional_providers"] = []
        errors = []
        if layouts is not None:
            info["provider_families_without_active"] = layouts["without_active"]
            errors.extend({"family": name, "error": "Famille fournisseur redirigée"}
                          for name in layouts["redirected"])
        identity_session = ProviderIdentitySession(args.sdk, info["manifest_sha256"])
        for name in names:
            try:
                info["optional_providers"].append(
                    inspect_provider(args.sdk, name, info["manifest_sha256"], identity_session))
            except (OSError, KeyError, TypeError, ValueError) as error:
                if not discovery:
                    raise
                errors.append({"family": name, "error": str(error)})
        identity_session.finish()
        if discovery:
            info["provider_errors"] = errors
        if args.all_providers:
            info["active_logical_bytes"] = (None if errors else info["logical_bytes"] +
                sum(p["logical_bytes"] for p in info["optional_providers"]))
        if args.cmake_args or args.pkg_config_args:
            result = (cmake_arguments(info["optional_providers"], args.cmake_args, info["manifest_sha256"])
                      if args.cmake_args else pkg_config_command(info, args.pkg_config_args))
            if args.json:
                print(json.dumps(result, indent=2, ensure_ascii=False))
            else:
                print(shlex.join(result["args"]))
            return
        if args.json:
            print(json.dumps(info, indent=2, ensure_ascii=False))
        else:
            print(f"PS4 Kit {info['kit_commit']} — inventaire vérifié")
            print(f"Export : {args.sdk}")
            print(f"Manifeste : {info['manifest_sha256']}")
            print(f"{info['file_count']} fichiers · {len(info['static_archives'])} archives statiques · "
                  f"{len(info['link_modules'])} modules de liaison")
            print("Taille logique SDK, manifeste compris : " + format_bytes(info["logical_bytes"]))
            print("En-têtes Kit : " + ", ".join(info["public_headers"]))
            print("Cibles CMake déclarées : " + (", ".join(info["cmake_targets_declared"]) or "aucune"))
            if args.find is not None:
                print(f"Recherche locale par nom de famille : {args.find}")
                if not any(layouts.values()):
                    print("Aucune famille correspondante ; aucun paquet recherché en ligne.")
            for provider in info["optional_providers"]:
                print(f"Fournisseur actif {provider['family']} — {provider['file_count']} fichiers vérifiés · "
                      + format_bytes(provider["logical_bytes"]))
                for package in provider["packages"]:
                    identity = {"matches":"SDK identique", "additive":"SDK compatible par ajout attesté",
                                "differs":"SDK différent, compatibilité à établir",
                                "not_recorded":"identité SDK non enregistrée", "relink_required":"archive conservée, nouveau lien requis"}[package["sdk_identity"]]
                    qualification=provider["consumer_qualification"].get(package["profile"],{})
                    if qualification.get("state")=="qualified":
                        if package["sdk_identity"]=="differs":
                            identity = "SDK de fabrication différent, consommation attestée"
                        else:
                            identity += " · consommation attestée"
                    elif qualification.get("state")=="refused":
                        identity += " · consommation refusée"
                        if not args.all_providers:
                            print("    "+qualification["error"])
                    version = package["version"] or "(version non déclarée)"
                    if package["version_source"] == "pkg_config":
                        version += " (pkg-config)"
                    print(f"  {package['profile']} · {package['name']} {version} · {identity}")
                    if not args.all_providers:
                        print("    Préfixe : " + package["prefix"])
                        print("    Taille logique : " + format_bytes(package["logical_bytes"]))
                        for config in package["cmake_config_files"]:
                            print("    CMake : " + config)
                        for module, path in package["pkg_config_files"].items():
                            print(f"    pkg-config {module} : {path}")
                    if package["version"] is None and package["pkg_config_versions"]:
                        detail = ", ".join(f"{key}={value or 'non résolue'}"
                                           for key, value in package["pkg_config_versions"].items())
                        print("    Versions déclarées : " + detail)
            if discovery:
                unmanaged = info["provider_families_without_active"]
                print(f"Familles sans préfixe active ({len(unmanaged)}, contenu non vérifié) : "
                      + (", ".join(unmanaged) or "aucune"))
                if args.all_providers:
                    total = info["active_logical_bytes"]
                    print("Total SDK + fournisseurs actifs : " + (format_bytes(total) if total is not None else "incomplet"))
            for error in errors:
                print(f"Fournisseur refusé {error['family']} : {error['error']}")
            print("Exécution matérielle : non effectuée. Utiliser --json pour l'inventaire complet.")
        if errors:
            raise SystemExit(1)
    except (OSError, KeyError, TypeError, ValueError) as error:
        parser.exit(1, f"Consultation SDK refusée : {error}\n")


if __name__ == "__main__":
    main()
