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
  if(NOT DEFINED FREETYPE_FEATURE_PROFILE)
    set(FREETYPE_FEATURE_PROFILE autonomous)
  endif()
  if(NOT FREETYPE_FEATURE_PROFILE MATCHES "^(autonomous|rich-bootstrap|rich-final)$")
    message(FATAL_ERROR "Profil FreeType inconnu")
  endif()
  execute_process(COMMAND "${PS4KIT_FT_PYTHON}" -B "${recipe}" "${FREETYPE_ARCHIVE}" "${root}" "${FREETYPE_FEATURE_PROFILE}"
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
  if(FREETYPE_FEATURE_PROFILE MATCHES "^rich-(bootstrap|final)$")
    foreach(root_var FREETYPE_ZLIB_ROOT FREETYPE_BZIP2_ROOT FREETYPE_PNG_ROOT FREETYPE_BROTLI_ROOT)
      if(NOT IS_ABSOLUTE "${${root_var}}")
        message(FATAL_ERROR "${root_var} explicite requis")
      endif()
    endforeach()
    set(PNG_ZLIB_LIBRARY "${FREETYPE_ZLIB_ROOT}/lib/libz.a")
    set(PNG_ZLIB_HEADER_DIR "${FREETYPE_ZLIB_ROOT}/include")
    find_package(PNG 1.6.59 EXACT CONFIG REQUIRED PATHS "${FREETYPE_PNG_ROOT}"
      NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
    find_package(BZip2 1.0.8 EXACT CONFIG REQUIRED PATHS "${FREETYPE_BZIP2_ROOT}"
      NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
    find_package(brotli 1.2.1 EXACT CONFIG REQUIRED PATHS "${FREETYPE_BROTLI_ROOT}"
      NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
    target_include_directories(ps4kit_freetype PRIVATE "${FREETYPE_ZLIB_ROOT}/include")
    target_link_libraries(ps4kit_freetype PUBLIC PNG::PNG BZip2::BZip2 brotli::brotlidec)
    if(FREETYPE_FEATURE_PROFILE STREQUAL "rich-final")
      if(NOT IS_ABSOLUTE "${FREETYPE_HARFBUZZ_ROOT}")
        message(FATAL_ERROR "FREETYPE_HARFBUZZ_ROOT explicite requis")
      endif()
      execute_process(COMMAND "${PS4KIT_FT_PYTHON}" -B "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/freetype-header-identity.py" "${root}/include"
        OUTPUT_VARIABLE _headers OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
      file(STRINGS "${FREETYPE_HARFBUZZ_ROOT}/share/harfbuzz-ft-headers.sha256" _expected)
      if(NOT _headers STREQUAL _expected)
        message(FATAL_ERROR "En-têtes FreeType incompatibles avec HarfBuzz")
      endif()
      target_include_directories(ps4kit_freetype PRIVATE "${FREETYPE_HARFBUZZ_ROOT}/include/harfbuzz")
      # Même cycle statique pour l'intégration depuis les sources.
      if(TARGET ps4kit_freetype_harfbuzz)
        message(FATAL_ERROR "Fournisseur HarfBuzz source concurrent")
      endif()
      file(STRINGS "${FREETYPE_HARFBUZZ_ROOT}/share/harfbuzz-profile" _hb_mode)
      if(CMAKE_CROSSCOMPILING)
        string(TOLOWER "${CMAKE_BUILD_TYPE}" _expected_mode)
      else()
        set(_expected_mode host)
      endif()
      if(NOT _hb_mode STREQUAL _expected_mode)
        message(FATAL_ERROR "Profil HarfBuzz incompatible")
      endif()
      add_library(ps4kit_freetype_harfbuzz STATIC IMPORTED)
      set(_hb_deps "ps4kit_freetype;m")
      if(NOT CMAKE_CROSSCOMPILING)
        list(APPEND _hb_deps pthread)
      endif()
      set_target_properties(ps4kit_freetype_harfbuzz PROPERTIES
        IMPORTED_LOCATION "${FREETYPE_HARFBUZZ_ROOT}/lib/libharfbuzz.a"
        INTERFACE_INCLUDE_DIRECTORIES "${FREETYPE_HARFBUZZ_ROOT}/include/harfbuzz"
        INTERFACE_LINK_LIBRARIES "${_hb_deps}")
      target_link_libraries(ps4kit_freetype PUBLIC ps4kit_freetype_harfbuzz)
    endif()
  endif()
  foreach(notice LICENSE.TXT docs/FTL.TXT docs/GPLv2.TXT src/bdf/README src/pcf/README
                 src/gzip/zlib.h src/autofit/ft-hb-ft.c)
    configure_file("${root}/${notice}" "${CMAKE_CURRENT_BINARY_DIR}/licenses/freetype/${notice}" COPYONLY)
  endforeach()
endfunction()
ps4kit_add_freetype()
