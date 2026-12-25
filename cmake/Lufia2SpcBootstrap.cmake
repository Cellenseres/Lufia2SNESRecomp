include_guard(GLOBAL)

include("${CMAKE_SOURCE_DIR}/lib/snesrecomp-platform/cmake/SnesRecompSourceContract.cmake")
option(LUFIA2_ENABLE_SPC_REFERENCE "Allow the SPC700 reference interpreter in this build" OFF)

function(lufia2_prepare_spc_bootstrap sources_var core_root)
    set(_sources "${${sources_var}}")
    set(_input "${CMAKE_BINARY_DIR}/generated/apu-program/apu.c")
    list(FIND _sources "${_input}" _index)
    if(_index EQUAL -1)
        message(FATAL_ERROR "SPC bootstrap requires the reviewed APU program overlay")
    endif()

    file(READ "${_input}" _text)
    string(PREPEND _text "#include \"lufia2_spc_boot.h\"\n#include \"lufia2_spc_native.h\"\n#include \"lufia2_spc_resume.h\"\n")
    _snesrecomp_apu_program_edit(_text
        "#include \"apu_program_internal.h\""
        "#include \"apu_program_internal.h\"\nstatic void PrepareNativeSpcTransfer(void);\nstatic unsigned RunNativeSpcTransfer(Apu *apu);")
    _snesrecomp_apu_program_edit(_text
        "  apu_clearPortQueue(apu);\n  return apu;"
        "  apu_clearPortQueue(apu);\n  PrepareNativeSpcTransfer();\n  return apu;")
    _snesrecomp_apu_program_edit(_text
        "  return sr_apu_program_take_over(apu) ? 1u : (uint8_t)spc_runOpcode(apu->spc);"
        [=[  if (sr_apu_program_take_over(apu))
    return 1u;
  return (uint8_t)RunNativeSpcTransfer(apu);]=])

    if(NOT LUFIA2_ENABLE_SPC_REFERENCE)
        string(REGEX REPLACE "static const uint8_t bootRom\\[0x40\\] = {[^}]*};\n\n?" "" _without_rom "${_text}")
        if(_without_rom STREQUAL _text)
            message(FATAL_ERROR "SPC boot ROM table does not match the reviewed APU")
        endif()
        set(_text "${_without_rom}")
        _snesrecomp_apu_program_edit(_text
            "  if(apu->romReadable && adr >= 0xffc0) {\n    return bootRom[adr - 0xffc0];\n  }\n" "")
    endif()

    string(APPEND _text [=[

#if defined(LUFIA2_ENABLE_SPC_REFERENCE)
static bool s_reference_spc;
#endif

static void PrepareNativeSpcTransfer(void) {
    if (sr_apu_program_control.program)
        return;
#if defined(LUFIA2_ENABLE_SPC_REFERENCE)
    s_reference_spc = Lufia2SpcReferenceRequested();
    if (s_reference_spc)
        return;
#endif
    Lufia2SpcNativeInstall();
}

static unsigned RunNativeSpcTransfer(Apu *apu) {
    extern bool g_fail;
    if (sr_apu_program_control.program) {
        unsigned cycles = Lufia2SpcBootStep(apu);
        if (!cycles)
            cycles = Lufia2SpcResumeInstruction(apu->spc);
        if (cycles)
            return cycles;
        fprintf(stderr, "[lufia2] missing native SPC instruction at $%04X\n",
                (unsigned)apu->spc->pc);
    } else {
#if defined(LUFIA2_ENABLE_SPC_REFERENCE)
        if (s_reference_spc)
            return spc_runOpcode(apu->spc);
#endif
        if (!g_fail)
            fprintf(stderr, "[lufia2] native SPC driver unavailable\n");
    }
    g_fail = true;
    apu->spc->stopped = true;
    return 1u;
}
]=])

    set(_output "${CMAKE_BINARY_DIR}/generated/lufia2-spc-bootstrap/apu.c")
    file(CONFIGURE OUTPUT "${_output}" CONTENT "${_text}" @ONLY)
    snesrecomp_platform_copy_source_contract("${_input}" "${_output}")
    get_source_file_property(_includes "${_input}" INCLUDE_DIRECTORIES)
    if(NOT _includes STREQUAL "NOTFOUND")
        set_source_files_properties("${_output}" PROPERTIES INCLUDE_DIRECTORIES "${_includes}")
    endif()
    if(LUFIA2_ENABLE_SPC_REFERENCE)
        set_property(SOURCE "${_output}" "${CMAKE_SOURCE_DIR}/src/lufia2_spc_native.c"
            "${CMAKE_SOURCE_DIR}/src/diagnostics/lufia2_decoder_trace.c"
            APPEND PROPERTY COMPILE_DEFINITIONS LUFIA2_ENABLE_SPC_REFERENCE=1)
    else()
        message(STATUS "SPC reference interpreter disabled; LUFIA2_SPC_INTERPRETED needs a reference build")
    endif()
    list(REMOVE_AT _sources ${_index})
    set(_boot "${CMAKE_SOURCE_DIR}/src/lufia2_spc_boot.c")
    list(INSERT _sources ${_index} "${_output}" "${_boot}")
    set_property(SOURCE "${_boot}" APPEND PROPERTY INCLUDE_DIRECTORIES
        "${core_root}/runner/src" "${core_root}/runner/src/snes")

    set(_spc_input "${core_root}/runner/src/snes/spc.c")
    list(FIND _sources "${_spc_input}" _spc_index)
    if(_spc_index EQUAL -1)
        message(FATAL_ERROR "SPC resume requires the pinned SPC core")
    endif()
    file(READ "${_spc_input}" _spc_text)
    string(REPLACE "\r\n" "\n" _spc_text "${_spc_text}")
    string(SHA256 _spc_hash "${_spc_text}")
    if(NOT _spc_hash STREQUAL "f4bafd70c3b32b6c0b605f3d8c0b79b621091a19ca1648a7a56f68d116768cb9")
        message(FATAL_ERROR "Review SPC resume against the changed SPC core: ${_spc_hash}")
    endif()

    set(_trace_start [=[
  if (s_spc_trace_on < 0)
    s_spc_trace_on = getenv("SNESRECOMP_SPC_TRACE") ? 1 : 0;
  if (s_spc_trace_on) {
    s_spc_trace_pc[s_spc_trace_head] = (uint16_t)(spc->pc - 1);
    s_spc_trace_op[s_spc_trace_head] = opcode;
    s_spc_trace_head = (s_spc_trace_head + 1) % SPC_TRACE_RING;
    if (s_spc_trace_count < SPC_TRACE_RING) s_spc_trace_count++;
  }
]=])
    set(_trace_end [=[
  if (spc->stopped && s_spc_trace_on) {
    fprintf(stderr, "[spc] HALT at pc=%04x opcode=%02x (%s) after %u traced insns\n",
            (unsigned)(spc->pc - 1), opcode,
            opcode == 0xef ? "SLEEP" : (opcode == 0xff ? "STOP" : "other"),
            s_spc_trace_count);
    uint32_t n = s_spc_trace_count < SPC_TRACE_RING ? s_spc_trace_count : SPC_TRACE_RING;
    uint32_t first = 0;  /* dump the whole ring */
    uint32_t start = (s_spc_trace_head + SPC_TRACE_RING - n) % SPC_TRACE_RING;
    for (uint32_t k = first; k < n; k++) {
      uint32_t idx = (start + k) % SPC_TRACE_RING;
      fprintf(stderr, "[spc] %04x: %02x\n", s_spc_trace_pc[idx], s_spc_trace_op[idx]);
    }
    s_spc_trace_count = 0;  /* dump once */
  }
]=])
    _snesrecomp_apu_program_edit(_spc_text "${_trace_start}" "  SpcTraceBefore(spc, opcode);\n")
    _snesrecomp_apu_program_edit(_spc_text "${_trace_end}" "  SpcTraceAfter(spc, opcode);\n")
    string(CONCAT _trace_wrapper
        "static void SpcTraceBefore(Spc *spc, uint8_t opcode) {\n${_trace_start}}\n\n"
        "static void SpcTraceAfter(Spc *spc, uint8_t opcode) {\n${_trace_end}}\n\n"
        "int spc_runOpcode(Spc* spc) {")
    _snesrecomp_apu_program_edit(_spc_text "int spc_runOpcode(Spc* spc) {" "${_trace_wrapper}")

    if(NOT LUFIA2_ENABLE_SPC_REFERENCE)
        string(FIND "${_spc_text}" "int spc_runOpcode(Spc* spc) {" _reference_begin)
        string(FIND "${_spc_text}" "static uint8_t spc_readOpcode(Spc* spc) {" _reference_end)
        if(_reference_begin LESS 0 OR _reference_end LESS_EQUAL _reference_begin)
            message(FATAL_ERROR "SPC reference opcode entry does not match the reviewed core")
        endif()
        string(SUBSTRING "${_spc_text}" 0 ${_reference_begin} _spc_prefix)
        string(SUBSTRING "${_spc_text}" ${_reference_end} -1 _spc_tail)
        string(CONCAT _spc_text "${_spc_prefix}" "${_spc_tail}")
        _snesrecomp_apu_program_edit(_spc_text
            "  spc->pc = spc_read(spc, 0xfffe) | (spc_read(spc, 0xffff) << 8);"
            "  spc->pc = LUFIA2_SPC_BOOT_ENTRY;")
    endif()

    string(PREPEND _spc_text "#include \"lufia2_spc_boot.h\"\n#include \"lufia2_spc_resume.h\"\n")
    if(LUFIA2_ENABLE_SPC_REFERENCE)
        string(PREPEND _spc_text "#define LUFIA2_ENABLE_SPC_REFERENCE 1\n")
    endif()
    set(_spc_directory "${CMAKE_BINARY_DIR}/generated/lufia2-spc-bootstrap")
    set(_spc_cycle_model "${_spc_directory}/spc_cycle_model.c")
    file(CONFIGURE OUTPUT "${_spc_cycle_model}" CONTENT "${_spc_text}" @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_spc_input}")

    set(_spc_generator "${CMAKE_SOURCE_DIR}/scripts/native_spc_resume.py")
    set(_spc_resume_map "${CMAKE_SOURCE_DIR}/scripts/spc_resume_map.json")
    set(_spc_output "${_spc_directory}/spc.c")
    add_custom_command(OUTPUT "${_spc_output}"
        COMMAND "${Python3_EXECUTABLE}" "${_spc_generator}" "${_spc_cycle_model}"
            "${_spc_resume_map}" "${_spc_output}"
        DEPENDS "${_spc_generator}" "${_spc_cycle_model}" "${_spc_resume_map}"
        COMMENT "Generating native SPC700 resume code"
        VERBATIM)
    snesrecomp_platform_copy_source_contract("${_spc_input}" "${_spc_output}")
    get_source_file_property(_spc_includes "${_spc_input}" INCLUDE_DIRECTORIES)
    if(NOT _spc_includes STREQUAL "NOTFOUND")
        set_source_files_properties("${_spc_output}" PROPERTIES INCLUDE_DIRECTORIES "${_spc_includes}")
    endif()
    set_property(SOURCE "${_spc_output}" APPEND PROPERTY INCLUDE_DIRECTORIES "${core_root}/runner/src/snes")
    list(REMOVE_AT _sources ${_spc_index})
    list(INSERT _sources ${_spc_index} "${_spc_output}")

    set(${sources_var} "${_sources}" PARENT_SCOPE)
endfunction()
