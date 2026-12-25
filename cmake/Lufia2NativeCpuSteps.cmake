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


function(_lufia2_guard_cpu_reference text_var first after)
    string(FIND "${${text_var}}" "${first}" _begin)
    string(FIND "${${text_var}}" "${first}" _last REVERSE)
    if(_begin EQUAL -1 OR NOT _begin EQUAL _last)
        message(FATAL_ERROR "The 65816 core changed near: ${first}")
    endif()
    string(SUBSTRING "${${text_var}}" 0 ${_begin} _head)
    string(SUBSTRING "${${text_var}}" ${_begin} -1 _tail)
    if(after)
        string(FIND "${_tail}" "${after}" _end)
        if(_end EQUAL -1)
            message(FATAL_ERROR "The 65816 core changed near: ${after}")
        endif()
        string(SUBSTRING "${_tail}" 0 ${_end} _reference)
        string(SUBSTRING "${_tail}" ${_end} -1 _tail)
    else()
        set(_reference "${_tail}\n")
        set(_tail "")
    endif()
    set(${text_var} "${_head}#if defined(LUFIA2_HAVE_CPU_REFERENCE)\n${_reference}#endif\n\n${_tail}" PARENT_SCOPE)
endfunction()

# Product builds keep the register and flag helpers but no opcode dispatch.
function(lufia2_prepare_native_cpu_steps sources_var core_root)
    set(_sources "${${sources_var}}")
    set(_core "${core_root}/runner/src/snes/interp816.c")
    list(FIND _sources "${_core}" _index)
    if(_index EQUAL -1)
        message(FATAL_ERROR "Native CPU steps require the pinned 65816 core")
    endif()

    file(READ "${_core}" _text)
    string(REPLACE "\r\n" "\n" _text "${_text}")
    _lufia2_guard_cpu_reference(_text "static const int cyclesPerOpcode[256] = {"
        "static uint8_t interp816_read(Interp816* cpu, uint32_t adr);")
    _lufia2_guard_cpu_reference(_text "static void interp816_write(Interp816* cpu, uint32_t adr, uint8_t val);"
        "// addressing modes and opcode functions not declared")
    _lufia2_guard_cpu_reference(_text "static void interp816_write(Interp816* cpu, uint32_t adr, uint8_t val) {"
        "Interp816* interp816_init(")
    _lufia2_guard_cpu_reference(_text "int interp816_runOpcode(Interp816* cpu) {"
        "uint8_t interp816_getFlags(Interp816* cpu) {")
    _lufia2_guard_cpu_reference(_text "static void interp816_setZN(Interp816* cpu, uint16_t value, bool byte) {" "")
    string(PREPEND _text "#define LUFIA2_NATIVE_CPU_ONLY 1\n#include \"decomp_bridge/cpu_reference.h\"\n")
    set(_output "${CMAKE_BINARY_DIR}/generated/lufia2-native-cpu/interp816.c")
    file(CONFIGURE OUTPUT "${_output}" CONTENT "${_text}" @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_core}")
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
