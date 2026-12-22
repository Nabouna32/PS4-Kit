# SPDX-License-Identifier: MIT
# Contrat de liaison externe ; aucun code ni binaire tiers n'est importé.
include_guard(GLOBAL)
if(NOT PS4_KIT_ROOT OR NOT CMAKE_SYSROOT STREQUAL PS4_KIT_ROOT)
  message(FATAL_ERROR "LibJbc requiert la toolchain de l'export PS4 Kit")
endif()

function(_ps4kit_libjbc_verify path_var digest_var expected_name)
  set(path "${${path_var}}")
  set(expected "${${digest_var}}")
  get_filename_component(name "${path}" NAME)
  if(NOT IS_ABSOLUTE "${path}" OR NOT EXISTS "${path}" OR IS_DIRECTORY "${path}"
     OR NOT name STREQUAL expected_name)
    message(FATAL_ERROR "${path_var} doit désigner un fichier absolu ${expected_name}")
  endif()
  string(LENGTH "${expected}" length)
  if(NOT length EQUAL 64 OR NOT expected MATCHES "^[0-9a-f]+$")
    message(FATAL_ERROR "${digest_var} doit contenir une empreinte SHA-256 en minuscules")
  endif()
  file(SHA256 "${path}" actual)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "Empreinte externe incorrecte : ${path_var}")
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
endfunction()

_ps4kit_libjbc_verify(PS4_KIT_LIBJBC_HEADER PS4_KIT_LIBJBC_HEADER_SHA256 libjbc.h)
_ps4kit_libjbc_verify(PS4_KIT_LIBJBC_ARCHIVE PS4_KIT_LIBJBC_ARCHIVE_SHA256 libjbc.a)
get_filename_component(_libjbc_include "${PS4_KIT_LIBJBC_HEADER}" DIRECTORY)
add_library(PS4Kit::LibJbc STATIC IMPORTED GLOBAL)
set_target_properties(PS4Kit::LibJbc PROPERTIES
  IMPORTED_LOCATION "${PS4_KIT_LIBJBC_ARCHIVE}"
  INTERFACE_INCLUDE_DIRECTORIES "${_libjbc_include}")
unset(_libjbc_include)
