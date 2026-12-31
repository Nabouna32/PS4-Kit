# SPDX-License-Identifier: MIT
if(NOT TARGET ModPlug::modplug)
  get_filename_component(_modplug_prefix "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
  add_library(ModPlug::modplug STATIC IMPORTED)
  set_target_properties(ModPlug::modplug PROPERTIES
    IMPORTED_LOCATION "${_modplug_prefix}/lib/libmodplug.a"
    IMPORTED_LINK_INTERFACE_LANGUAGES "CXX"
    INTERFACE_INCLUDE_DIRECTORIES "${_modplug_prefix}/include"
    INTERFACE_COMPILE_DEFINITIONS "MODPLUG_STATIC"
    INTERFACE_LINK_LIBRARIES "m")
  unset(_modplug_prefix)
endif()
