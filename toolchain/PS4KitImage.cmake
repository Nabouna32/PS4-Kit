# SPDX-License-Identifier: MIT
include_guard(GLOBAL)

if(NOT IS_ABSOLUTE "${SDL_IMAGE_ARCHIVE}")
  message(FATAL_ERROR "SDL_IMAGE_ARCHIVE doit être un chemin absolu")
endif()
if(NOT DEFINED PS4_KIT_ROOT OR NOT IS_DIRECTORY "${PS4_KIT_ROOT}")
  message(FATAL_ERROR "PS4_KIT_ROOT absent : utiliser le toolchain PS4 Kit")
endif()

set(_lock "${CMAKE_CURRENT_LIST_DIR}/image.lock.json")
file(READ "${_lock}" _lock_json)
string(JSON _image_component GET "${_lock_json}" component)
string(JSON _image_version GET "${_lock_json}" version)
string(JSON _minimum_sdl_version GET "${_lock_json}" minimum_sdl_version)
include("${CMAKE_CURRENT_LIST_DIR}/PS4KitSDL2.cmake")
ps4_kit_select_sdl2(_image_sdl_include _image_sdl_link _image_sdl_main)
set(_sdl_version_header "${_image_sdl_include}/SDL_version.h")
if(NOT EXISTS "${_sdl_version_header}")
  message(FATAL_ERROR "En-tête SDL_version.h absent de l’export PS4 Kit")
endif()
file(READ "${_sdl_version_header}" _sdl_version_content)
foreach(_part MAJOR_VERSION MINOR_VERSION PATCHLEVEL)
  string(REGEX MATCH "#define SDL_${_part}[ \t]+([0-9]+)" _match "${_sdl_version_content}")
  if(NOT _match)
    message(FATAL_ERROR "Version SDL illisible : SDL_${_part}")
  endif()
  set(_sdl_${_part} "${CMAKE_MATCH_1}")
endforeach()
set(_sdl_version "${_sdl_MAJOR_VERSION}.${_sdl_MINOR_VERSION}.${_sdl_PATCHLEVEL}")
if(_sdl_version VERSION_LESS _minimum_sdl_version)
  message(FATAL_ERROR "SDL2_image ${_image_version} exige SDL >= ${_minimum_sdl_version}, export courant : ${_sdl_version}")
endif()

find_program(_image_python python3 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(_image "${CMAKE_BINARY_DIR}/PS4Kit/${_image_component}-${_image_version}")
set(_recipe "${CMAKE_CURRENT_LIST_DIR}/prepare-image.py")
execute_process(
  COMMAND "${_image_python}" -B "${_recipe}" "${SDL_IMAGE_ARCHIVE}" "${_image}"
  RESULT_VARIABLE rc
  OUTPUT_VARIABLE sources
  ERROR_VARIABLE error
  OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "Préparation SDL2_image refusée : ${error}${sources}")
endif()

file(GLOB_RECURSE inputs "${_image}/*")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${SDL_IMAGE_ARCHIVE}" "${_recipe}" "${_lock}"
  "${CMAKE_CURRENT_LIST_DIR}/install-port.py" ${inputs})

add_library(ps4kit_image STATIC ${sources})
add_library(PS4Kit::SDL2_image ALIAS ps4kit_image)
target_include_directories(ps4kit_image
  PUBLIC "${_image}/include" "${_image_sdl_include}"
  PRIVATE "${_image}/src"
)
target_compile_definitions(ps4kit_image PRIVATE
  USE_STBIMAGE
  LOAD_BMP LOAD_GIF LOAD_JPG LOAD_LBM LOAD_PCX LOAD_PNG LOAD_PNM
  LOAD_QOI LOAD_SVG LOAD_TGA LOAD_XCF LOAD_XPM LOAD_XV
)
target_link_libraries(ps4kit_image PUBLIC
  ${_image_sdl_link}
)
configure_file("${_image}/LICENSE.txt"
  "${CMAKE_BINARY_DIR}/licenses/SDL2_image.txt" COPYONLY)

