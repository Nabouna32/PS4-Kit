# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.20)
project(ps4kit_sqlite VERSION 3.55.0 LANGUAGES C)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
set(THREADS_PREFER_PTHREAD_FLAG TRUE)
find_package(Threads REQUIRED)
if(NOT CMAKE_USE_PTHREADS_INIT)
    message(FATAL_ERROR "SQLite : threads POSIX requis")
endif()
if(NOT IS_ABSOLUTE "${SQLITE_SOURCE}" OR NOT EXISTS "${SQLITE_SOURCE}/sqlite3.c")
    message(FATAL_ERROR "Amalgamation SQLite vérifiée requise")
endif()
file(STRINGS "${SQLITE_SOURCE}/sqlite3.h" version_line REGEX "^#define SQLITE_VERSION ")
if(NOT version_line MATCHES "3\\.55\\.0")
    message(FATAL_ERROR "Version SQLite incompatible")
endif()
add_library(sqlite3 STATIC "${SQLITE_SOURCE}/sqlite3.c")
add_library(SQLite::SQLite3 ALIAS sqlite3)
set_target_properties(sqlite3 PROPERTIES EXPORT_NAME SQLite3 POSITION_INDEPENDENT_CODE ON)
target_compile_features(sqlite3 PRIVATE c_std_11)
target_include_directories(sqlite3 PUBLIC
    "$<BUILD_INTERFACE:${SQLITE_SOURCE}>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_compile_definitions(sqlite3 PRIVATE
    SQLITE_OS_UNIX=1 SQLITE_THREADSAFE=1 SQLITE_PS4KIT_ORBIS_VFS
    SQLITE_TEMP_STORE=3 SQLITE_DEFAULT_MMAP_SIZE=0x10000000
    SQLITE_ENABLE_FTS3 SQLITE_ENABLE_FTS3_PARENTHESIS SQLITE_ENABLE_FTS4 SQLITE_ENABLE_FTS5
    SQLITE_ENABLE_RTREE SQLITE_ENABLE_GEOPOLY SQLITE_ENABLE_COLUMN_METADATA SQLITE_ENABLE_DBSTAT_VTAB
    SQLITE_ENABLE_MATH_FUNCTIONS SQLITE_ENABLE_UNLOCK_NOTIFY SQLITE_ENABLE_STMTVTAB)
target_compile_definitions(sqlite3 PUBLIC
    SQLITE_OMIT_LOAD_EXTENSION SQLITE_ENABLE_SESSION SQLITE_ENABLE_PREUPDATE_HOOK)
target_link_libraries(sqlite3 PUBLIC Threads::Threads m)
install(TARGETS sqlite3 EXPORT SQLite3Targets ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES "${SQLITE_SOURCE}/sqlite3.h" "${SQLITE_SOURCE}/sqlite3ext.h" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
set(cmake_dir "${CMAKE_INSTALL_LIBDIR}/cmake/SQLite3")
install(EXPORT SQLite3Targets NAMESPACE SQLite:: DESTINATION "${cmake_dir}")
configure_package_config_file(SQLite3Config.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/SQLite3Config.cmake"
    INSTALL_DESTINATION "${cmake_dir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/SQLite3ConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}" COMPATIBILITY ExactVersion)
configure_file(sqlite3.pc.in "${CMAKE_CURRENT_BINARY_DIR}/sqlite3.pc" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/SQLite3Config.cmake" "${CMAKE_CURRENT_BINARY_DIR}/SQLite3ConfigVersion.cmake"
    DESTINATION "${cmake_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/sqlite3.pc" DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
