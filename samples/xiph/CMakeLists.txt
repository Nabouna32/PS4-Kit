# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.22)
project(kit_xiph C)
include(../../toolchain/PS4KitXiph.cmake)
add_executable(probe ../../toolchain/test-xiph-audio.c)
target_link_libraries(probe PRIVATE PS4Kit::FLAC PS4Kit::vorbisfile PS4Kit::vorbisenc PS4Kit::opusfile)
