# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.22)
project(kit_xiph C CXX)
include(../../toolchain/PS4KitXiph.cmake)
add_executable(probe ../../toolchain/test-xiph-audio.c)
target_link_libraries(probe PRIVATE PS4Kit::FLAC PS4Kit::vorbisfile PS4Kit::vorbisenc PS4Kit::opusfile)
target_compile_features(probe PRIVATE c_std_17)
# FLAC++ exercises the C++ closure and libc++ independently.
add_executable(probe-flacxx ../../toolchain/test-xiph-flacxx.cpp)
target_compile_features(probe-flacxx PRIVATE cxx_std_17)
target_link_libraries(probe-flacxx PRIVATE PS4Kit::FLAC++)
