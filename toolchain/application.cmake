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

function(ps4_kit_link_mesa target)
    find_package(PS4Kit CONFIG REQUIRED PATHS "${PS4_KIT_ROOT}/lib/cmake/PS4Kit" NO_DEFAULT_PATH)
    set(gpu "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../gpu")
    target_sources(${target} PRIVATE "${gpu}/ps4_vk_wsi.cpp")
    target_include_directories(${target} PRIVATE "${gpu}" "${gpu}/../runtime")
    target_link_libraries(${target} PRIVATE PS4Kit::Graphics)
endfunction()

function(ps4_kit_link_d3d9 target)
    find_program(PS4_GLSLANG glslangValidator REQUIRED)
    set(_dir ${CMAKE_CURRENT_BINARY_DIR}/${target}_d3d9)
    set(_headers)
    foreach (shader rhw.vert solid.frag rhw_tex.vert textured.frag)
        set(_out ${_dir}/${shader}.h)
        string(REPLACE "." "_" _var ${shader})
        add_custom_command(
            OUTPUT ${_out}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${_dir}
            COMMAND ${PS4_GLSLANG} -V --quiet --vn ${_var} -o ${_out} ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../gpu/d3d9-shaders/${shader}
            DEPENDS ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../gpu/d3d9-shaders/${shader}
            VERBATIM)
        list(APPEND _headers ${_out})
    endforeach ()
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../gpu/ps4_d3d9.cpp ${_headers})
    target_include_directories(${target} PRIVATE ${_dir})
    target_compile_features(${target} PRIVATE cxx_std_20)
    ps4_kit_link_mesa(${target})
endfunction()

function(ps4_kit_link_vkd3d target)
    set(gpu "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../gpu")
    set(src "${PS4_VKD3D_BUILD}/src/vkd3d-2.1")
    file(STRINGS "${PS4_VKD3D_BUILD}/mode" mode)
    file(STRINGS "${PS4_VKD3D_BUILD}/sdk.sha256" identity)
    file(SHA256 "${PS4_KIT_ROOT}/sdk-manifest.json" expected)
    if(NOT mode STREQUAL PS4_KIT_MODE OR NOT identity STREQUAL expected)
        message(FATAL_ERROR "Reconstruire VKD3D avec le mode et le SDK de cette application")
    endif()
    ps4_kit_link_mesa(${target})
    target_sources(${target} PRIVATE "${gpu}/ps4_d3d12.c" "${gpu}/ps4_d3dcompile.c")
    target_include_directories(${target} PRIVATE "${src}/include")
    set(PS4_VKD3D_INCLUDE_DIRS "${gpu}/include/d3d;${src}/include" PARENT_SCOPE)
    foreach(lib vkd3d-utils vkd3d vkd3d-shader)
        target_link_libraries(${target} PRIVATE "${PS4_VKD3D_BUILD}/lib${lib}.a")
    endforeach()
endfunction()

# Extensions du runtime pour les applications qui utilisent les API du Kit.
function(ps4_kit_app target)
    set(runtime "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../runtime")
    target_include_directories(${target} PRIVATE "${runtime}")
    target_compile_features(${target} PRIVATE cxx_std_20)
    foreach(unit modules crashlog sampler profile net fileat statvfs stdio)
        target_sources(${target} PRIVATE "${runtime}/ps4_${unit}.cpp")
    endforeach()
    foreach(unit kstate string bsd)
        target_sources(${target} PRIVATE "${runtime}/ps4_${unit}.c")
    endforeach()
    set(wraps getaddrinfo gethostbyname open close stat lstat mkdir rmdir unlink rename access getcwd chdir
        fchdir fstatat openat unlinkat fchmodat utimensat realpath readlink statvfs fstatvfs)
    if(PS4_KIT_NETFS)
        foreach(name smb2 nfs)
            if(NOT EXISTS "${PS4_KIT_NETFS_PREFIX}/lib/lib${name}.a")
                message(FATAL_ERROR "Archive Orbis manquante pour ${name} dans PS4_KIT_NETFS_PREFIX")
            endif()
            target_link_libraries(${target} PRIVATE "${PS4_KIT_NETFS_PREFIX}/lib/lib${name}.a")
        endforeach()
        target_include_directories(${target} PRIVATE "${PS4_KIT_NETFS_PREFIX}/include")
        target_sources(${target} PRIVATE "${runtime}/ps4_netfs.cpp")
        list(APPEND wraps read _read readv _readv pread lseek fstat getdents)
    endif()
    set(stdio vfprintf vprintf fprintf printf fputs puts fputc putc putchar fwrite fflush perror)
    foreach(fn IN LISTS wraps stdio)
        target_link_options(${target} PRIVATE "LINKER:--wrap=${fn}")
    endforeach()
    foreach(fn ${stdio} openat fstatat unlinkat fchdir fchmodat getcwd realpath utimensat malloc_usable_size statvfs fstatvfs)
        target_link_options(${target} PRIVATE "LINKER:--undefined=${fn}")
    endforeach()
    target_link_options(${target} PRIVATE "LINKER:--no-dependent-libraries")
    # La référence cachée de lookup_ipliteral doit rester dans la libc du Kit.
    # Le symbole homonyme de SceLibcInternal ne peut pas la satisfaire.
    target_sources(${target} PRIVATE "${PS4_KIT_ROOT}/lib/inet_aton.o")
    target_link_libraries(${target} PRIVATE -lSceNet -lSceSysmodule)
    ps4_kit_add_eboot(${target})
endfunction()
