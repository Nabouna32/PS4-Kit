# SPDX-License-Identifier: MIT
function(ps4_kit_add_eboot target)
  if(NOT PS4_KIT_ROOT OR NOT CMAKE_SYSROOT STREQUAL PS4_KIT_ROOT)
    message(FATAL_ERROR "Utiliser la toolchain cmake/ps4-kit.cmake de l'export")
  endif()
  find_program(PS4_KIT_FSELF create-fself REQUIRED NO_CMAKE_FIND_ROOT_PATH)
  set(dir "${CMAKE_CURRENT_BINARY_DIR}/${target}_eboot")
  set(check "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/check-oelf.cmake")
  add_custom_command(OUTPUT "${dir}/eboot.bin" "${dir}/${target}.oelf"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${dir}"
    COMMAND "${CMAKE_COMMAND}" -E env "OO_PS4_TOOLCHAIN=${PS4_KIT_ROOT}"
      "${PS4_KIT_FSELF}" "-in=$<TARGET_FILE:${target}>" "-out=${dir}/${target}.oelf"
      --eboot "${dir}/eboot.bin" --paid 0x3800000000000055
    COMMAND "${CMAKE_COMMAND}" "-DOELF=${dir}/${target}.oelf" -P "${check}"
    DEPENDS ${target} "${check}" "${PS4_KIT_FSELF}" VERBATIM)
  add_custom_target(${target}_eboot_files ALL DEPENDS "${dir}/eboot.bin" "${dir}/${target}.oelf")
endfunction()
