# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.22)
project(kit_glm LANGUAGES CXX)
if(NOT IS_ABSOLUTE "${GLM_PORT}" OR NOT EXISTS "${GLM_PORT}/glmConfig.cmake")
  message(FATAL_ERROR "GLM_PORT doit désigner le composant vérifié")
endif()
include("${GLM_PORT}/glmConfig.cmake")
add_executable(kit-glm main.cpp)
target_link_libraries(kit-glm PRIVATE glm::glm)
