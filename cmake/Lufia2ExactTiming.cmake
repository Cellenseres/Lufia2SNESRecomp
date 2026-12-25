include_guard(GLOBAL)

option(LUFIA2_ENABLE_EXACT_TIMING
    "Charge every guest instruction its hardware time; OFF trades accuracy for speed" ON)

function(_lufia2_replace_exact_range text_var first last replacement)
    set(_text "${${text_var}}")
    string(FIND "${_text}" "${first}" _begin)
    string(FIND "${_text}" "${first}" _duplicate REVERSE)
    if(_begin EQUAL -1 OR NOT _begin EQUAL _duplicate)
        message(FATAL_ERROR "Exact timing seam must match exactly once: ${first}")
    endif()
    string(SUBSTRING "${_text}" 0 ${_begin} _head)
    string(SUBSTRING "${_text}" ${_begin} -1 _tail)
    string(FIND "${_tail}" "${last}" _end)
    if(_end EQUAL -1)
        message(FATAL_ERROR "Exact timing seam has no end: ${last}")
    endif()
    string(SUBSTRING "${_tail}" ${_end} -1 _tail)
    set(${text_var} "${_head}${replacement}${_tail}" PARENT_SCOPE)
endfunction()

# Whole-function replacements charge less time than the code they replace.
# Exact builds run the generated instruction steps instead.
function(lufia2_compose_exact_timing text_var)
    set(_text "${${text_var}}")
    _lufia2_replace_exact_range(_text
        "        if (Lufia2IsOwnedEntry(pc_before) && auto_quiescent"
        "        /* IRQs are sampled between instructions." "")
    _lufia2_replace_exact_range(_text
        "        const NativeFrameOwner frame_owner = Lufia2FrameOwnerAt(pc_before);"
        "        const int instruction = policy->read_opcode(cpu, pc_before);" "")
    _lufia2_replace_exact_range(_text
        "        int _cyc = !stop_on_rti ? 0 : Lufia2DecompNmiRunCallBoundary("
        "        if (!_cyc && !n_stop && !trace && !dtrace && !wlog_state_sync && !s_interp_pctrace &&\n            !g_interp_bridge_pc_hook && !Lufia2NativeObserversActive() && g_snes && !g_snes->inIrq &&"
        "        int _cyc = 0;\n")
    _lufia2_replace_exact_range(_text
        "        uint32_t _l2_resume_return = 0u;"
        "        if (is_call || _l2_resume_return || _l2_menu_return) {"
        "        const uint32_t _l2_resume_return = 0u;\n        const uint32_t _l2_menu_return = 0u;\n")
    _lufia2_replace_native_seam(_text
        "            const int bounce_ok =\n"
        "            const int bounce_ok = 0 &&\n")
    _lufia2_replace_exact_range(_text
        "        if (stop_on_rti && entry_pc24 == 0x00862du && !yield_pc && !n_stop &&\n            op == 0x60u"
        "        if (is_ret && !yield_pc && !stop_on_rti) {" "")
    _lufia2_replace_exact_range(_text
        "    if (stop_on_rti && entry_pc24 == 0x00862du && !yield_pc && !n_stop) {\n        entry_steps ="
        "    if (!finished)\n        _r = RunGuestBoundary(policy"
        "    const bool finished = false;\n    const uint64_t entry_write_epoch = g_interp_bridge_write_epoch;\n    const uint64_t entry_dynamic_epoch = s_interp_dynamic_progress_epoch;\n")
    set(${text_var} "${_text}" PARENT_SCOPE)
endfunction()

# Absolute and indirect indexed reads take one more cycle on a page crossing
# or with 16-bit index registers. Stores already include that cycle.
function(lufia2_prepare_reference_index_cycles sources_var core_root)
    set(_core "${core_root}/runner/src/snes/interp816.c")
    set(_sources "${${sources_var}}")
    list(FIND _sources "${_core}" _index)
    if(_index EQUAL -1)
        message(FATAL_ERROR "Index timing requires the pinned 65816 core")
    endif()
    file(READ "${_core}" _text)
    string(REPLACE "\r\n" "\n" _text "${_text}")
    set(_old "  if(write ? (!cpu->xf || crossed) : crossed) cpu->cyclesUsed++;")
    string(REPLACE "${_old}" "" _removed "${_text}")
    string(LENGTH "${_text}" _before)
    string(LENGTH "${_removed}" _after)
    string(LENGTH "${_old}" _length)
    math(EXPR _matches "(${_before} - ${_after}) / ${_length}")
    if(NOT _matches EQUAL 3)
        message(FATAL_ERROR "Index timing expected three addressing modes")
    endif()
    string(REPLACE "${_old}" "  if(!write && (!cpu->xf || crossed)) cpu->cyclesUsed++;" _text "${_text}")
    set(_output "${CMAKE_BINARY_DIR}/generated/lufia2-reference-cpu/interp816.c")
    file(CONFIGURE OUTPUT "${_output}" CONTENT "${_text}" @ONLY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_core}")
    get_filename_component(_directory "${_core}" DIRECTORY)
    foreach(_property INCLUDE_DIRECTORIES COMPILE_DEFINITIONS COMPILE_OPTIONS)
        get_source_file_property(_value "${_core}" ${_property})
        if(NOT _value STREQUAL "NOTFOUND")
            set_property(SOURCE "${_output}" PROPERTY ${_property} "${_value}")
        endif()
    endforeach()
    set_property(SOURCE "${_output}" APPEND PROPERTY INCLUDE_DIRECTORIES "${_directory}")
    if(NOT WIN32)
        set_property(SOURCE "${_output}" PROPERTY COMPILE_OPTIONS "-include;time.h")
    endif()
    list(REMOVE_AT _sources ${_index})
    list(INSERT _sources ${_index} "${_output}")
    set(${sources_var} "${_sources}" PARENT_SCOPE)
endfunction()
