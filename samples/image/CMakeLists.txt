# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.22)
project(kit_image C CXX)
include(../../toolchain/PS4KitImage.cmake)
add_executable(probe-c main.c)
target_link_libraries(probe-c PRIVATE PS4Kit::SDL2_image)
add_executable(probe-cpp main.cpp)
target_compile_features(probe-cpp PRIVATE cxx_std_20)
target_link_libraries(probe-cpp PRIVATE PS4Kit::SDL2_image)
