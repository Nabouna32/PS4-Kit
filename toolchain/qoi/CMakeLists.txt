# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.24)
project(qoi VERSION 1.0.0 LANGUAGES C)
include(CMakePackageConfigHelpers)

if(NOT EXISTS "${QOI_SOURCE}/qoi.h")
  message(FATAL_ERROR "Source QOI vérifiée requise")
endif()
add_library(qoi STATIC ps4kit_qoi.c)
target_compile_features(qoi PRIVATE c_std_99)
set_target_properties(qoi PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(qoi PUBLIC
  "$<BUILD_INTERFACE:${QOI_SOURCE}>"
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
  "$<INSTALL_INTERFACE:include>")
install(TARGETS qoi EXPORT qoiTargets ARCHIVE DESTINATION lib)
install(FILES "${QOI_SOURCE}/qoi.h" ps4kit_qoi.h DESTINATION include)
install(EXPORT qoiTargets FILE qoiConfig.cmake
        NAMESPACE qoi:: DESTINATION lib/cmake/qoi)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/qoiConfigVersion.cmake"
  VERSION ${PROJECT_VERSION} COMPATIBILITY ExactVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/qoiConfigVersion.cmake" DESTINATION lib/cmake/qoi)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/qoi.pc" DESTINATION lib/pkgconfig)