option(SDL_IMAGE_WEBP "Activer WebP avec le fournisseur Kit" OFF)
if(SDL_IMAGE_WEBP AND WEBP_ARCHIVE)
  message(FATAL_ERROR "Choisir WebP Kit actif ou WEBP_ARCHIVE, pas les deux")
endif()
if(SDL_IMAGE_WEBP)
  if(NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|Release)$")
    message(FATAL_ERROR "SDL2_image WebP exige Debug ou Release")
  endif()
  string(TOLOWER "${CMAKE_BUILD_TYPE}" _webp_mode)
  set(_webp_helper "${CMAKE_CURRENT_LIST_DIR}/image-webp-provider.py")
  set(_webp_args)
  if(DEFINED SDL_IMAGE_WEBP_PREFIX)
    list(APPEND _webp_args --prefix "${SDL_IMAGE_WEBP_PREFIX}")
  endif()
  execute_process(COMMAND "${_image_python}" -B "${_webp_helper}" "${PS4_KIT_ROOT}" "${_webp_mode}" ${_webp_args}
    RESULT_VARIABLE _webp_rc OUTPUT_VARIABLE _webp_json ERROR_VARIABLE _webp_error)
  if(NOT _webp_rc STREQUAL "0")
    message(FATAL_ERROR "Fournisseur WebP refusé : ${_webp_error}")
  endif()
  string(JSON _webp_prefix GET "${_webp_json}" prefix)
  find_package(WebP 1.6.0 EXACT CONFIG REQUIRED
    PATHS "${_webp_prefix}/share/WebP/cmake" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
  string(TOUPPER "${_webp_mode}" _webp_config)
  foreach(_lib webp webpdemux sharpyuv)
    get_target_property(_archive WebP::${_lib} IMPORTED_LOCATION_${_webp_config})
    if(NOT _archive STREQUAL "${_webp_prefix}/lib/lib${_lib}.a")
      message(FATAL_ERROR "Archive WebP hors préfixe attesté : ${_lib}")
    endif()
  endforeach()
  string(JSON _count LENGTH "${_webp_json}" inputs)
  math(EXPR _last "${_count}-1")
  set(_webp_inputs)
  foreach(_i RANGE ${_last})
    string(JSON _file GET "${_webp_json}" inputs ${_i})
    list(APPEND _webp_inputs "${_file}")
  endforeach()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_webp_helper}" "${CMAKE_CURRENT_LIST_DIR}/webp-consumption.lock.json"
    "${CMAKE_CURRENT_LIST_DIR}/libwebp.lock.json" "${CMAKE_CURRENT_LIST_DIR}/avc-sdk-compatibility.json" ${_webp_inputs})
  target_link_libraries(ps4kit_image PUBLIC WebP::webpdemux WebP::webp)
  foreach(notice COPYING PATENTS AUTHORS)
    configure_file("${_webp_prefix}/share/licenses/libwebp/${notice}"
      "${CMAKE_CURRENT_BINARY_DIR}/licenses/webp/${notice}" COPYONLY)
  endforeach()
elseif(WEBP_ARCHIVE)
  include("${CMAKE_CURRENT_LIST_DIR}/PS4KitWebP.cmake")
  target_link_libraries(ps4kit_image PUBLIC PS4Kit::WebP)
endif()
if(SDL_IMAGE_WEBP OR WEBP_ARCHIVE)
  target_compile_definitions(ps4kit_image PRIVATE LOAD_WEBP)
  # SDL 2.0.9 names packed XBGR 8:8:8:8 (24 bits in 4 bytes) BGR888.
  file(STRINGS "${_image_sdl_include}/SDL_pixels.h" _xbgr
    REGEX "SDL_PIXELFORMAT_XBGR8888[ \t]*=")
  if(NOT _xbgr)
    set_property(SOURCE "${_image}/src/IMG_webp.c" APPEND PROPERTY
      COMPILE_DEFINITIONS SDL_PIXELFORMAT_XBGR8888=SDL_PIXELFORMAT_BGR888)
  endif()
endif()

