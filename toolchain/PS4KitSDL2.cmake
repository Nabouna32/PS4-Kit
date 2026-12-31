# SPDX-License-Identifier: MIT
include_guard(GLOBAL)

# The active SDK still carries SDL 2.0.9. Explicitly selecting a qualified
# newer package must not fall through to those headers or its -lSDL2.
function(ps4_kit_select_sdl2 out_include out_link out_main)
  if(DEFINED SDL2_PREFIX)
    if(NOT IS_ABSOLUTE "${SDL2_PREFIX}" OR NOT IS_DIRECTORY "${SDL2_PREFIX}" OR
       "${SDL2_PREFIX}" MATCHES "[;\r\n]")
      message(FATAL_ERROR "SDL2_PREFIX doit être un préfixe absolu valide")
    endif()
    get_filename_component(_prefix "${SDL2_PREFIX}" REALPATH)
    if(NOT _prefix STREQUAL SDL2_PREFIX)
      message(FATAL_ERROR "SDL2_PREFIX redirigé ou non canonique")
    endif()
    find_package(SDL2 2.32.10 EXACT CONFIG REQUIRED
      PATHS "${_prefix}/lib/cmake/SDL2" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
    get_target_property(_archive SDL2::SDL2-static IMPORTED_LOCATION)
    if(NOT _archive STREQUAL "${_prefix}/lib/libSDL2.a")
      message(FATAL_ERROR "Fournisseur SDL2 différent du préfixe demandé")
    endif()
    if(NOT EXISTS "${_prefix}/share/sdl2-artifacts.sha256")
      message(FATAL_ERROR "Manifeste SDL2 absent")
    endif()
    file(SHA256 "${_archive}" _digest)
    file(STRINGS "${_prefix}/share/sdl2-artifacts.sha256" _entries)
    if(NOT "${_digest}  lib/libSDL2.a" IN_LIST _entries)
      message(FATAL_ERROR "Archive SDL2 différente du manifeste")
    endif()
    file(GLOB_RECURSE _sdl_attested CONFIGURE_DEPENDS "${_prefix}/include/*" "${_prefix}/lib/cmake/*")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
      "${_prefix}/share/sdl2-artifacts.sha256" "${_archive}" ${_sdl_attested})
    set(${out_include} "${_prefix}/include/SDL2" PARENT_SCOPE)
    set(${out_link} SDL2::SDL2-static PARENT_SCOPE)
    set(${out_main} "" PARENT_SCOPE)
  else()
    # Existing projects retain the SDK's current provider until migration.
    set(${out_include} "${PS4_KIT_ROOT}/include/SDL2" PARENT_SCOPE)
    set(${out_link} "${PS4_KIT_ROOT}/lib/libSDL2.a;SceUserService;SceVideoOut;SceAudioOut;ScePad;SceSysmodule" PARENT_SCOPE)
    set(${out_main} "${PS4_KIT_ROOT}/lib/libSDL2main.a" PARENT_SCOPE)
  endif()
endfunction()
