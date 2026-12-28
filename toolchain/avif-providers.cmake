# SPDX-License-Identifier: MIT
# Injecte les fournisseurs externes qualifiés après project(libavif).
find_package(dav1d 1.5.5 EXACT CONFIG REQUIRED PATHS "${AVIF_DAV1D_ROOT}"
             NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
if(AVIF_CODEC_AOM STREQUAL "SYSTEM")
  find_package(AOM 3.15.3 EXACT CONFIG REQUIRED PATHS "${AVIF_AOM_ROOT}"
               NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
  if(TARGET aom)
    message(FATAL_ERROR "Fournisseur AOM concurrent")
  endif()
  add_library(aom ALIAS AOM::aom)
endif()