# Le backend officiel JPEG XL utilise la fermeture statique déjà qualifiée.
option(SDL_IMAGE_JXL "Activer JPEG XL avec libjxl du Kit" OFF)
if(SDL_IMAGE_JXL)
  if(NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|Release)$")
    message(FATAL_ERROR "SDL2_image JXL exige Debug ou Release")
  endif()
  string(TOLOWER "${CMAKE_BUILD_TYPE}" _jxl_mode)
  set(_jxl_helper "${CMAKE_CURRENT_LIST_DIR}/image-jxl-flags.py")
  execute_process(COMMAND "${_image_python}" -B "${_jxl_helper}" "${PS4_KIT_ROOT}" "${_jxl_mode}"
    RESULT_VARIABLE _jxl_rc OUTPUT_VARIABLE _jxl_json ERROR_VARIABLE _jxl_error)
  if(NOT _jxl_rc STREQUAL "0")
    message(FATAL_ERROR "Fournisseur JXL refusé : ${_jxl_error}")
  endif()
  foreach(_field cflags libs inputs)
    string(JSON _count LENGTH "${_jxl_json}" "${_field}")
    if(_count LESS 1)
      message(FATAL_ERROR "Fermeture JXL vide : ${_field}")
    endif()
    math(EXPR _last "${_count}-1")
    set(_jxl_${_field})
    foreach(_i RANGE ${_last})
      string(JSON _flag GET "${_jxl_json}" "${_field}" ${_i})
      list(APPEND _jxl_${_field} "${_flag}")
    endforeach()
  endforeach()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_jxl_helper}" "${CMAKE_CURRENT_LIST_DIR}/qualify-libjxl-consumer.py"
    "${CMAKE_CURRENT_LIST_DIR}/libjxl.lock.json" ${_jxl_inputs})
  target_compile_definitions(ps4kit_image PRIVATE LOAD_JXL)
  target_compile_options(ps4kit_image PUBLIC ${_jxl_cflags})
  target_link_libraries(ps4kit_image PUBLIC ${_jxl_libs})
endif()

# Libavif decode + dav1d, aucun encodeur AOM requis pour SDL2_image.
option(SDL_IMAGE_AVIF "Activer la lecture AVIF avec le Kit" OFF)
if(SDL_IMAGE_AVIF)
  if(NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|Release)$")
    message(FATAL_ERROR "SDL2_image AVIF exige Debug ou Release")
  endif()
  string(TOLOWER "${CMAKE_BUILD_TYPE}" _avif_mode)
  set(_avif_helper "${CMAKE_CURRENT_LIST_DIR}/image-avif-provider.py")
  set(_avif_args)
  if(DEFINED SDL_IMAGE_AVIF_PREFIX)
    list(APPEND _avif_args --prefix "${SDL_IMAGE_AVIF_PREFIX}")
  endif()
  execute_process(COMMAND "${_image_python}" -B "${_avif_helper}" "${PS4_KIT_ROOT}" "${_avif_mode}" ${_avif_args}
    RESULT_VARIABLE _avif_rc OUTPUT_VARIABLE _avif_json ERROR_VARIABLE _avif_error)
  if(NOT _avif_rc STREQUAL "0")
    message(FATAL_ERROR "Fournisseur AVIF refusé : ${_avif_error}")
  endif()
  string(JSON _avif_prefix GET "${_avif_json}" avif)
  string(JSON AVIF_DAV1D_ROOT GET "${_avif_json}" dav1d)
  set(AVIF_FEATURE_PROFILE decode)
  if(AVIF_AOM_ROOT)
    message(FATAL_ERROR "SDL2_image AVIF decode refuse AOM")
  endif()
  find_package(libavif 1.4.2 EXACT CONFIG REQUIRED
    PATHS "${_avif_prefix}/lib/cmake/libavif" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
  get_target_property(_avif_archive avif IMPORTED_LOCATION)
  if(NOT _avif_archive STREQUAL "${_avif_prefix}/lib/libavif.a")
    message(FATAL_ERROR "Fournisseur AVIF différent du préfixe attesté")
  endif()
  string(JSON _count LENGTH "${_avif_json}" inputs)
  math(EXPR _last "${_count}-1")
  set(_avif_inputs)
  foreach(_i RANGE ${_last})
    string(JSON _file GET "${_avif_json}" inputs ${_i})
    list(APPEND _avif_inputs "${_file}")
  endforeach()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_avif_helper}" "${CMAKE_CURRENT_LIST_DIR}/avif-decode-consumption.lock.json"
    "${CMAKE_CURRENT_LIST_DIR}/libavif.lock.json" ${_avif_inputs})
  target_compile_definitions(ps4kit_image PRIVATE LOAD_AVIF)
  target_link_libraries(ps4kit_image PUBLIC avif)
