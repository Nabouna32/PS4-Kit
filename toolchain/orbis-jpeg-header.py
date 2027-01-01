#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Corriger le nom d'un type JPEG déjà déclaré par OpenOrbis 0.5.4."""
import hashlib

SOURCE_SHA256 = "a4e9428719d14ece381c938569e0ed84e8f63c15adf5c0d6414c315f4d0d660e"
TYPES_SHA256 = "4e4739df4e9dfd743710ff8deeeb6f3a2583ffd174662a5ecd996c3609e58ebc"
OUTPUT_SHA256 = "5cc55bbd7f48a1e47ef7a4d91e54551d1058ae350683c7cb4a0a7b065d133e70"
OLD = b"OrbisJpgEncOutputInfo"
NEW = b"OrbisJpegEncOutputInfo"


def replace_typo(header):
    if header.count(OLD) != 1 or NEW in header:
        raise ValueError("Nom du type JPEG inattendu")
    return header.replace(OLD, NEW)


def adapt(header, types):
    if hashlib.sha256(header).hexdigest() != SOURCE_SHA256:
        raise ValueError("Source OpenOrbis JPEG non reconnue")
    if hashlib.sha256(types).hexdigest() != TYPES_SHA256:
        raise ValueError("Types natifs JPEG non reconnus")
    result=replace_typo(header)
    if hashlib.sha256(result).hexdigest()!=OUTPUT_SHA256:
        raise ValueError("Identité de l'en-tête JPEG corrigé divergente")
    return result
