function(lufia2_install_field_return_runtime target sources_var bridge_text_var bridge_suffix_var)
    set(sources "${${sources_var}}")
    set(bridge_text "${${bridge_text_var}}")
    set(bridge_suffix "${${bridge_suffix_var}}")
    set(_field_runtime_source "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_return_runtime.c")
    list(APPEND sources "${_field_runtime_source}")
    set(_field_runtime_definitions)
    foreach(_feature IN ITEMS
        LUFIA2_DIRECT_FIELD_PREPARATION_OPCODE_WINDOW
        LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN
        LUFIA2_HAVE_BATTLE_INPUT_UPKEEP
        LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS
        LUFIA2_HAVE_DIRECT_ACTOR_SLOT_ENTRY
        LUFIA2_HAVE_DIRECT_CURSOR_SLIDE
        LUFIA2_HAVE_DIRECT_FIELD_PREPARATION
        LUFIA2_HAVE_DIRECT_FIELD_SERVICES
        LUFIA2_HAVE_DIRECT_FIELD_TEXT
        LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT
        LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN
        LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN
        LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME
        LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP
        LUFIA2_HAVE_DIRECT_MUSIC_CACHE_SPANS
        LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE
        LUFIA2_HAVE_DIRECT_PLAYER_PROBE
        LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION
        LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET
        LUFIA2_HAVE_DIRECT_SCENE_REBUILD_FLAGS
        LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN
        LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN
        LUFIA2_HAVE_LOGO_WAIT_BATCH
        LUFIA2_HAVE_MENU_BUFFER_SPANS
        LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS
        LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS
        LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS
        LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS
        LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS
        LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS
        LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK
        LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS
        LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS
        LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP
        LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER
        LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT
        LUFIA2_HAVE_NATIVE_COUNTER_WAIT
        LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS
        LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME
        LUFIA2_HAVE_NATIVE_FIELD_WAITS
        LUFIA2_HAVE_NATIVE_FRAME_DECISIONS
        LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS
        LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS
        LUFIA2_HAVE_NATIVE_SCENE_WAITS
        LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS
        LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS
        LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER
        LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL
        LUFIA2_HAVE_SAVE_BUFFER_SPANS)
        if("${bridge_text}${bridge_suffix}" MATCHES "#define ${_feature} 1[\n\r]")
            list(APPEND _field_runtime_definitions "${_feature}=1")
        endif()
    endforeach()
    if("LUFIA2_HAVE_NATIVE_BATTLE_TARGET_RECORD_STEPS=1" IN_LIST _definitions)
        list(APPEND _field_runtime_definitions "LUFIA2_HAVE_NATIVE_BATTLE_TARGET_RECORD_STEPS=1")
    endif()
    foreach(_clock IN ITEMS action_clear_clock effect_clear_clock battle_target_marker_clock battle_target_name_clock)
        if("${bridge_text}" MATCHES "/${_clock}[.]h\"")
            string(TOUPPER "${_clock}" _clock_define)
            list(APPEND _field_runtime_definitions "LUFIA2_FIELD_RUNTIME_${_clock_define}=1")
        endif()
    endforeach()
    set_property(SOURCE "${_field_runtime_source}"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_boundary_hooks.c" APPEND PROPERTY COMPILE_DEFINITIONS
        "$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,${target}>:${_field_runtime_definitions}>")
    string(PREPEND bridge_text "#include \"decomp_bridge/field_return_runtime.h\"\n")
    string(APPEND bridge_suffix [=[

#include "decomp_bridge/field_boundary_hooks.h"
#include "decomp_bridge/field_instruction_clock.h"
#if defined(LUFIA2_HAVE_DIRECT_FIELD_SERVICES) && defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
#include "decomp_bridge/battle_input_clock.h"
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
void Lufia2RecordFieldInstruction(const CpuState *cpu, uint32_t site, uint8_t opcode) {
    ITraceRecentEnt *recent = &g_itrace_recent[g_itrace_recent_n++ & (ITRACE_RECENT_LEN - 1)];
    *recent = (ITraceRecentEnt){.pc = site, .frame = snes_frame_counter, .sp = cpu->S, .op = opcode};
}

static bool DirectFieldTraceEnabled(void) {
    return itrace_enabled();
}

const DirectFieldAdmissionHost lufia2_field_admission_host = {
    .scheduler_depth = &s_lle_sched_depth,
    .redirect_valid = &s_pre_opcode_redirect_valid,
    .step_cap = interp_step_cap,
    .yield_bounce_enabled = lle_yield_bounce_enabled,
    .target_excluded = lle_bounce_target_excluded,
    .trace_enabled = DirectFieldTraceEnabled,
    .pc_trace = &s_interp_pctrace,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_SERVICES) && defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    .battle_input_owned = Lufia2DecompBattleInputHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_SERVICES)
    .owner_for_site = Lufia2FindDirectFieldBoundaryOwner,
#endif
};

const DirectFieldReturnHost lufia2_field_return_runtime = {
    .ready = Lufia2DirectFieldReturnReady,
    .sync_registers = sync_cpu_to_interp,
    .read_word = bridge_bus_read_word,
    .run_return = Lufia2RunClockedFieldReturn,
    .dispatch = Lufia2DispatchPairedFieldReturn,
};

#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
const FieldHookExecutionHost lufia2_field_hook_execution_host = {
    .step_cap = interp_step_cap,
    .redirect_valid = &s_pre_opcode_redirect_valid,
    .redirect_pc = &s_pre_opcode_redirect_pc24,
#if defined(LUFIA2_DIRECT_FIELD_PREPARATION_OPCODE_WINDOW)
    .opcode_window = &s_native_opcode_window_ready,
#endif
};
#endif

bool Lufia2FieldBridgeWriteWord(void *mem, uint32_t low, uint32_t high, uint16_t value, bool reversed) {
    return bridge_bus_write_word(mem, low, high, value, reversed);
}

int Lufia2FieldBridgeOwnerCrossed(uint16_t stack) {
    return interp_owner_crossed(stack);
}

long Lufia2FieldBridgeStepCap(void) {
    return interp_step_cap();
}

int Lufia2FieldBridgeBounceEnabled(void) {
    return lle_yield_bounce_enabled();
}

int Lufia2FieldBridgeBounceTargetExcluded(uint32_t site) {
    return lle_bounce_target_excluded(site);
}
#endif
]=])

    set(${sources_var} "${sources}" PARENT_SCOPE)
    set(${bridge_text_var} "${bridge_text}" PARENT_SCOPE)
    set(${bridge_suffix_var} "${bridge_suffix}" PARENT_SCOPE)
endfunction()