endif()
# Le backend TIFF utilise le profil core reconstruit avec les fournisseurs actifs.
option(SDL_IMAGE_TIFF "Activer TIFF avec le fournisseur Kit" OFF)
if(SDL_IMAGE_TIFF)
  if(NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|Release)$")
    message(FATAL_ERROR "SDL2_image TIFF exige Debug ou Release")
  endif()
  if(DEFINED TIFF_FEATURE_PROFILE AND NOT TIFF_FEATURE_PROFILE STREQUAL "core")
    message(FATAL_ERROR "SDL2_image TIFF exige le profil core qualifié")
  endif()
  string(TOLOWER "${CMAKE_BUILD_TYPE}" _tiff_mode)
  set(_tiff_helper "${CMAKE_CURRENT_LIST_DIR}/image-tiff-provider.py")
  set(_tiff_args)
  if(DEFINED SDL_IMAGE_TIFF_PREFIX)
    list(APPEND _tiff_args --prefix "${SDL_IMAGE_TIFF_PREFIX}")
  endif()
  execute_process(COMMAND "${_image_python}" -B "${_tiff_helper}" "${PS4_KIT_ROOT}" "${_tiff_mode}" ${_tiff_args}
    RESULT_VARIABLE _tiff_rc OUTPUT_VARIABLE _tiff_json ERROR_VARIABLE _tiff_error)
  if(NOT _tiff_rc STREQUAL "0")
    message(FATAL_ERROR "Fournisseur TIFF refusé : ${_tiff_error}")
  endif()
  string(JSON _tiff_prefix GET "${_tiff_json}" prefix)
  string(JSON TIFF_XZ_ROOT GET "${_tiff_json}" roots xz)
  string(JSON TIFF_ZSTD_ROOT GET "${_tiff_json}" roots zstd)
  string(JSON TIFF_JPEG_ROOT GET "${_tiff_json}" roots libjpeg-turbo)
  string(JSON TIFF_WEBP_ROOT GET "${_tiff_json}" roots libwebp)
  set(TIFF_ZLIB_ROOT "${PS4_KIT_ROOT}")
  set(TIFF_FEATURE_PROFILE core)
  find_package(TIFF 4.7.2 EXACT CONFIG REQUIRED PATHS "${_tiff_prefix}/lib/cmake/tiff"
    NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
  string(TOUPPER "${_tiff_mode}" _tiff_config)
  get_target_property(_archive TIFF::tiff IMPORTED_LOCATION_${_tiff_config})
  if(NOT _archive STREQUAL "${_tiff_prefix}/lib/libtiff.a")
    message(FATAL_ERROR "Archive TIFF hors préfixe attesté")
  endif()
  string(JSON _count LENGTH "${_tiff_json}" inputs)
  math(EXPR _last "${_count}-1")
  set(_tiff_inputs)
  foreach(_i RANGE ${_last})
    string(JSON _file GET "${_tiff_json}" inputs ${_i})
    list(APPEND _tiff_inputs "${_file}")
  endforeach()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_tiff_helper}" "${CMAKE_CURRENT_LIST_DIR}/tiff-active-providers.py"
    "${CMAKE_CURRENT_LIST_DIR}/libtiff-active-providers.json"
    "${CMAKE_CURRENT_LIST_DIR}/libtiff-active-artifacts.json"
    "${CMAKE_CURRENT_LIST_DIR}/libtiff.lock.json" ${_tiff_inputs})
  target_compile_definitions(ps4kit_image PRIVATE LOAD_TIF)
  target_link_libraries(ps4kit_image PUBLIC TIFF::TIFF)
  configure_file("${_tiff_prefix}/share/licenses/libtiff/LICENSE.md"
    "${CMAKE_CURRENT_BINARY_DIR}/licenses/libtiff/LICENSE.md" COPYONLY)
endif()
