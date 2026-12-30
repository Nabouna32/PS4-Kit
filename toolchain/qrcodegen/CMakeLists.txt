# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.24)
project(qrcodegen VERSION 1.8.0 LANGUAGES C)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

if(NOT IS_DIRECTORY "${QRCODEGEN_SOURCE}/c")
  message(FATAL_ERROR "Sources qrcodegen vérifiées requises")
endif()
add_library(qrcodegen STATIC "${QRCODEGEN_SOURCE}/c/qrcodegen.c")
target_compile_features(qrcodegen PRIVATE c_std_99)
set_target_properties(qrcodegen PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(qrcodegen PUBLIC
  "$<BUILD_INTERFACE:${QRCODEGEN_SOURCE}/c>"
  "$<INSTALL_INTERFACE:include>")
install(TARGETS qrcodegen EXPORT qrcodegenTargets ARCHIVE DESTINATION lib)
install(FILES "${QRCODEGEN_SOURCE}/c/qrcodegen.h" DESTINATION include)
install(EXPORT qrcodegenTargets FILE qrcodegenConfig.cmake
        NAMESPACE qrcodegen:: DESTINATION lib/cmake/qrcodegen)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/qrcodegenConfigVersion.cmake"
  VERSION ${PROJECT_VERSION} COMPATIBILITY ExactVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/qrcodegenConfigVersion.cmake" DESTINATION lib/cmake/qrcodegen)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/qrcodegen.pc" DESTINATION lib/pkgconfig)
