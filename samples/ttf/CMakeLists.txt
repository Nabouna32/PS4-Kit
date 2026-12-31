# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.24)
project(kit_ttf C CXX)
include(../../toolchain/PS4KitTTF.cmake)
add_executable(probe-c main.c)
add_executable(probe-cpp main.cpp)
target_link_libraries(probe-c PRIVATE PS4Kit::SDL2_ttf)
target_link_libraries(probe-cpp PRIVATE PS4Kit::SDL2_ttf)
