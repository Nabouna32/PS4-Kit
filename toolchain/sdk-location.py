#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Résoudre le SDK actif de manière uniforme, sans ancienne version de secours."""
import os
from pathlib import Path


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
