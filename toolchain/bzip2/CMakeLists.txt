# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.20)
project(ps4kit_bzip2 VERSION 1.0.8 LANGUAGES C)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
if(NOT IS_ABSOLUTE "${BZIP2_SOURCE}" OR NOT EXISTS "${BZIP2_SOURCE}/bzlib.c")
    message(FATAL_ERROR "Sources bzip2 vérifiées requises")
endif()
file(STRINGS "${BZIP2_SOURCE}/bzlib_private.h" version_line REGEX "^#define BZ_VERSION ")
if(NOT version_line MATCHES "1\\.0\\.8,")
    message(FATAL_ERROR "Version bzip2 incompatible")
endif()
add_library(bz2 STATIC
    "${BZIP2_SOURCE}/blocksort.c" "${BZIP2_SOURCE}/huffman.c"
    "${BZIP2_SOURCE}/crctable.c" "${BZIP2_SOURCE}/randtable.c"
    "${BZIP2_SOURCE}/compress.c" "${BZIP2_SOURCE}/decompress.c"
    "${BZIP2_SOURCE}/bzlib.c")
add_library(BZip2::BZip2 ALIAS bz2)
set_target_properties(bz2 PROPERTIES EXPORT_NAME BZip2 POSITION_INDEPENDENT_CODE ON)
target_compile_features(bz2 PRIVATE c_std_11)
target_compile_definitions(bz2 PRIVATE _FILE_OFFSET_BITS=64)
target_include_directories(bz2 PUBLIC "$<BUILD_INTERFACE:${BZIP2_SOURCE}>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
install(TARGETS bz2 EXPORT BZip2Targets ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES "${BZIP2_SOURCE}/bzlib.h" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
set(cmake_dir "${CMAKE_INSTALL_LIBDIR}/cmake/BZip2")
install(EXPORT BZip2Targets NAMESPACE BZip2:: DESTINATION "${cmake_dir}")
configure_package_config_file(BZip2Config.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/BZip2Config.cmake"
    INSTALL_DESTINATION "${cmake_dir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/BZip2ConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}" COMPATIBILITY ExactVersion)
configure_file(bzip2.pc.in "${CMAKE_CURRENT_BINARY_DIR}/bzip2.pc" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/BZip2Config.cmake" "${CMAKE_CURRENT_BINARY_DIR}/BZip2ConfigVersion.cmake"
    DESTINATION "${cmake_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/bzip2.pc" DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
