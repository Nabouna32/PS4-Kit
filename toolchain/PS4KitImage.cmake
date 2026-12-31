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

if(WEBP_ARCHIVE)
  include("${CMAKE_CURRENT_LIST_DIR}/PS4KitWebP.cmake")
  target_compile_definitions(ps4kit_image PRIVATE LOAD_WEBP)
  # SDL 2.0.9 names packed XBGR 8:8:8:8 (24 bits in 4 bytes) BGR888.
  file(STRINGS "${_image_sdl_include}/SDL_pixels.h" _xbgr
    REGEX "SDL_PIXELFORMAT_XBGR8888[ \t]*=")
  if(NOT _xbgr)
    set_property(SOURCE "${_image}/src/IMG_webp.c" APPEND PROPERTY
      COMPILE_DEFINITIONS SDL_PIXELFORMAT_XBGR8888=SDL_PIXELFORMAT_BGR888)
  endif()
  target_link_libraries(ps4kit_image PUBLIC PS4Kit::WebP)
endif()
