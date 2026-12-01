include_guard(GLOBAL)

include("${CMAKE_SOURCE_DIR}/lib/snesrecomp-platform/cmake/SnesRecompSourceContract.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/Lufia2NativePatches.cmake")

function(lufia2_prepare_cpu_reference_boundaries sources_var core_root)
    set(_sources "${${sources_var}}")
    set(_core_dir "${core_root}/runner/src/snes")
    foreach(_unit IN ITEMS sa1 snes_other)
        set(_input "${_core_dir}/${_unit}.c")
        list(FIND _sources "${_input}" _index)
        if(_index EQUAL -1)
            message(FATAL_ERROR "Native CPU build requires the pinned ${_unit} source")
        endif()

        file(READ "${_input}" _text)
        if(_unit STREQUAL "sa1")
            set(_begin "void sa1_sync(Sa1 *sa1, uint64_t master_clock) {")
            set(_end "uint8_t *sa1_cpu_memory_ptr(Sa1 *sa1, uint8_t bank, uint16_t address) {")
            _lufia2_replace_native_seam(_text "${_begin}"
                "#if defined(LUFIA2_HAVE_CPU_REFERENCE)\n${_begin}")
            set(_disabled [=[#else
void sa1_sync(Sa1 *sa1, uint64_t master_clock) {
    (void)master_clock;
    if (sa1) {
        extern bool g_fail;
        g_fail = true;
    }
}
#endif

]=])
            _lufia2_replace_native_seam(_text "${_end}" "${_disabled}${_end}")
        else()
            set(_begin "  // expand to a power of 2")
            set(_reject [=[#if !defined(LUFIA2_HAVE_CPU_REFERENCE)
  if (headers[used].cartType == CART_SA1)
    return false;
#endif
]=])
            _lufia2_replace_native_seam(_text "${_begin}" "${_reject}${_begin}")
        endif()

        string(PREPEND _text
            "#define LUFIA2_NATIVE_CPU_ONLY 1\n#include \"decomp_bridge/cpu_reference.h\"\n")
        set(_output "${CMAKE_BINARY_DIR}/generated/lufia2-native-cpu/${_unit}.c")
        file(CONFIGURE OUTPUT "${_output}" CONTENT "${_text}" @ONLY)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_input}")
        snesrecomp_platform_copy_source_contract("${_input}" "${_output}")
        get_source_file_property(_includes "${_input}" INCLUDE_DIRECTORIES)
        if(NOT _includes STREQUAL "NOTFOUND")
            set_property(SOURCE "${_output}" PROPERTY INCLUDE_DIRECTORIES "${_includes}")
        endif()
        set_property(SOURCE "${_output}" APPEND PROPERTY INCLUDE_DIRECTORIES "${_core_dir}")
        list(REMOVE_AT _sources ${_index})
        list(INSERT _sources ${_index} "${_output}")
    endforeach()
    set(${sources_var} "${_sources}" PARENT_SCOPE)
endfunction()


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
    lufia2_prepare_cpu_reference_boundaries(_sources "${core_root}")
    set_property(SOURCE "${CMAKE_SOURCE_DIR}/src/diagnostics/lufia2_decoder_trace.c"
        APPEND PROPERTY COMPILE_DEFINITIONS LUFIA2_NATIVE_CPU_ONLY=1)
    set(${sources_var} "${_sources}" PARENT_SCOPE)
endfunction()
