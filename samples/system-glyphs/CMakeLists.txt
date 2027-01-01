# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.24)
project(system_glyphs LANGUAGES C)
if(NOT IS_ABSOLUTE "${FREETYPE_PREFIX}")
  message(FATAL_ERROR "FREETYPE_PREFIX absolu requis")
endif()
find_package(Freetype 2.15.0 EXACT CONFIG REQUIRED PATHS "${FREETYPE_PREFIX}"
  NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(system-glyphs main.c)
target_compile_features(system-glyphs PRIVATE c_std_11)
target_compile_options(system-glyphs PRIVATE -Wall -Wextra -Werror)
target_link_libraries(system-glyphs PRIVATE Freetype::Freetype)
