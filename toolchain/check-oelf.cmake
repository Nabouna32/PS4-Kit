# cmake -DOELF=<file.oelf> -P check-oelf.cmake
#
find_program(READELF llvm-readelf-22 REQUIRED)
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
