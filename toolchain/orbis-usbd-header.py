#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Relier les déclarations Usbd aux types OpenOrbis 0.5.4 déjà présents."""
import hashlib

SOURCE_SHA256 = "7e81333735bf4ea8a29e4daa63c0dca7351336ce46f6847b92b6488ba7fdb0ca"
TYPES_SHA256 = "fcdeb22434363429e98bd1c49151289eb963215914879a0c1b8be78f25f41360"
OUTPUT_SHA256 = "0486495af78234c1585c6dd6ed34a1b3df392a65c713be63bc35ca36efb28650"
OLD = b"#include <libusb.h>"
NEW = (b"#include <orbis/_types/libusb.h>\n\n"
       b"// The OpenOrbis native declarations use an opaque control setup.\n"
       b"struct libusb_control_setup;")


def replace_include(header):
    if header.count(OLD) != 1 or NEW in header:
        raise ValueError("Inclusion Usbd inattendue")
    return header.replace(OLD, NEW)


def adapt(header, types):
    if hashlib.sha256(header).hexdigest() != SOURCE_SHA256:
        raise ValueError("Source OpenOrbis Usbd non reconnue")
    if hashlib.sha256(types).hexdigest() != TYPES_SHA256:
        raise ValueError("Types natifs Usbd non reconnus")
    result = replace_include(header)
    if hashlib.sha256(result).hexdigest() != OUTPUT_SHA256:
        raise ValueError("Identité de l'en-tête Usbd corrigé divergente")
    return result
