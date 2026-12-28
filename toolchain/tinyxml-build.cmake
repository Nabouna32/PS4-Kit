# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.20)
project(TinyXMLLegacy VERSION 2.6.2 LANGUAGES CXX)
include(GNUInstallDirs)
add_library(tinyxml STATIC
  "${TINYXML_SOURCE}/src/tinystr.cpp"
  "${TINYXML_SOURCE}/src/tinyxml.cpp"
  "${TINYXML_SOURCE}/src/tinyxmlerror.cpp"
  "${TINYXML_SOURCE}/src/tinyxmlparser.cpp")
target_include_directories(tinyxml PUBLIC
  "$<BUILD_INTERFACE:${TINYXML_SOURCE}/include>"
  "$<INSTALL_INTERFACE:include>")
target_compile_features(tinyxml PUBLIC cxx_std_17)
set_target_properties(tinyxml PROPERTIES POSITION_INDEPENDENT_CODE ON)
install(TARGETS tinyxml ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES "${TINYXML_SOURCE}/include/tinyxml.h" "${TINYXML_SOURCE}/include/tinystr.h"
  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
