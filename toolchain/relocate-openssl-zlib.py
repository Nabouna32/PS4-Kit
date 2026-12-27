#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relocaliser OpenSSL tout en fixant l'identité de son zlib statique."""
import re
import sys
from pathlib import Path

prefix, zlib, mode, identity = sys.argv[1:]
prefix = Path(prefix)
version_line, *hash_lines = Path(identity).read_text().splitlines()
version = version_line.removeprefix("version ")
if not re.fullmatch(r"[0-9]+(?:\.[0-9]+)+", version):
    raise ValueError("Version zlib invalide")
hashes = {path: sha for sha, path in (line.split() for line in hash_lines)}
if set(hashes) != {"lib/libz.a", "include/zlib.h", "include/zconf.h"}:
    raise ValueError("Identité zlib incomplète")
for sha in hashes.values():
    if not re.fullmatch(r"[0-9a-f]{64}", sha):
        raise ValueError("Empreinte zlib invalide")

expected = ["-lz", "-ldl", "-pthread"] if mode == "host" else ["-lz", "-pthread"]
allowed = (expected, ["-L" + zlib + "/lib", *expected])
private = ["-ldl", "-pthread"] if mode == "host" else ["-pthread", "-lSceNet"]
pc = prefix / "lib/pkgconfig/libcrypto.pc"
content = pc.read_text()
match = re.search(r"^Libs\.private: (.*)$", content, re.M)
if not match or match[1].split() not in allowed:
    raise ValueError("Fermeture privée OpenSSL inattendue")
content = content[:match.start()] + ("Libs.private: " + " ".join(private)
          + "\nRequires.private: zlib = " + version) + content[match.end():]
pc.write_text(content)

config = prefix / "lib/cmake/OpenSSL/OpenSSLConfig.cmake"
content = config.read_text()
match = re.search(r"^  set\(OPENSSL_LIBCRYPTO_DEPENDENCIES (.*)\)$", content, re.M)
if not match or match[1].split() not in allowed:
    raise ValueError("Fermeture CMake OpenSSL inattendue")
verification = f'''  include(CMakeFindDependencyMacro)
  set(ZLIB_USE_STATIC_LIBS TRUE)
  find_dependency(ZLIB {version} EXACT)
  if(NOT TARGET ZLIB::ZLIB)
    message(FATAL_ERROR "Cible ZLIB statique explicite requise")
  endif()
  get_target_property(_ossl_zlib_inc ZLIB::ZLIB INTERFACE_INCLUDE_DIRECTORIES)
  list(LENGTH _ossl_zlib_inc _ossl_zlib_inc_count)
  if(NOT _ossl_zlib_inc_count EQUAL 1)
    message(FATAL_ERROR "En-têtes zlib ambigus")
  endif()
  file(SHA256 "${{_ossl_zlib_inc}}/zlib.h" _ossl_zlib_sha)
  if(NOT _ossl_zlib_sha STREQUAL "{hashes["include/zlib.h"]}")
    message(FATAL_ERROR "zlib.h ne correspond pas au paquet OpenSSL")
  endif()
  file(SHA256 "${{_ossl_zlib_inc}}/zconf.h" _ossl_zlib_sha)
  if(NOT _ossl_zlib_sha STREQUAL "{hashes["include/zconf.h"]}")
    message(FATAL_ERROR "zconf.h ne correspond pas au paquet OpenSSL")
  endif()
  set(_ossl_zlib_archive_found FALSE)
  get_target_property(_ossl_zlib_configs ZLIB::ZLIB IMPORTED_CONFIGURATIONS)
  set(_ossl_zlib_locations IMPORTED_LOCATION)
  foreach(_ossl_cfg IN LISTS _ossl_zlib_configs)
    string(TOUPPER "${{_ossl_cfg}}" _ossl_cfg)
    list(APPEND _ossl_zlib_locations "IMPORTED_LOCATION_${{_ossl_cfg}}")
  endforeach()
  foreach(_ossl_location IN LISTS _ossl_zlib_locations)
    get_target_property(_ossl_zlib_archive ZLIB::ZLIB "${{_ossl_location}}")
    if(_ossl_zlib_archive)
      file(SHA256 "${{_ossl_zlib_archive}}" _ossl_zlib_sha)
      if(NOT _ossl_zlib_sha STREQUAL "{hashes["lib/libz.a"]}")
        message(FATAL_ERROR "Archive zlib différente de la fermeture OpenSSL")
      endif()
      set(_ossl_zlib_archive_found TRUE)
    endif()
  endforeach()
  if(NOT _ossl_zlib_archive_found)
    message(FATAL_ERROR "Archive zlib non résolue")
  endif()
  set(OPENSSL_LIBCRYPTO_DEPENDENCIES ZLIB::ZLIB {" ".join(private)})'''
config.write_text(content[:match.start()] + verification + content[match.end():])
