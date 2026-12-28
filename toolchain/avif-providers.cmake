# SPDX-License-Identifier: MIT
# Injecte les fournisseurs externes qualifiés après project(libavif).
find_package(dav1d 1.5.5 EXACT CONFIG REQUIRED PATHS "${AVIF_DAV1D_ROOT}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
function(_avif_build_check target root name)
  get_target_property(selected "${target}" IMPORTED_LOCATION)
  get_filename_component(selected "${selected}" REALPATH)
  get_filename_component(expected "${root}/lib/lib${name}.a" REALPATH)
  if(NOT selected STREQUAL expected)
    message(FATAL_ERROR "Fournisseur libavif concurrent : ${name}")
  endif()
endfunction()
_avif_build_check(dav1d::dav1d "${AVIF_DAV1D_ROOT}" dav1d)
if(AVIF_CODEC_AOM STREQUAL "SYSTEM")
  find_package(AOM 3.15.3 EXACT CONFIG REQUIRED PATHS "${AVIF_AOM_ROOT}"
               NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
  _avif_build_check(AOM::aom "${AVIF_AOM_ROOT}" aom)
  if(TARGET aom)
    message(FATAL_ERROR "Fournisseur AOM concurrent")
  endif()
  add_library(aom ALIAS AOM::aom)
endif()
