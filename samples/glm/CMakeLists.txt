# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.22)
project(kit_glm LANGUAGES CXX)
if(NOT IS_ABSOLUTE "${GLM_PORT}" OR NOT EXISTS "${GLM_PORT}/glmConfig.cmake")
  message(FATAL_ERROR "GLM_PORT doit désigner le composant vérifié")
endif()
find_package(glm 1.0.3 EXACT CONFIG REQUIRED PATHS "${GLM_PORT}"
  NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_executable(kit-glm main.cpp)
target_link_libraries(kit-glm PRIVATE glm::glm)
