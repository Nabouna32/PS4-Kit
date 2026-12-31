#!/usr/bin/env python3
"""Exécuter le contrat hôte avec les seuls types Vulkan nécessaires."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parent
types = """
#include <stdint.h>
#define VKAPI_ATTR
#define VKAPI_CALL
typedef void *VkInstance;
typedef int VkResult;
typedef struct { char name[256]; } VkLayerProperties;
typedef void (*PFN_vkVoidFunction)(void);
typedef VkResult (*PFN_vkEnumerateInstanceLayerProperties)(uint32_t *, VkLayerProperties *);
enum { VK_SUCCESS = 0, VK_ERROR_INITIALIZATION_FAILED = -3 };
"""
with tempfile.TemporaryDirectory() as directory:
    tmp = Path(directory)
    (tmp / "vulkan").mkdir()
    (tmp / "vulkan/vulkan_core.h").write_text(types)
    binary = tmp / "test"
    subprocess.run(["cc", "-D_GNU_SOURCE", "-std=c11", "-Wall", "-Wextra", "-Werror",
                    "-fsanitize=undefined", "-fno-sanitize-recover=all", "-I", tmp,
                    root/"compat.c", root/"test.c", "-o", binary], check=True)
    subprocess.run([binary], check=True, timeout=15)
print("Budget mémoire et ICD statique vérifiés")
