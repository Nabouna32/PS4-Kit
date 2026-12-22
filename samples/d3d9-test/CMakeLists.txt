cmake_minimum_required(VERSION 3.20)
project(d3d9_test C CXX ASM)

add_executable(d3d9_test main.cpp)
target_compile_features(d3d9_test PRIVATE cxx_std_20)
ps4_kit_link_d3d9(d3d9_test)   # the layer + RADV on GNM + the kit's presenter on VideoOut
ps4_kit_add_eboot(d3d9_test)

target_link_libraries(d3d9_test PRIVATE -lScePad -lSceUserService)
