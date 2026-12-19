# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.24)
project(hello_ps4 LANGUAGES C CXX)
find_package(PS4Kit CONFIG REQUIRED)
add_executable(hello main.cpp message.c)
target_compile_features(hello PRIVATE c_std_11 cxx_std_17)
target_compile_options(hello PRIVATE -Wall -Wextra -Werror)

option(TEST_GRAPHICS "Link the PS4 Kit EGL probe" OFF)
if(TEST_GRAPHICS)
  add_executable(egl_probe ../../gpu/egl-probe.c)
  target_link_libraries(egl_probe PRIVATE PS4Kit::Graphics)
endif()
