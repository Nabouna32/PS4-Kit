# SPDX-License-Identifier: MIT
include_guard(GLOBAL)

function(ps4kit_add_freetype)
  if(NOT IS_ABSOLUTE "${FREETYPE_ARCHIVE}")
    message(FATAL_ERROR "FREETYPE_ARCHIVE doit être un chemin absolu")
  endif()
  set(lock "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/freetype.lock.json")
  file(READ "${lock}" metadata)
  string(JSON version GET "${metadata}" version)
  set(root "${CMAKE_CURRENT_BINARY_DIR}/PS4Kit/freetype-${version}")
  set(recipe "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/prepare-freetype.py")
  find_program(PS4KIT_FT_PYTHON python3 REQUIRED NO_CMAKE_FIND_ROOT_PATH)
  execute_process(COMMAND "${PS4KIT_FT_PYTHON}" -B "${recipe}" "${FREETYPE_ARCHIVE}" "${root}"
    COMMAND_ERROR_IS_FATAL ANY)
  file(GLOB_RECURSE inputs "${root}/*")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${FREETYPE_ARCHIVE}" "${recipe}" "${lock}"
    "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/install-port.py" ${inputs})

  # Upstream BASE_SRCS with portable I/O and debug units. No host dependency discovery.
  set(units
    src/autofit/autofit.c
    src/base/ftbase.c
    src/base/ftbbox.c
    src/base/ftbdf.c
    src/base/ftbitmap.c
    src/base/ftcid.c
    src/base/ftfstype.c
    src/base/ftgasp.c
    src/base/ftglyph.c
    src/base/ftgxval.c
    src/base/ftinit.c
    src/base/ftmm.c
    src/base/ftotval.c
    src/base/ftpatent.c
    src/base/ftpfr.c
    src/base/ftstroke.c
    src/base/ftsynth.c
    src/base/fttype1.c
    src/base/ftwinfnt.c
    src/bdf/bdf.c
    src/bzip2/ftbzip2.c
    src/cache/ftcache.c
    src/cff/cff.c
    src/cid/type1cid.c
    src/gzip/ftgzip.c
    src/hvf/hvf.c
    src/lzw/ftlzw.c
    src/pcf/pcf.c
    src/pfr/pfr.c
    src/psaux/psaux.c
    src/pshinter/pshinter.c
    src/psnames/psnames.c
    src/raster/raster.c
    src/sdf/sdf.c
    src/sfnt/sfnt.c
    src/smooth/smooth.c
    src/svg/svg.c
    src/truetype/truetype.c
    src/type1/type1.c
    src/type42/type42.c
    src/winfonts/winfnt.c
    src/base/ftsystem.c
    src/base/ftdebug.c
  )
  list(TRANSFORM units PREPEND "${root}/")
  add_library(ps4kit_freetype STATIC ${units})
  add_library(PS4Kit::FreeType ALIAS ps4kit_freetype)
  target_compile_definitions(ps4kit_freetype PRIVATE FT2_BUILD_LIBRARY)
  target_include_directories(ps4kit_freetype BEFORE PUBLIC "${root}/include")
  foreach(notice LICENSE.TXT docs/FTL.TXT docs/GPLv2.TXT src/bdf/README src/pcf/README
                 src/gzip/zlib.h src/autofit/ft-hb-ft.c)
    configure_file("${root}/${notice}" "${CMAKE_CURRENT_BINARY_DIR}/licenses/freetype/${notice}" COPYONLY)
  endforeach()
endfunction()
ps4kit_add_freetype()
