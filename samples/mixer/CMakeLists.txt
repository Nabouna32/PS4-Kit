# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.22)
project(kit_mixer C)
include(../../toolchain/PS4KitMixer.cmake)
add_executable(probe main.c)
target_link_libraries(probe PRIVATE PS4Kit::SDL2_mixer)
