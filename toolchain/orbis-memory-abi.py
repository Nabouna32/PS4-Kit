#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Correct the two output-pointer declarations in the locked OpenOrbis header."""
import hashlib

SOURCE_SHA256 = "3c9de7af9d0ec7227540fc2defbc5c08e3bcd7693caa6ff8088a125f7b35a4cf"
OUTPUT_SHA256 = "5562f142a4141e3e06f3e7c69c38221bf43a7608b99f559432882153fe41468d"
REPLACEMENTS = (
    (b"int32_t sceKernelAvailableDirectMemorySize(off_t, off_t, size_t, off_t, size_t);",
     b"int32_t sceKernelAvailableDirectMemorySize(off_t, off_t, size_t, off_t *, size_t *);"),
    (b"int32_t sceKernelAvailableFlexibleMemorySize(size_t);",
     b"int32_t sceKernelAvailableFlexibleMemorySize(size_t *);"),
)


def replace_signatures(header):
    for old, new in REPLACEMENTS:
        if header.count(old) != 1 or new in header:
            raise ValueError("Unexpected libkernel capacity declaration")
        header = header.replace(old, new)
    return header


def repair_memory_declarations(header):
    if hashlib.sha256(header).hexdigest() != SOURCE_SHA256:
        raise ValueError("Unrecognized OpenOrbis libkernel.h input")
    result = replace_signatures(header)
    if hashlib.sha256(result).hexdigest() != OUTPUT_SHA256:
        raise ValueError("Unexpected corrected libkernel.h identity")
    return result
