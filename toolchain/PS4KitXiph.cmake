# SPDX-License-Identifier: MIT
include_guard(GLOBAL)
if(NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|Release)$" OR NOT PS4_KIT_ROOT)
  message(FATAL_ERROR "Xiph exige le SDK PS4 Kit en Debug ou Release")
endif()
foreach(var XIPH_ARCHIVES XIPH_PORTS)
  if(NOT IS_ABSOLUTE "${${var}}" OR "${${var}}" MATCHES "[;\r\n]")
    message(FATAL_ERROR "Chemin absolu requis pour ${var}")
  endif()
endforeach()

string(TOLOWER "${CMAKE_BUILD_TYPE}" _xiph_mode)

# L’installateur effectue les contrôles du SDK et des produits avant de
# communiquer les répertoires. Ne jamais rechercher une bibliothèque hôte.
execute_process(
  COMMAND "${CMAKE_CURRENT_LIST_DIR}/../ps4-kit" port xiph
          --mode "${_xiph_mode}" --sdk "${PS4_KIT_ROOT}" --archives "${XIPH_ARCHIVES}" --output "${XIPH_PORTS}"
  RESULT_VARIABLE _xiph_rc OUTPUT_VARIABLE _xiph_paths)
if(NOT _xiph_rc STREQUAL "0")
  message(FATAL_ERROR "Échec de préparation Xiph")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_LIST_DIR}/install-xiph.py" "${CMAKE_CURRENT_LIST_DIR}/xiph.lock.json")

function(_kit_xiph component archive)
  string(REGEX MATCH "(^|\n)${component} (/[^\n]+)" row "${_xiph_paths}")
  if(NOT row)
    message(FATAL_ERROR "Composant Xiph absent : ${component}")
  endif()
  set(prefix "${CMAKE_MATCH_2}")
  set(lib "${prefix}/lib/lib${archive}.a")
  if(NOT EXISTS "${lib}" OR NOT IS_DIRECTORY "${prefix}/include")
    message(FATAL_ERROR "Composant Xiph incomplet : ${archive}")
  endif()
  add_library(PS4Kit::${archive} STATIC IMPORTED GLOBAL)
  set_target_properties(PS4Kit::${archive} PROPERTIES
    IMPORTED_LOCATION "${lib}" INTERFACE_INCLUDE_DIRECTORIES "${prefix}/include")
  if(archive STREQUAL "opus")
    set_property(TARGET PS4Kit::opus APPEND PROPERTY INTERFACE_INCLUDE_DIRECTORIES "${prefix}/include/opus")
  endif()
  if(ARGN)
    target_link_libraries(PS4Kit::${archive} INTERFACE ${ARGN})
  endif()
  file(GLOB_RECURSE headers "${prefix}/include/*")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${prefix}/../files.json" "${lib}" ${headers})
endfunction()

_kit_xiph(ogg ogg)
_kit_xiph(opus opus m)
_kit_xiph(vorbis vorbis PS4Kit::ogg m)
_kit_xiph(vorbis vorbisenc PS4Kit::vorbis)
_kit_xiph(vorbis vorbisfile PS4Kit::vorbis)
_kit_xiph(opusfile opusfile PS4Kit::opus PS4Kit::ogg)
_kit_xiph(flac FLAC PS4Kit::ogg m pthread)
_kit_xiph(flac FLAC++ PS4Kit::FLAC c++ c++abi)
unset(_xiph_paths)
unset(_xiph_rc)
unset(_xiph_mode)
