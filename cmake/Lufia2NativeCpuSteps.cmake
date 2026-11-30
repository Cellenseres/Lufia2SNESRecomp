include_guard(GLOBAL)

include("${CMAKE_SOURCE_DIR}/lib/snesrecomp-platform/cmake/SnesRecompSourceContract.cmake")

function(lufia2_prepare_native_cpu_steps sources_var core_root)
    set(_sources "${${sources_var}}")
    set(_core "${core_root}/runner/src/snes/interp816.c")
    list(FIND _sources "${_core}" _index)
    if(_index EQUAL -1)
        message(FATAL_ERROR "Native CPU steps require the pinned 65816 core")
    endif()

    set(_generator "${CMAKE_SOURCE_DIR}/scripts/native_cpu_steps.py")
    set(_directory "${CMAKE_BINARY_DIR}/generated/lufia2-native-cpu")
    set(_output "${_directory}/interp816.c")
    add_custom_command(OUTPUT "${_output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${_directory}"
        COMMAND "${Python3_EXECUTABLE}" "${_generator}" "${_core}" "${_output}"
        DEPENDS "${_generator}" "${_core}"
        COMMENT "Generating cycle-exact 65816 handlers"
        VERBATIM)
    snesrecomp_platform_copy_source_contract("${_core}" "${_output}")
    get_source_file_property(_includes "${_core}" INCLUDE_DIRECTORIES)
    if(NOT _includes STREQUAL "NOTFOUND")
        set_property(SOURCE "${_output}" PROPERTY INCLUDE_DIRECTORIES "${_includes}")
    endif()
    set_property(SOURCE "${_output}" APPEND PROPERTY INCLUDE_DIRECTORIES
        "${core_root}/runner/src/snes")
    list(REMOVE_AT _sources ${_index})
    list(INSERT _sources ${_index} "${_output}")
    set(${sources_var} "${_sources}" PARENT_SCOPE)
endfunction()
