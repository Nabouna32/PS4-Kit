# cmake -DOELF=<file.oelf> -P check-oelf.cmake
#
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/orbis-runtime.lock" LLVM_VERSION_LINE REGEX "^LLVM_VERSION=")
if(NOT LLVM_VERSION_LINE MATCHES "^LLVM_VERSION=([0-9]+)[.][0-9]+[.][0-9]+$")
    message(FATAL_ERROR "Verrou LLVM invalide")
endif()
find_program(READELF llvm-readelf-${CMAKE_MATCH_1} REQUIRED)
execute_process(COMMAND ${READELF} -l -W ${OELF} OUTPUT_VARIABLE out RESULT_VARIABLE rc)
if (NOT rc EQUAL 0)
    message(FATAL_ERROR "check-oelf: ${READELF} failed on ${OELF}")
endif ()
string(REGEX MATCHALL "\n *LOAD +[^\n]* RW  [^\n]*" rw_loads "${out}")
list(LENGTH rw_loads count)
if (NOT count EQUAL 1)
    message(FATAL_ERROR "check-oelf: ${OELF} has ${count} read-write PT_LOAD segments (expected 1); "
        "the console will refuse to start it.\n${out}")
endif ()
message(STATUS "check-oelf: ${OELF}: segments OK")
