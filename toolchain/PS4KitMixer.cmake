# SPDX-License-Identifier: MIT
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/PS4KitXiph.cmake")
if(NOT IS_ABSOLUTE "${SDL_MIXER_ARCHIVE}")
  message(FATAL_ERROR "SDL_MIXER_ARCHIVE doit être un chemin absolu")
endif()
find_program(_mixer_python python3 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
set(_mixer "${CMAKE_BINARY_DIR}/PS4Kit/SDL2_mixer-2.8.2")
set(_recipe "${CMAKE_CURRENT_LIST_DIR}/prepare-mixer.py")
execute_process(COMMAND "${_mixer_python}" -B "${_recipe}" "${SDL_MIXER_ARCHIVE}" "${_mixer}"
  RESULT_VARIABLE rc OUTPUT_VARIABLE sources OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT rc STREQUAL "0")
  message(FATAL_ERROR "Préparation SDL2_mixer refusée")
endif()
file(GLOB_RECURSE inputs "${_mixer}/*")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${SDL_MIXER_ARCHIVE}" "${_recipe}" "${CMAKE_CURRENT_LIST_DIR}/install-port.py" ${inputs})
add_library(ps4kit_mixer STATIC ${sources})
add_library(PS4Kit::SDL2_mixer ALIAS ps4kit_mixer)
target_include_directories(ps4kit_mixer PUBLIC "${_mixer}/include" "${PS4_KIT_ROOT}/include/SDL2"
  PRIVATE "${_mixer}/src" "${_mixer}/src/codecs")
target_compile_definitions(ps4kit_mixer PRIVATE MUSIC_WAV MUSIC_OGG MUSIC_FLAC_LIBFLAC MUSIC_OPUS MUSIC_MP3_MINIMP3)
target_link_libraries(ps4kit_mixer PUBLIC PS4Kit::FLAC PS4Kit::vorbisfile PS4Kit::opusfile
  "${PS4_KIT_ROOT}/lib/libSDL2.a" "${PS4_KIT_ROOT}/lib/libSDL2main.a"
  SceUserService SceVideoOut SceAudioOut ScePad SceSysmodule)
configure_file("${_mixer}/LICENSE.txt" "${CMAKE_BINARY_DIR}/licenses/SDL2_mixer.txt" COPYONLY)
configure_file("${_mixer}/src/codecs/minimp3/LICENSE" "${CMAKE_BINARY_DIR}/licenses/minimp3.txt" COPYONLY)
