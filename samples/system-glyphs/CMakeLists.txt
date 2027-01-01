# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.24)
project(system_glyphs LANGUAGES C CXX)
if(NOT IS_ABSOLUTE "${FREETYPE_PREFIX}")
  message(FATAL_ERROR "FREETYPE_PREFIX absolu requis")
endif()
find_package(Freetype 2.15.0 EXACT CONFIG REQUIRED PATHS "${FREETYPE_PREFIX}"
  NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(system-glyphs main.c)
target_compile_features(system-glyphs PRIVATE c_std_11)
target_compile_options(system-glyphs PRIVATE -Wall -Wextra -Werror)
target_link_libraries(system-glyphs PRIVATE Freetype::Freetype)

add_executable(system-glyph-atlas atlas.cpp)
target_compile_features(system-glyph-atlas PRIVATE cxx_std_20)
set_source_files_properties(atlas.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-Wno-unused-function")
target_link_libraries(system-glyph-atlas PRIVATE Freetype::Freetype)
ps4_kit_link_mesa(system-glyph-atlas)

add_executable(system-glyph-buttons atlas.cpp)
target_compile_features(system-glyph-buttons PRIVATE cxx_std_20)
target_compile_definitions(system-glyph-buttons PRIVATE PS4_KIT_BUTTON_CANDIDATES)
target_link_libraries(system-glyph-buttons PRIVATE Freetype::Freetype)
ps4_kit_link_mesa(system-glyph-buttons)
