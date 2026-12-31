# SPDX-License-Identifier: MIT
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/PS4KitSDL2.cmake")
ps4_kit_select_sdl2(_ttf_sdl_include _ttf_sdl_link _ttf_sdl_main)
if(NOT _ttf_sdl_link STREQUAL "SDL2::SDL2-static")
  message(FATAL_ERROR "SDL2_ttf 2.24.0 nécessite un fournisseur SDL2 moderne")
endif()
if(NOT IS_ABSOLUTE "${SDL_TTF_ARCHIVE}" OR NOT IS_ABSOLUTE "${FREETYPE_PREFIX}")
  message(FATAL_ERROR "SDL_TTF_ARCHIVE et FREETYPE_PREFIX absolus requis")
endif()
if(DEFINED FREETYPE_FEATURE_PROFILE AND NOT FREETYPE_FEATURE_PROFILE STREQUAL "rich-final")
  message(FATAL_ERROR "SDL2_ttf nécessite la paire FreeType/HarfBuzz finale")
endif()
set(FREETYPE_FEATURE_PROFILE rich-final)
find_package(Freetype 2.15.0 EXACT CONFIG REQUIRED PATHS "${FREETYPE_PREFIX}" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
if(NOT TARGET harfbuzz::harfbuzz)
  message(FATAL_ERROR "HarfBuzz du fournisseur FreeType final absent")
endif()
get_target_property(_ttf_ft Freetype::Freetype IMPORTED_LOCATION)
get_target_property(_ttf_hb harfbuzz::harfbuzz IMPORTED_LOCATION)
if(NOT _ttf_ft STREQUAL "${FREETYPE_PREFIX}/lib/libfreetype.a" OR
   NOT _ttf_hb STREQUAL "${FREETYPE_HARFBUZZ_ROOT}/lib/libharfbuzz.a")
  message(FATAL_ERROR "Fournisseur de polices différent de la paire sélectionnée")
endif()

find_program(_ttf_python python3 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(_ttf "${CMAKE_BINARY_DIR}/PS4Kit/SDL2_ttf-2.24.0")
execute_process(COMMAND "${_ttf_python}" -B "${CMAKE_CURRENT_LIST_DIR}/prepare-ttf.py"
  "${SDL_TTF_ARCHIVE}" "${_ttf}" RESULT_VARIABLE rc OUTPUT_VARIABLE result ERROR_VARIABLE error)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "Préparation SDL2_ttf refusée : ${error}${result}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${SDL_TTF_ARCHIVE}" "${CMAKE_CURRENT_LIST_DIR}/prepare-ttf.py"
  "${CMAKE_CURRENT_LIST_DIR}/ttf.lock.json" "${CMAKE_CURRENT_LIST_DIR}/install-port.py"
  "${_ttf}/SDL_ttf.c" "${_ttf}/SDL_ttf.h" "${_ttf}/LICENSE.txt")
add_library(ps4kit_ttf STATIC "${_ttf}/SDL_ttf.c")
add_library(PS4Kit::SDL2_ttf ALIAS ps4kit_ttf)
target_include_directories(ps4kit_ttf PUBLIC "${_ttf}" "${_ttf_sdl_include}")
target_compile_definitions(ps4kit_ttf PRIVATE BUILD_SDL SDL_BUILD_MAJOR_VERSION=2
  SDL_BUILD_MINOR_VERSION=24 SDL_BUILD_MICRO_VERSION=0 TTF_USE_HARFBUZZ=1)
target_link_libraries(ps4kit_ttf PUBLIC ${_ttf_sdl_link} Freetype::Freetype harfbuzz::harfbuzz)
configure_file("${_ttf}/LICENSE.txt" "${CMAKE_BINARY_DIR}/licenses/SDL2_ttf.txt" COPYONLY)
