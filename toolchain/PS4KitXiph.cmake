# SPDX-License-Identifier: MIT
include_guard(GLOBAL)
if(NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|Release)$" OR NOT PS4_KIT_ROOT)
  message(FATAL_ERROR "Xiph exige le SDK PS4 Kit en Debug ou Release")
endif()
# A qualified packaged closure can be consumed directly. Never rebuild a
# historical SHA cache just to link SDL2_mixer with a newer SDL provider.
if(NOT DEFINED XIPH_PROVIDER_PREFIX AND NOT DEFINED XIPH_ARCHIVES AND NOT DEFINED XIPH_PORTS)
  get_filename_component(_xiph_toolchains "${PS4_KIT_ROOT}" DIRECTORY)
  string(TOLOWER "${CMAKE_BUILD_TYPE}" _xiph_mode)
  set(XIPH_PROVIDER_PREFIX "${_xiph_toolchains}/ps4-kit-xiph/active/${_xiph_mode}")
endif()
if(DEFINED XIPH_PROVIDER_PREFIX)
  if(NOT IS_ABSOLUTE "${XIPH_PROVIDER_PREFIX}" OR NOT IS_DIRECTORY "${XIPH_PROVIDER_PREFIX}" OR
     "${XIPH_PROVIDER_PREFIX}" MATCHES "[;\r\n]")
    message(FATAL_ERROR "XIPH_PROVIDER_PREFIX doit être un préfixe absolu valide")
  endif()
  string(TOLOWER "${CMAKE_BUILD_TYPE}" _xiph_mode)
  find_program(_xiph_python python3 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
  execute_process(COMMAND "${_xiph_python}" -B "${CMAKE_CURRENT_LIST_DIR}/verify-xiph-provider.py"
    "${XIPH_PROVIDER_PREFIX}" "${_xiph_mode}" --sdk "${PS4_KIT_ROOT}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
  if(NOT _rc STREQUAL "0")
    message(FATAL_ERROR "Vérification Xiph refusée : ${_err}${_out}")
  endif()
  file(GLOB_RECURSE _xiph_attested CONFIGURE_DEPENDS "${XIPH_PROVIDER_PREFIX}/*")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/verify-xiph-provider.py"
    "${CMAKE_CURRENT_LIST_DIR}/xiph.lock.json"
    "${CMAKE_CURRENT_LIST_DIR}/xiph-consumption.lock.json"
    "${CMAKE_CURRENT_LIST_DIR}/avc-sdk-compatibility.json"
    "${PS4_KIT_ROOT}/sdk-manifest.json" ${_xiph_attested})
  message(STATUS "${_out}")
  set(XIPH_OGG_ROOT "${XIPH_PROVIDER_PREFIX}/ogg")
  set(XIPH_OPUS_ROOT "${XIPH_PROVIDER_PREFIX}/opus")
  include("${XIPH_PROVIDER_PREFIX}/ogg/lib/cmake/Ogg/OggConfig.cmake")
  include("${XIPH_PROVIDER_PREFIX}/opus/lib/cmake/Opus/OpusConfig.cmake")
  include("${XIPH_PROVIDER_PREFIX}/vorbis/lib/cmake/Vorbis/VorbisConfig.cmake")
  include("${XIPH_PROVIDER_PREFIX}/opusfile/lib/cmake/OpusFile/OpusFileConfig.cmake")
  include("${XIPH_PROVIDER_PREFIX}/flac/lib/cmake/FLAC/FLACConfig.cmake")
  add_library(PS4Kit::ogg ALIAS Ogg::ogg)
  add_library(PS4Kit::opus ALIAS Opus::opus)
  add_library(PS4Kit::vorbis ALIAS Vorbis::vorbis)
  add_library(PS4Kit::vorbisenc ALIAS Vorbis::vorbisenc)
  add_library(PS4Kit::vorbisfile ALIAS Vorbis::vorbisfile)
  add_library(PS4Kit::opusfile ALIAS OpusFile::opusfile)
  add_library(PS4Kit::FLAC ALIAS FLAC::FLAC)
  add_library(PS4Kit::FLAC++ ALIAS FLAC::FLAC++)
  return()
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
