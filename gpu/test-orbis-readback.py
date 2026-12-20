#!/usr/bin/env python3
"""Exercise the prepared Mesa selector and the Orbis-only assignment on host."""
from pathlib import Path
import subprocess
import sys
import tempfile

wsi = Path(sys.argv[1]) / "src/vulkan/wsi"
common = (wsi / "wsi_common.c").read_text()
headless = (wsi / "wsi_common_headless.c").read_text()


def function(text, signature):
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2]


selector = function(common, "uint32_t\nwsi_select_memory_type(")
readback = function(headless, "static uint32_t\norbis_readback_type(")
start = headless.index("   if (native && chain->base.blit.type == WSI_SWAPCHAIN_BUFFER_BLIT)")
end = headless.index(";", start) + 1
assignment = headless[start:end]
assert end < headless.index("wsi_create_image(", end - len(assignment))
code = r"""
#include <stdint.h>
#include <assert.h>
#include <stdlib.h>
typedef uint32_t VkMemoryPropertyFlags;
typedef struct { uint32_t propertyFlags; } VkMemoryType;
struct wsi_device { struct { VkMemoryType memoryTypes[4]; } memory_props; };
#define VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT 1u
#define VK_MEMORY_PROPERTY_HOST_COHERENT_BIT 4u
#define VK_MEMORY_PROPERTY_HOST_CACHED_BIT 8u
#define u_foreach_bit(t, mask) for(unsigned t=0;t<4;t++) if ((mask)&(1u<<t))
#define UNREACHABLE(message) abort()
#define WSI_SWAPCHAIN_BUFFER_BLIT 1
""" + selector + "\n" + readback + r"""
int main(void) {
   struct wsi_device dev = {0};
   dev.memory_props.memoryTypes[0].propertyFlags = 4;
   dev.memory_props.memoryTypes[1].propertyFlags = 8;
   dev.memory_props.memoryTypes[2].propertyFlags = 12;
   dev.memory_props.memoryTypes[3].propertyFlags = 4;
   assert(orbis_readback_type(&dev, 15) == 2);
   assert(orbis_readback_type(&dev, 3) == 0);
   assert(orbis_readback_type(&dev, 10) == 3);
   for (int native=0; native<=1; native++) for (int blit=0; blit<=1; blit++) {
      struct {struct {struct {int type;} blit;
         struct {uint32_t (*select_blit_dst_memory_type)(const struct wsi_device*,uint32_t);}
         image_info;} base;} storage = {0}, *chain = &storage;
      chain->base.blit.type = blit;
""" + assignment + r"""
      assert(chain->base.image_info.select_blit_dst_memory_type ==
             (native && blit ? orbis_readback_type : NULL));
   }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "readback"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-x", "c",
                    "-", "-o", exe], input=code, text=True, check=True)
    subprocess.run([exe], check=True)
print("PASS: cached, coherent fallback, mask and four surface/blit combinations")
