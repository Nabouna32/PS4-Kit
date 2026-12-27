# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.22)
project(kit_freetype C CXX)
include(../../toolchain/PS4KitFreeType.cmake)
add_executable(probe-c main.c)
add_executable(probe-cpp main.cpp)
target_compile_features(probe-cpp PRIVATE cxx_std_20)
target_link_libraries(probe-c PRIVATE PS4Kit::FreeType)
target_link_libraries(probe-cpp PRIVATE PS4Kit::FreeType)
