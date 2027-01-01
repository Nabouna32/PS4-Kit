#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Réparer les noms de balises C de l'en-tête Mono historique, sans ABI nouvelle."""
import hashlib
import re

SOURCE_SHA256 = "52cf03c05796ef55319209222da1bc27ae8629a9c7966b03e73191d22ba8f203"
OUTPUT_SHA256 = "bda0977d1ad45953d5291f1583dee973b3d09e73befd7f692bf5818c361aca05"
GUARD = b"#define _SCE_MONO_VM_H_\n"


def tags(raw, *, complete=False):
    end = rb"\{" if complete else rb"(?:;|\{)"
    return tuple(dict.fromkeys(re.findall(rb"^struct[ \t]+(Mono\w+)[ \t]*" + end, raw, re.M)))


def alias_block(raw):
    names = tags(raw)
    if not names or raw.count(GUARD) != 1:
        raise ValueError("Balises ou garde Mono absentes")
    return (b"#ifndef __cplusplus\n" +
            b"".join(b"typedef struct " + name + b" " + name + b";\n" for name in names) +
            b"#endif\n")


def insert_aliases(raw):
    return raw.replace(GUARD, GUARD + alias_block(raw), 1)


def adapt(raw):
    if hashlib.sha256(raw).hexdigest() != SOURCE_SHA256:
        raise ValueError("Source Mono différente de OpenOrbis 0.5.4")
    if len(tags(raw)) != 32 or len(tags(raw, complete=True)) != 14:
        raise ValueError("Inventaire des balises Mono différent")
    result = insert_aliases(raw)
    if hashlib.sha256(result).hexdigest() != OUTPUT_SHA256:
        raise ValueError("Résultat Mono différent")
    return result
