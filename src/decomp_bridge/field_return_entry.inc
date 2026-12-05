#include "frame_return_host.h"
#include "direct_field_call.h"
#include "decomp_bridge/host_events.h"
#include "lufia2_map_load.h"

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
#include "lufia2/battle_effect_slot_steps.h"
#endif

#include "battle_command_continuation.h"
#include "battle_display_continuation.h"
#include "battle_effect_slot_flow.h"
#include "battle_input_continuation.h"
#include "battle_command_selection.h"
#include "battle_command_draw.h"
#include "battle_queue_transfer.h"
#include "battle_target_input.h"
#include "field_ui_requests.h"
#include "menu_panel_slide.h"
#include "battle_upload_requests.h"
#include "menu_window_request.h"
#include "menu_input_resume.h"
#include "battle_effect_dispatch.h"
#include "battle_script_frames.h"
#include "menu_redraw.h"
#include "menu_frame_waits.h"
#include "field_frame_wait_return.h"
#include "field_frame_tail.h"
#include "field_frame_services.h"
#include "field_map_routes.h"
#include "field_text_recovery.h"
#include "menu_palette_panel.h"
#include "frame_counter_wait.h"
#include "battle_party_command_tiles.h"
#include "battle_input_routes.h"
#include "battle_effect_routes.h"
#include "battle_effect_frame.h"
#include "shop_menu_resume.h"
#include "field_boundary_hooks.h"
#include "menu_selection_return.h"
#include "name_entry_return.h"
#include "battle_frame_render.h"
#include "battle_frame_upkeep.h"
#include "battle_prepared_display.h"
#include "battle_opening.h"
#include "battle_result_continuation.h"
#include "battle_round_outcome.h"
#include "battle_script_steps.h"
#include "field_fade_continuation.h"
#include "map_fade_recovery.h"
#include "field_map_recovery.h"
#include "field_contact_continuation.h"
#include "field_region_continuation.h"
#include "field_player_continuation.h"
#include "battle_target_continuation.h"
#include "field_text_continuation.h"
#include "map_install_continuation.h"
#include "map_graphics_continuation.h"
#include "map_reload_presentation.h"
#include "menu_map_reload.h"
#include "menu_frame_continuation.h"
#include "menu_counter_caller.h"
#include "palette_counter_continuation.h"
#include "menu_status_continuation.h"
#include "save_and_name_menu.h"
#include "field_scene_hooks.h"
#include "scene_actor_continuation.h"
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
#include "battle_sprite_continuation.h"
#endif

static bool Lufia2DecompRunDirectFieldReturn(CpuState *cpu, uint32_t *pc, long *steps, int *result) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    (void)result;
    return false;
#else
    const uint32_t site = 0x839012u;
    const uint32_t target = 0x838007u;
    static int traced = -1;
    if (traced < 0)
        traced = getenv("SNESRECOMP_INTERP_PCTRACE") || getenv("SNESRECOMP_INTERP_DTRACE") ||
            getenv("SNESRECOMP_WLOG_STATE") || getenv("SNESRECOMP_CYC_WATCH") ||
            getenv("SNESRECOMP_IBRWATCH");
    if (traced || itrace_enabled() || g_interp_bridge_bounce_hook ||
        cpu != &g_cpu || !cpu->ram || !g_snes || g_snes->ram != cpu->ram ||
        g_snes->inNmi || g_snes->inIrq || cpu->PB != 0x83u || cpu->S != 0x1ffdu ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 || s_interp_bounce_owner_depth ||
        s_lle_unwind_active || s_pre_opcode_redirect_valid || s_interp_bus_timing_active ||
        !s_lle_master_deadline || cpu->master_cycles >= s_lle_master_deadline ||
        interp_step_cap() < 2 || !lle_yield_bounce_enabled() ||
        !Lufia2DecompFrameRangeQuiet(site, site + 1u) ||
        lle_bounce_target_excluded(target) || !cpu_dispatch_has_entry(cpu, target) ||
        cpu_dispatch_inline_arg_bytes(target) || FramePairedCallTracks(target))
        return false;

    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    registers.mem = cpu;
    registers.sp += 2u;
    registers.pc = (uint16_t)(1u + (cpu->ram[0x1ffeu] | (cpu->ram[0x1fffu] << 8)));
    if (Lufia2FieldResumeReturn(&registers, site) != target ||
        Lufia2DecompNeedsTimedCall(site, target, &registers))
        return false;
    registers.sp = cpu->S;
    registers.pc = (uint16_t)site;
    registers.read = bridge_bus_read;
    registers.write = bridge_bus_write;
    registers.read_word = bridge_bus_read_word;
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x60u, 1u, &rom_offset))
        return false;

    const uint8_t opcode = bridge_bus_read(cpu, site);
    ITraceRecentEnt *recent = &g_itrace_recent[g_itrace_recent_n++ & (ITRACE_RECENT_LEN - 1)];
    *recent = (ITraceRecentEnt){.pc = site, .frame = snes_frame_counter, .sp = cpu->S, .op = opcode};
    const uint64_t write_epoch = g_interp_bridge_write_epoch;
    const uint64_t dynamic_epoch = s_interp_dynamic_progress_epoch;
    s_interp_bus_master = 0u;
    s_interp_bus_cycles = 0u;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    const unsigned cycles = Lufia2DecompRunFrameWaitBoundary(&registers, site, opcode);
    s_interp_bus_timing_active = 0;
    assert(cycles == 6u && Lufia2FieldResumeReturn(&registers, site) == target);
    const unsigned internal = cycles > s_interp_bus_cycles ? cycles - s_interp_bus_cycles : 0u;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, s_interp_bus_master + (uint64_t)internal * 6u);
    if (write_epoch != g_interp_bridge_write_epoch || dynamic_epoch != s_interp_dynamic_progress_epoch)
        bridge_apu_flush(cpu);
    sync_interp_to_cpu(&registers, cpu);
    *pc = target;
    ++*steps;
    if (cpu->master_cycles >= s_lle_master_deadline)
        return false;

    if (s_apu_pending_master >= bridge_bounce_flush_thresh())
        bridge_apu_flush(cpu);
    const int apu_driving = g_interp_apu_driving;
    const int bounce_base = s_interp_bounce_recomp_base;
    g_interp_apu_driving = 0;
    s_interp_bounce_recomp_base = g_recomp_stack_top;
    s_interp_bounce_owner_depth = s_interp_bridge_depth;
    ++g_interp_bridge_bounces;
    s_lle_next_unwind_is_deadline = 0;
    const RecompReturn returned = cpu_dispatch_pc_paired(cpu, target, 0u);
    s_interp_bounce_owner_depth = 0;
    s_interp_bounce_recomp_base = bounce_base;
    g_interp_apu_driving = apu_driving;
    if (returned == RECOMP_RETURN_NORMAL)
        return false;
    if (s_lle_unwind_active) {
        *result = 1;
        if (s_lle_unwind_owner_depth != s_interp_bridge_depth)
            return true;
        *pc = s_lle_unwind_pc24;
        s_lle_unwind_active = 0;
        s_lle_unwind_owner_depth = 0;
        if (!s_lle_unwind_is_deadline)
            return false;
        s_lle_unwind_is_deadline = 0;
        s_lle_resume_pc24 = *pc;
    } else {
        if (returned == RECOMP_RETURN_SKIP_1 && !interp_owner_crossed(cpu->S))
            return false;
        *result = 0;
    }
    bridge_apu_flush(cpu);
    return true;
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectFieldHook(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch,
    bool (*owns)(uint32_t, InterpPreOpcodeHook)) {
    const long room = interp_step_cap() - *steps;
    if (*steps < 0 || room < 16 || g_snes->inIrq || s_interp_bus_timing_active ||
        s_pre_opcode_redirect_valid || s_interp_continuous_read_epoch > UINT64_MAX - 16u ||
        cpu->master_cycles >= s_lle_master_deadline)
        return false;
    const FrameReturnHook *registered = FindFrameReturnHook(*pc);
    if (!registered || !owns(*pc, registered->hook))
        return false;
    const InterpPreOpcodeHook hook = registered->hook;
    const int blocked = s_frame_return_interrupt_blocked;
    const unsigned old_budget = s_frame_return_poll_opcode_budget;
#if defined(LUFIA2_DIRECT_FIELD_PREPARATION_OPCODE_WINDOW)
    const int old_window = s_native_opcode_window_ready;
    s_native_opcode_window_ready = 1;
#endif
    s_frame_return_interrupt_blocked = 0;
    s_frame_return_auto_quiescent = 1;
    s_frame_return_batch_allowed = 1;
    s_frame_return_poll_opcode_budget = room > LUFIA2_FRAME_POLL_MAX_OPCODES
        ? LUFIA2_FRAME_POLL_MAX_OPCODES : (unsigned)room;
    hook(cpu, *pc);
    s_frame_return_interrupt_blocked = blocked;
    s_frame_return_poll_opcode_budget = old_budget;
#if defined(LUFIA2_DIRECT_FIELD_PREPARATION_OPCODE_WINDOW)
    s_native_opcode_window_ready = old_window;
#endif
    if (!s_pre_opcode_redirect_valid)
        return false;
    *pc = s_pre_opcode_redirect_pc24;
    s_pre_opcode_redirect_valid = 0;
    Lufia2DecompFrameReturnContinue(steps, 1, write_epoch, dynamic_epoch);
    ++*steps;
    return true;
}
#endif

static void Lufia2DecompRunDirectFieldPreparation(CpuState *cpu, uint32_t *pc, long *steps) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
#else
    uint64_t write_epoch, dynamic_epoch;
    RunDirectFieldHook(cpu, pc, steps, &write_epoch, &dynamic_epoch,
        Lufia2DecompFieldFrameHookOwned);
#endif
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_ENTRY) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static void RunDirectActorSlotEntry(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (cpu->PB != 0x83u || g_snes->inNmi ||
        !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompActorSlotPhaseHookOwned))
        return;
    if (*pc == 0x83bba1u)
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompActorSlotPhaseHookOwned);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_SERVICES)
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
static bool BattleEffectReturnHookOwned(uint32_t, InterpPreOpcodeHook);
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
bool Lufia2DecompBattleQueueHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
bool Lufia2DecompTurnDisplayRegionHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

static bool MapLoadCommitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x83b580u && hook == Lufia2DecompMapLoadCommitBoundary;
}

bool Lufia2DecompActorFinePositionHookOwned(uint32_t, InterpPreOpcodeHook);

bool Lufia2DecompDecompressHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompTilemapStepHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompBattleCommandLoopHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompSpriteOverlayHookOwned(uint32_t, InterpPreOpcodeHook);
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
bool Lufia2DecompBattleDisplayHookOwned(uint32_t, InterpPreOpcodeHook);
#endif


#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
void Lufia2DecompMenuNumber(CpuState *, uint32_t);

static bool MenuWindowNumberHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x808922u && hook == Lufia2DecompMenuNumber;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
bool Lufia2DecompTextStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

bool Lufia2DecompBattleMultiplyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompBattleTilemapHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompSoundBoundaryHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2DecompBattleTurnSupportHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
bool Lufia2DecompSceneSlotResetHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompSceneClaimStepHookOwned(uint32_t, InterpPreOpcodeHook);
#endif

typedef bool (*FieldBoundaryHookOwned)(uint32_t, InterpPreOpcodeHook);

static const FieldBoundaryHookOwned field_boundary_hooks[FIELD_BOUNDARY_HOOK_COUNT] = {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    [FIELD_BOUNDARY_MENU_SAVE_WAIT] = Lufia2DecompMenuWaitSaveHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
    [FIELD_BOUNDARY_SCENE_SLOT_RESET] = Lufia2DecompSceneSlotResetHookOwned,
    [FIELD_BOUNDARY_SCENE_SLOT_CLAIM] = Lufia2DecompSceneClaimStepHookOwned,
#endif
    [FIELD_BOUNDARY_BATTLE_TURN_SUPPORT] = Lufia2DecompBattleTurnSupportHookOwned,
    [FIELD_BOUNDARY_SOUND] = Lufia2DecompSoundBoundaryHookOwned,
    [FIELD_BOUNDARY_BATTLE_TILEMAP] = Lufia2DecompBattleTilemapHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    [FIELD_BOUNDARY_MENU_NUMBER] = MenuWindowNumberHookOwned,
#endif
    [FIELD_BOUNDARY_SPRITE_OVERLAY] = Lufia2DecompSpriteOverlayHookOwned,
    [FIELD_BOUNDARY_DECOMPRESSION] = Lufia2DecompDecompressHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
    [FIELD_BOUNDARY_FIELD_FRAME] = Lufia2DecompFieldFrameHookOwned,
#endif
    [FIELD_BOUNDARY_ACTOR_FINE_POSITION] = Lufia2DecompActorFinePositionHookOwned,
    [FIELD_BOUNDARY_FIELD_REBUILD] = Lufia2DecompFieldRebuildHookOwned,
    [FIELD_BOUNDARY_FIELD_TILEMAP] = Lufia2DecompTilemapStepHookOwned,
    [FIELD_BOUNDARY_MAP_LOAD_COMMIT] = MapLoadCommitHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    [FIELD_BOUNDARY_TURN_DISPLAY] = Lufia2DecompTurnDisplayRegionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
    [FIELD_BOUNDARY_BATTLE_QUEUE] = Lufia2DecompBattleQueueHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    [FIELD_BOUNDARY_FRAME_DECISION] = Lufia2DecompFrameDecisionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
    [FIELD_BOUNDARY_BATTLE_DISPLAY] = Lufia2DecompBattleDisplayHookOwned,
#endif
#if defined(LUFIA2_BATTLE_TARGET_MARKER_CLOCK_H)
    [FIELD_BOUNDARY_TARGET_MARKER] = Lufia2DecompTargetMarkerHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    [FIELD_BOUNDARY_FIELD_TEXT] = Lufia2DecompTextStepHookOwned,
#endif
    [FIELD_BOUNDARY_FIELD_REGION] = Lufia2DecompFieldRegionHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    [FIELD_BOUNDARY_FIELD_TRIGGER] = Lufia2DecompFieldTriggerFrontHookOwned,
#endif
    [FIELD_BOUNDARY_BATTLE_MULTIPLY] = Lufia2DecompBattleMultiplyHookOwned,
    [FIELD_BOUNDARY_SWIRL_RIM] = Lufia2DecompSwirlRimHookOwned,
    [FIELD_BOUNDARY_SWIRL_HDMA] = Lufia2DecompSwirlHdmaHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    [FIELD_BOUNDARY_COUNTER_WAIT] = Lufia2NativeCounterWaitHookOwned,
#endif
    [FIELD_BOUNDARY_TARGET_CURSOR] = Lufia2DecompTargetCursorHookOwned,
    [FIELD_BOUNDARY_EVENT_TIMER] = Lufia2DecompEventTimerStepHookOwned,
    [FIELD_BOUNDARY_BATTLE_PARTY_INPUT] = Lufia2DecompBattlePartyInputHookOwned,
    [FIELD_BOUNDARY_BATTLE_TARGET_INPUT] = Lufia2DecompBattleTargetInputHookOwned,
#if defined(LUFIA2_BATTLE_TARGET_NAME_CLOCK_H)
    [FIELD_BOUNDARY_TARGET_NAME] = Lufia2DecompTargetNameHookOwned,
#endif
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    [FIELD_BOUNDARY_BEGIN_EFFECT_SLOT] = Lufia2DecompEffectBeginSlotHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    [FIELD_BOUNDARY_EFFECT_BACKGROUND] = Lufia2DecompEffectBackgroundHookOwned,
    [FIELD_BOUNDARY_EFFECT_RETURN] = BattleEffectReturnHookOwned,
#endif
#if defined(LUFIA2_EFFECT_CLEAR_CLOCK_H)
    [FIELD_BOUNDARY_EFFECT_CLEAR] = Lufia2DecompEffectClearHookOwned,
#endif
    [FIELD_BOUNDARY_BATTLE_RESULT] = Lufia2DecompBattleResultHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    [FIELD_BOUNDARY_ACTOR_SLOT] = Lufia2DecompActorSlotPhaseHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    [FIELD_BOUNDARY_BATTLE_INPUT] = Lufia2DecompBattleInputHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    [FIELD_BOUNDARY_EFFECT_SLOT] = Lufia2DecompEffectSlotHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    [FIELD_BOUNDARY_ACTOR_RECORD] = Lufia2DecompActorRecordOffsetsHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    [FIELD_BOUNDARY_PLAYER_STEP] = Lufia2DecompPlayerStepHookOwned,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    [FIELD_BOUNDARY_MENU_CURSOR_POLL] = Lufia2DecompCursorPollHookOwned,
#endif
    [FIELD_BOUNDARY_FRAME_RESTORE] = Lufia2DecompFrameRestoreHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    [FIELD_BOUNDARY_EFFECT_DISPATCH] = Lufia2DecompEffectDispatchHookOwned,
#endif
    [FIELD_BOUNDARY_COMMAND_TILE] = Lufia2DecompCommandTileHookOwned,
    [FIELD_BOUNDARY_BATTLE_COMMAND_LOOP] = Lufia2DecompBattleCommandLoopHookOwned,
    [FIELD_BOUNDARY_BATTLE_COMMAND_INPUT] = Lufia2DecompBattleCommandInputHookOwned,
};

static bool DirectFieldBoundaryReadyWithHook(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap, bool (*owns_hook)(uint32_t, InterpPreOpcodeHook)) {
    if (steps >= step_cap || cpu->master_cycles >= s_lle_master_deadline ||
        g_snes->inNmi || g_snes->inIrq || g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        cpu->emulation || cpu->S < 0x1f03u || cpu->S > 0x1fffu ||
        g_interp_bridge_bounce_hook || s_interp_bus_timing_active ||
        s_pre_opcode_redirect_valid || s_lle_unwind_active || s_frame_paired_call.cpu)
        return false;
    const FieldBoundaryHookOwned registered = field_boundary_hooks[Lufia2FieldBoundaryHookFor(site)];
    return Lufia2DecompFrameRangeAllows(site, site + length, registered ? registered : owns_hook);
}

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN)
bool Lufia2DecompSelectResumeHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

bool DirectFieldBoundaryReady(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap) {
    return DirectFieldBoundaryReadyWithHook(cpu, site, length, steps, step_cap, NULL);
}

Interp816 DirectFieldRegisters(CpuState *cpu, uint32_t site) {
    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    registers.mem = cpu;
    registers.read = bridge_bus_read;
    registers.write = bridge_bus_write;
    registers.read_word = bridge_bus_read_word;
    registers.k = (uint8_t)(site >> 16);
    registers.pc = (uint16_t)site;
    return registers;
}

void RunDirectFieldBoundary(CpuState *cpu, Interp816 *registers, uint32_t site,
    uint8_t opcode, unsigned expected_cycles, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t)) {
    /* The loop normally performs an untimed read before the timed call. */
    (void)bridge_bus_read(cpu, site);
    ITraceRecentEnt *recent = &g_itrace_recent[g_itrace_recent_n++ & (ITRACE_RECENT_LEN - 1)];
    *recent = (ITraceRecentEnt){.pc = site, .frame = snes_frame_counter, .sp = cpu->S, .op = opcode};
    s_interp_bus_master = 0u;
    s_interp_bus_cycles = 0u;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    const unsigned cycles = run_boundary(registers, site, opcode);
    s_interp_bus_timing_active = 0;
    assert(cycles && (!expected_cycles || cycles == expected_cycles));
    const unsigned internal = cycles > s_interp_bus_cycles ? cycles - s_interp_bus_cycles : 0u;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, s_interp_bus_master + (uint64_t)internal * 6u);
    if (*write_epoch != g_interp_bridge_write_epoch || *dynamic_epoch != s_interp_dynamic_progress_epoch) {
        *write_epoch = g_interp_bridge_write_epoch;
        *dynamic_epoch = s_interp_dynamic_progress_epoch;
        bridge_apu_flush(cpu);
        *steps = 0;
    }
    sync_interp_to_cpu(registers, cpu);
}

static DirectFieldCallFlow DispatchDirectFieldCall(CpuState *cpu, uint32_t *pc, uint32_t target,
    uint32_t return_pc, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (s_apu_pending_master >= bridge_bounce_flush_thresh())
        bridge_apu_flush(cpu);
    const int apu_driving = g_interp_apu_driving;
    const int bounce_base = s_interp_bounce_recomp_base;
    const int auto_quiescent = s_frame_return_auto_quiescent;
    const FramePairedCallContext previous = s_frame_paired_call;
    const uint32_t previous_return = s_frame_paired_return_pc;
    const bool tracked = FramePairedCallTracks(target);
    g_interp_apu_driving = 0;
    s_interp_bounce_recomp_base = g_recomp_stack_top;
    s_interp_bounce_owner_depth = s_interp_bridge_depth;
    ++g_interp_bridge_bounces;
    if (tracked) {
        s_frame_return_auto_quiescent = 1;
        s_frame_paired_call = (FramePairedCallContext){cpu, target & 0x7fffffu,
            FramePairedCallBlocked(target, false, true, false, step_cap - *steps),
            steps, write_epoch, dynamic_epoch};
        s_frame_paired_return_pc = return_pc;
    }
    s_lle_next_unwind_is_deadline = 0;
    const RecompReturn returned = cpu_dispatch_pc_paired(cpu, target, frame_size);
    if (tracked) {
        s_frame_paired_call = previous;
        s_frame_paired_return_pc = previous_return;
        s_frame_return_auto_quiescent = auto_quiescent;
    }
    s_interp_bounce_owner_depth = 0;
    s_interp_bounce_recomp_base = bounce_base;
    g_interp_apu_driving = apu_driving;
    ++*steps;
    if (returned != RECOMP_RETURN_NORMAL) {
        if (s_lle_unwind_active) {
            *result = 1;
            if (s_lle_unwind_owner_depth != s_interp_bridge_depth)
                return DIRECT_FIELD_CALL_FINISHED;
            *pc = s_lle_unwind_pc24;
            s_lle_unwind_active = 0;
            s_lle_unwind_owner_depth = 0;
            if (!s_lle_unwind_is_deadline)
                return DIRECT_FIELD_CALL_HANDOFF;
            s_lle_unwind_is_deadline = 0;
            s_lle_resume_pc24 = *pc;
            bridge_apu_flush(cpu);
            return DIRECT_FIELD_CALL_FINISHED;
        }
        if (returned != RECOMP_RETURN_SKIP_1 || interp_owner_crossed(cpu->S)) {
            *result = 0;
            bridge_apu_flush(cpu);
            return DIRECT_FIELD_CALL_FINISHED;
        }
    }
    *pc = return_pc;
    return DIRECT_FIELD_CALL_NEXT;
}
DirectFieldCallFlow RunDirectFieldCall(CpuState *cpu, uint32_t *pc,
    uint32_t target, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t)) {
    static const DirectFieldCallHost host = {
        .target_excluded = lle_bounce_target_excluded,
        .dispatch = DispatchDirectFieldCall,
    };
    return Lufia2RunDirectFieldCall(&host, cpu, pc, target, frame_size, steps,
        step_cap, write_epoch, dynamic_epoch, result, run_boundary);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "actor_record_continuation.h"


#include "actor_slot_traversal.h"
#include "field_player_slot.h"

static DirectFieldCallFlow RunDirectActorSlotCalls(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const ActorSlotTraversalHost host = {
        .resume_record = Lufia2ResumeActorRecord,
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
        .resume_probe = Lufia2RunActorPlayerProbe,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
        .resume_player = Lufia2RunPlayerSlotContinuation,
        .resume_nested_record = Lufia2ResumeNestedActorRecord,
#endif
    };
    return Lufia2RunActorSlotTraversal(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool RunDirectMapGraphicsInstructions(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint32_t begin, uint32_t end);
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)

#endif




#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
#include "field_event_timer.h"

static bool ResumeDirectFieldEventTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
static bool RunDirectFieldIdleBody(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

#include "field_trigger_continuation.h"

static const FieldTriggerHost field_trigger = {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    .resume_event_timer = ResumeDirectFieldEventTimer,
    .resume_idle = RunDirectFieldIdleBody,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .resume_graphics = true,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .resume_return = true,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    .resume_player_probe = Lufia2ResumeFieldPlayerProbe,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    .resume_region_owner = RunNativeFieldRegionOwner,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    .resume_region_children = true,
#endif
};

static DirectFieldCallFlow RunDirectFieldContactTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack,
    uint16_t return_word, int *result) {
    return Lufia2RunFieldContactTail(&field_trigger, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, parent_stack, return_word, result);
}

static DirectFieldCallFlow RunDirectFieldTriggerFront(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t return_word, int *result) {
    return Lufia2RunFieldTriggerFront(&field_trigger, cpu, pc, steps, cap, write_epoch, dynamic_epoch, return_word, result);
}

#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

bool FinishDirectWait(CpuState *cpu, uint32_t pc, long steps, long step_cap, int *result) {
    if (steps >= step_cap || !s_lle_master_deadline || cpu->master_cycles < s_lle_master_deadline)
        return false;

    s_lle_resume_pc24 = pc;
    cpu_mirrors_to_p(cpu);
    bridge_apu_flush(cpu);
    *result = 1;
    return true;
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool FieldFrameWaitDeadlineReached(const CpuState *cpu) {
    return cpu->master_cycles >= s_lle_master_deadline;
}

static bool RunDirectFieldWait(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldFramePollHost host = {
        .deadline_reached = FieldFrameWaitDeadlineReached,
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
    };
    return Lufia2RunFieldFrameWait(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

static bool ResumeDirectFieldFrameTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldFrameTailHost host = {
        .status_request = Lufia2ResumeFieldStatusRequest,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        .resume_wait = RunDirectFieldWait,
#endif
    };
    return Lufia2ResumeFieldFrameTail(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif


static bool MenuWorldWaitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x8293c6u || pc == 0x8293c8u || pc == 0x8293cau ||
        pc == 0x868b4cu || pc == 0x868b4eu || pc == 0x868b50u ||
        pc == 0x869752u || pc == 0x869754u) &&
        Lufia2DecompFramePollHookIsNative(hook);
}

static bool SchedulerWaitHasHook(uint32_t pc,
    bool (*owns)(uint32_t, InterpPreOpcodeHook)) {
    const FrameReturnHook *registered = FindFrameReturnHook(pc);
    return registered && owns(pc, registered->hook);
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool MenuWaitSchedulerReady(CpuState *cpu) {
    return !(cpu != &g_cpu || !g_snes || !cpu->ram || g_snes->ram != cpu->ram ||
        cpu->PB != 0x86u || cpu->emulation || g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        s_interp_bounce_owner_depth || s_lle_unwind_active || !s_lle_master_deadline ||
        itrace_enabled() || s_interp_pctrace || g_interp_bridge_pc_hook ||
        Lufia2NativeObserversActive());
}

static bool RunDirectMenuWait(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuFrameWaitHost host = {
        .scheduler_ready = MenuWaitSchedulerReady,
        .has_hook = SchedulerWaitHasHook,
        .world_owned = MenuWorldWaitHookOwned,
        .save_owned = Lufia2DecompMenuWaitSaveHookOwned,
    };
    return Lufia2RunMenuWait(&host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif


#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) || defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN)
typedef struct DirectSpanClock {
    uint64_t coprocessor;
    uint64_t bus_master;
    unsigned bus_cycles;
} DirectSpanClock;

static DirectSpanClock BeginDirectSpan(CpuState *cpu) {
    const DirectSpanClock previous = {
        cpu->coprocessor_master_cycles, s_interp_bus_master, s_interp_bus_cycles,
    };
    s_interp_bus_master = 0u;
    s_interp_bus_cycles = 0u;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    return previous;
}

static bool FinishDirectSpan(CpuState *cpu, Interp816 *registers, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectSpanClock previous, int cycles,
    const long *tail_steps) {
    s_interp_bus_timing_active = 0;
    if (!cycles) {
        cpu->coprocessor_master_cycles = previous.coprocessor;
        s_interp_bus_master = previous.bus_master;
        s_interp_bus_cycles = previous.bus_cycles;
        return false;
    }
    *write_epoch = g_interp_bridge_write_epoch;
    *dynamic_epoch = s_interp_dynamic_progress_epoch;
    *steps = Lufia2SpanStepsSinceProgress(*steps, *tail_steps) + 1;
    sync_interp_to_cpu(registers, cpu);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    return true;
}

bool RunDirectSpan(CpuState *cpu, uint32_t *pc, uint8_t opcode, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectSpanRunner span) {
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    const DirectSpanClock previous = BeginDirectSpan(cpu);
    long tail_steps;
    const int cycles = span(&registers, cpu, *pc, opcode, *dynamic_epoch, *write_epoch, &tail_steps, true);
    return FinishDirectSpan(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        previous, cycles, &tail_steps);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool ResumeDirectMenuWindowString(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
static bool ResumeDirectMenuWindowRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

static bool RunDirectMenuWindowRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuWindowRequestHost host = {
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .run_span = RunDirectSpan,
        .string_call_frame = RunMenuStringCallFrame,
        .string_begin = RunMenuStringStart,
        .resume_string = ResumeDirectMenuWindowString,
        .resume_request = ResumeDirectMenuWindowRequestReturn,
#endif
    };
    return Lufia2RunMenuWindowRequest(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}


#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool ResumeDirectMenuSpriteFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool ResumeDirectMenuNameEntryChoice(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
static bool ResumeDirectShopChoice(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

static bool RunDirectMenuRedraw(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuRedrawHost host = {
        .name_choice = ResumeDirectMenuNameEntryChoice,
        .shop_choice = ResumeDirectShopChoice,
        .window_request = RunDirectMenuWindowRequest,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .run_span = RunDirectSpan,
        .blink = RunMenuCursorBlink,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .menu_wait = RunDirectMenuWait,
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
        .sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
#endif
    };
    return Lufia2RunMenuRedraw(&host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}


#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectMenuButtonSpan(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, bool returning) {
    if (returning)
        return RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch, RunMenuButtonBoundary);
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    const DirectSpanClock previous = BeginDirectSpan(cpu);
    long tail_steps;
    const int cycles = RunMenuButtonMasks(&registers, cpu, *pc, 0xa9u, *dynamic_epoch,
        *write_epoch, cap - *steps, &tail_steps, true);
    return FinishDirectSpan(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        previous, cycles, &tail_steps);
}

#endif

static bool MenuInputSchedulerReady(CpuState *cpu) {
    return cpu == &g_cpu && g_snes && cpu->ram && g_snes->ram == cpu->ram &&
        cpu->PB == 0x82u && cpu->m_flag == 1u && !cpu->x_flag && !cpu->emulation &&
        s_interp_bridge_depth == 1 && s_lle_sched_depth == 1 &&
        !s_interp_bounce_owner_depth && !s_lle_unwind_active && s_lle_master_deadline &&
        !itrace_enabled() && !s_interp_pctrace && !g_interp_bridge_pc_hook &&
        !Lufia2NativeObserversActive();
}

static const MenuInputResumeHost menu_input_resume = {
    .ready = MenuInputSchedulerReady,
    .cursor_owned = Lufia2DecompCursorPollHookOwned,
    .redraw = RunDirectMenuRedraw,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .button_span = RunDirectMenuButtonSpan,
#endif
};

static bool RunDirectMenuButtonsReset(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunMenuButtonsReset(&menu_input_resume, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}

static bool RunDirectMenuInputResume(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunMenuInputResume(&menu_input_resume, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif


#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
static bool ResumeDirectHorizontalMenuSlide(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool ResumeDirectVerticalMenuSlide(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
static bool ResumeDirectMenuFrameCountdown(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
static bool RunDirectSpriteWaitReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const SpriteWaitReturnHost host = {
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
        .horizontal_slide = ResumeDirectHorizontalMenuSlide,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .vertical_slide = ResumeDirectVerticalMenuSlide,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
        .countdown = ResumeDirectMenuFrameCountdown,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        .menu_input = RunDirectMenuInputResume,
#endif
    };
    return Lufia2RunSpriteWaitReturn(&host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif

bool Lufia2DecompMenuFadeHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool ResumeDirectMenuDisplayFade(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuDisplayFadeHost host = {
        .owns_fade_hook = Lufia2DecompMenuFadeHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .resume_wait = RunDirectMenuWait,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
    };
    return Lufia2ResumeMenuDisplayFade(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectMenuCounterCaller(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeDirectSelectFieldReload(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ResumeDirectSelectPoll(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuSelectionHost host = {
        .boundary_ready = DirectFieldBoundaryReadyWithHook,
        .owns_hook = Lufia2DecompSelectResumeHookOwned,
        .menu_wait = RunDirectMenuWait,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .resume_field_reload = ResumeDirectSelectFieldReload,
#endif
    };
    return Lufia2ResumeMenuSelection(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif

static bool FieldFrameReturnReady(CpuState *cpu) {
    return cpu == &g_cpu && cpu->ram && g_snes && g_snes->ram == cpu->ram &&
        cpu->PB == 0x83u && s_interp_bridge_depth == 1 && s_lle_sched_depth == 1 &&
        !s_interp_bounce_owner_depth && cpu->S <= 0x1ffdu && !interp_owner_crossed(cpu->S + 2u);
}

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
static WorldFrameOwnerFlow RunWorldWaitOwner(CpuState *cpu, uint32_t *pc, long *steps, long cap, int *result) {
    if (s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        s_interp_bounce_owner_depth || s_lle_unwind_active ||
        s_interp_bus_timing_active || *steps < 0 || cap - *steps < 32)
        return WORLD_FRAME_OWNER_DECLINED;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    return RunNativeWorldFrameOwner(cpu, &registers, pc, steps, false, true, result);
}
#endif

static bool RunDirectFrameWaitReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldFrameWaitHost host = {
        .field_return_ready = FieldFrameReturnReady,
        .cave_swirl = Lufia2RunBattleSwirlFramePrefix,
        .menu_counter = ResumeDirectMenuCounterCaller,
#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .select_poll = ResumeDirectSelectPoll,
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
        .world_wait = true,
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
        .decision_owned = Lufia2DecompFrameDecisionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
        .run_world_owner = RunWorldWaitOwner,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
        .sprite_return = RunDirectSpriteWaitReturn,
#endif
    };
    return Lufia2RunFieldFrameWaitReturn(&host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
static bool BattleEffectReturnHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x818bc1u || pc == 0x818bcbu || pc == 0x818a76u || pc == 0x818ab9u ||
            pc == 0x818b2du || pc == 0x818b3cu || pc == 0x818b4bu || pc == 0x818b5au) &&
        Lufia2DecompEffectFrameHookEnd(pc, hook) != 0u;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
#include "lufia2/battle_effect_slot_steps.h"

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN)

static bool RunDirectBattleEffectCommandTail(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleEffectTailHost host = {
        .run_span = RunDirectSpan,
        .return_command = RunBattleEffectDispatchReturn,
        .displacement_setup = RunBattleEffectDisplacementSetup,
        .repeat = RunBattleEffectRepeat,
    };
    return Lufia2RunBattleEffectCommandTail(&host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}

#endif




#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
static bool RunDirectEffectCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunEffectCommand(Lufia2DecompRunEffectCommandStep, cpu, pc,
        steps, step_cap, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)

static bool ResumeDirectBattleSlotCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleSlotCommand(Lufia2DecompEffectDispatchHookOwned,
        RunDirectEffectCommand, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) || defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
static const BattleEffectSlotsHost battle_effect_slots = {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    .frame_return_owned = BattleEffectReturnHookOwned,
#endif
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    .begin_slot_owned = Lufia2DecompEffectBeginSlotHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    .dispatch_owned = Lufia2DecompEffectDispatchHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .command_matches = Lufia2BattleSlotCommandCallerMatches,
    .resume_command = ResumeDirectBattleSlotCommand,
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .run_command = RunDirectEffectCommand,
#endif
};
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
static bool RunDirectBattleEffectSlots(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunBattleEffectSlots(&battle_effect_slots, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
static bool RunDirectBattleSlotStart(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunBattleSlotStart(&battle_effect_slots, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif


#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
int Lufia2DirectSpriteOwnerCrossed(uint16_t stack_after_return) {
    return interp_owner_crossed(stack_after_return);
}

int Lufia2DirectSpriteBounceEnabled(void) {
    return lle_yield_bounce_enabled();
}
#endif

static const BattleScriptFrameHost battle_script_frame = {
    .command_opcode = Lufia2DecompRunEffectCommandStep,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    .dispatch_owned = Lufia2DecompEffectDispatchHookOwned,
    .resume_dispatch = Lufia2ResumeBattleEffectDispatch,
    .resume_command = RunDirectEffectCommand,
    .resume_sprites = Lufia2ResumeBattleSpriteRebuild,
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .run_span = RunDirectSpan,
    .yield = RunBattleEffectYield,
    .return_command = RunBattleEffectDispatchReturn,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    .resume_slots = RunDirectBattleEffectSlots,
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    .resume_slot_start = RunDirectBattleSlotStart,
#endif
#endif
#endif
};

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool ResumeDirectBattleScriptYield(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleScriptYield(&battle_script_frame, cpu,
        pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectBattleEffectCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleEffectCommand(&battle_script_frame, cpu,
        pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool RunDirectBattleQueueRows(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif
#endif

static const BattleUploadRequestsHost battle_upload_requests = {
    .frame_return_owned = BattleEffectReturnHookOwned,
    .background_owned = Lufia2DecompEffectBackgroundHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
    .command_input_owned = Lufia2DecompBattleCommandInputHookOwned,
    .display_opcode = Lufia2DecompRunBattleDisplayOpcode,
    .write_word = bridge_bus_write_word,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .queue_rows = RunDirectBattleQueueRows,
#endif
#endif
};

#endif

static bool BattleInputSchedulerReady(CpuState *cpu, uint32_t pc) {
    return !(cpu != &g_cpu || !g_snes || !cpu->ram || g_snes->ram != cpu->ram ||
        cpu->PB != 0x85u || cpu->D || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->emulation || cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
        g_snes->inNmi || g_snes->inIrq || g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        s_interp_bounce_owner_depth || s_lle_unwind_active ||
        !s_lle_master_deadline || itrace_enabled() || s_interp_pctrace ||
        Lufia2NativeObserversActive() ||
        !SchedulerWaitHasHook(pc, Lufia2DecompBattleInputHookOwned));
}

static bool RunDirectBattleInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleInputHost host = {
        .scheduler_ready = BattleInputSchedulerReady,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        .frame_return_owned = BattleEffectReturnHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
        .slot_owned = Lufia2DecompEffectSlotHookOwned,
        .run_slot_head = Lufia2RunBattleEffectSlotHead,
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
        .begin_slot_owned = Lufia2DecompEffectBeginSlotHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
        .dispatch_owned = Lufia2DecompEffectDispatchHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
        .run_effect_command = RunDirectEffectCommand,
#endif
#endif
#endif
#endif
#endif
    };
    return Lufia2RunBattleInput(&host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}


#endif

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER) && !defined(SNES_COSIM) &&     !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectResultBattleUpkeep(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!Lufia2DecompBattleUpkeepEntry(*pc) || s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        s_interp_bounce_owner_depth || s_lle_unwind_active ||
        s_interp_bus_timing_active || g_interp_bridge_pc_hook || Lufia2NativeObserversActive() ||
        s_interp_pctrace || itrace_enabled() || *steps < 0 || cap - *steps < 32)
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    const BattleUpkeepOwnerFlow flow = RunNativeBattleUpkeepOwner(cpu, &registers,
        pc, steps, write_epoch, dynamic_epoch, cap, false, true, result);
    if (flow != BATTLE_UPKEEP_OWNER_CONTINUE)
        return flow == BATTLE_UPKEEP_OWNER_FINISHED;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif


#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool RunDirectBattleTargetName(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleTargetNameHost host = {
        .cursor_owned = Lufia2DecompTargetCursorHookOwned,
#if defined(LUFIA2_BATTLE_TARGET_NAME_CLOCK_H)
        .name_owned = Lufia2DecompTargetNameHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .cursor_tail = ResumeDirectBattleTargetCursorTail,
#endif
    };
    return Lufia2RunBattleTargetName(&host, cpu, pc, steps,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

static bool ResumeDirectBattleCommandDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectSecondBattleQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool RunDirectBattleQueueSearch(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunBattleQueueSearch(Lufia2DecompBattleQueueHookOwned, cpu, pc, steps,
        cap, write_epoch, dynamic_epoch, result);
}


#endif

#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)

#endif

static bool RunDirectPartyCommandTileLoop(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const PartyCommandTileHost host = {
        .tile_owned = Lufia2DecompCommandTileHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
        .queue_owned = Lufia2DecompBattleQueueHookOwned,
        .queue_search = RunDirectBattleQueueSearch,
        .queue_return = Lufia2RunBattleQueueReturn,
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
        .turn_display_owned = Lufia2DecompTurnDisplayRegionHookOwned,
        .first_upload = Lufia2RunBattleFirstUpload,
        .second_upload_call = Lufia2RunBattleSecondUploadJsl,
        .resume_second_queue = ResumeDirectSecondBattleQueue,
#endif
#endif
    };
    return Lufia2RunPartyCommandTileLoop(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static void RunDirectAccountedSpan(CpuState *cpu, Interp816 *registers, uint32_t *pc, uint8_t opcode,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectAccountedSpan run_span) {
    const uint32_t site = *pc;
    (void)bridge_bus_read(cpu, site);
    ITraceRecentEnt *recent = &g_itrace_recent[g_itrace_recent_n++ & (ITRACE_RECENT_LEN - 1)];
    *recent = (ITraceRecentEnt){.pc = site, .frame = snes_frame_counter, .sp = cpu->S, .op = opcode};
    s_interp_bus_master = 0u;
    s_interp_bus_cycles = 0u;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    if (!run_span || !run_span(registers, cpu, site, opcode, *dynamic_epoch,
            *write_epoch, (unsigned)(cap - *steps), steps)) {
        const unsigned cycles = Lufia2RunCompiledInstruction(registers, opcode);
        Lufia2SpanAccountInstruction(cpu, cycles);
        if (*dynamic_epoch != s_interp_dynamic_progress_epoch ||
            *write_epoch != g_interp_bridge_write_epoch) {
            Lufia2SpanSyncProgress(cpu, dynamic_epoch, write_epoch);
            *steps = 0;
        }
    }
    s_interp_bus_timing_active = 0;
    *dynamic_epoch = s_interp_dynamic_progress_epoch;
    *write_epoch = g_interp_bridge_write_epoch;
    sync_interp_to_cpu(registers, cpu);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
static int RunDirectMenuCursorPixel(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)dynamic_epoch;
    (void)write_epoch;
    (void)budget;
    (void)steps;
    return Lufia2DecompRunCursorPixelSpan(registers, cpu, site, opcode, s_lle_master_deadline, Lufia2SpanAccountInstruction);
}

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)

static int RunDirectCursorSlideSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (site == 0x828a75u || site == 0x828a81u || site == 0x828a9bu ||
        site == 0x828aa6u || site == 0x828ab2u || site == 0x828ad6u)
        return RunDirectMenuCursorPixel(registers, cpu, site, opcode, dynamic_epoch,
            write_epoch, room, steps);
    return Lufia2RunNativeContinuation(registers, cpu, site, dynamic_epoch,
        write_epoch, true, room, steps);
}

static bool ResumeDirectVerticalMenuSlide(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeVerticalMenuSlide(RunDirectCursorSlideSpan,
        ResumeDirectMenuSpriteFrame, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif


static bool ResumeDirectHorizontalMenuSlide(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuHorizontalSlideHost host = {
        .shop_span = RunDirectMenuCursorPixel,
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .panel_span = RunDirectCursorSlideSpan,
        .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .resume_shop_wait = RunDirectMenuWait,
#endif
    };
    return Lufia2ResumeHorizontalMenuSlide(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectShopQuantityLimit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeShopQuantity(
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        RunDirectMenuWait,
#else
        NULL,
#endif
        cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
static bool ResumeDirectNameEntryLayerReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
static bool ResumeDirectSaveLayerReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
static bool ResumeDirectNameEntryFieldReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ReadDirectAccountedOpcode(CpuState *, uint32_t, Interp816 *, uint8_t *);
static bool ResumeMapReloadDecompression(CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);

#if !defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static const DirectContinuationRuntime menu_continuation_timing = {
    .boundary_ready = DirectFieldBoundaryReady,
    .make_registers = DirectFieldRegisters,
    .run_call = RunDirectFieldCall,
    .run_hook = RunDirectFieldHook,
    .run_accounted_span = RunDirectAccountedSpan,
    .finish_wait = FinishDirectWait,
    .owner_crossed = interp_owner_crossed,
    .read_accounted_opcode = ReadDirectAccountedOpcode,
};
#endif

static const PaletteCounterHost palette_counter_host = {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .timing = &lufia2_direct_continuation_runtime,
#else
    .timing = &menu_continuation_timing,
#endif
    .resume_decompression = ResumeMapReloadDecompression,
    .frame_return = RunDirectFrameWaitReturn,
    .world_wait_hook = MenuWorldWaitHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    .save_wait_hook = Lufia2DecompMenuWaitSaveHookOwned,
#endif
};

static bool RunDirectPaletteCounterChild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunPaletteCounterChild(&palette_counter_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectPaletteCounterCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumePaletteCounterCaller(&palette_counter_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
void Lufia2SoundMenuCorrectTarget(CpuState *, uint32_t);

static bool PalettePanelDispatchHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x82803du && hook == Lufia2SoundMenuCorrectTarget;
}

static void CorrectPalettePanelSoundTarget(CpuState *cpu, uint32_t site) {
    if (SchedulerWaitHasHook(site, PalettePanelDispatchHookOwned))
        Lufia2SoundMenuCorrectTarget(cpu, site);
}

static bool ResumeDirectPalettePanel(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuPalettePanelHost host = {
        .boundary_ready_with_hook = DirectFieldBoundaryReadyWithHook,
        .correct_sound_target = CorrectPalettePanelSoundTarget,
        .owns_panel = PalettePanelDispatchHookOwned,
        .owns_sound = Lufia2DecompSoundBoundaryHookOwned,
        .owns_save_wait = Lufia2DecompMenuWaitSaveHookOwned,
        .owns_world_wait = MenuWorldWaitHookOwned,
        .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
        .resume_wait = RunDirectMenuWait,
        .frame_return = RunDirectFrameWaitReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        .resume_input = RunDirectMenuInputResume,
        .redraw = RunDirectMenuRedraw,
#endif
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
        .resume_slide = ResumeDirectHorizontalMenuSlide,
        .cursor_span = RunDirectCursorSlideSpan,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .owns_window_number = MenuWindowNumberHookOwned,
#endif
    };
    return Lufia2ResumeMenuPalettePanel(&host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif

static bool ResumeDirectMenuMapReload(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool ResumeDirectStatusLayer(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ResumeDirectMenuCounterCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuCounterHost host = {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .timing = &lufia2_direct_continuation_runtime,
#else
        .timing = &menu_continuation_timing,
#endif
        .counter_child = RunDirectPaletteCounterChild,
        .palette_caller = ResumeDirectPaletteCounterCaller,
        .shop_quantity = ResumeDirectShopQuantityLimit,
        .world_wait_hook = MenuWorldWaitHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .save_wait_hook = Lufia2DecompMenuWaitSaveHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .palette_panel = ResumeDirectPalettePanel,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        .status_layer = ResumeDirectStatusLayer,
#endif
        .map_reload = ResumeDirectMenuMapReload,
        .save_layer = ResumeDirectSaveLayerReturn,
        .name_layer = ResumeDirectNameEntryLayerReturn,
        .name_field = ResumeDirectNameEntryFieldReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .menu_wait = RunDirectMenuWait,
#endif
#endif
    };
    return Lufia2ResumeMenuCounterCaller(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
static bool ResumeDirectShopChoice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeShopChoice(
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        RunDirectMenuWait,
#else
        NULL,
#endif
        cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool FrameCounterSchedulerReady(CpuState *, uint32_t);

static bool NameEntryCounterReady(CpuState *cpu) {
    return FrameCounterSchedulerReady(cpu, 0x8293c8u) &&
        !g_interp_bridge_pc_hook && !Lufia2NativeObserversActive();
}

static bool RunDirectNameEntryCounterWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const NameEntryCounterWaitHost host = {
        .scheduler_ready = NameEntryCounterReady,
        .world_owned = MenuWorldWaitHookOwned,
        .frame_return = RunDirectFrameWaitReturn,
    };
    return Lufia2RunNameEntryCounterWait(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectSaveLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const SaveMenuWaits waits = {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .save_hook = Lufia2DecompMenuWaitSaveHookOwned,
        .world_hook = MenuWorldWaitHookOwned,
        .resume_wait = RunDirectMenuWait,
#else
        .resume_wait = NULL,
#endif
    };
    return Lufia2ResumeSaveLayerReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        &waits);
}

static bool ResumeDirectNameEntryLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeNameEntryLayerReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        RunDirectNameEntryCounterWait);
}

static const NameEntryReturnHost name_entry_return_host = {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .timing = &lufia2_direct_continuation_runtime,
#else
    .timing = &menu_continuation_timing,
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    .menu_wait = RunDirectMenuWait,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .field_wait = RunDirectFieldWait,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
    .resume_actor_record = Lufia2ResumeActorRecord,
    .slot_reset_owned = Lufia2DecompSceneSlotResetHookOwned,
    .scene_claim_owned = Lufia2DecompSceneClaimStepHookOwned,
#endif
    .counter_wait = RunDirectNameEntryCounterWait,
};

static bool ResumeDirectMenuNameEntryChoice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeNameEntryChoice(&name_entry_return_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectNameEntryFieldReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeNameEntryFieldReturn(&name_entry_return_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectMenuNameEntryParent(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeNameEntryParent(&name_entry_return_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
static int RunDirectMenuFrameCountdownPoll(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    const int cycles = Lufia2DecompRunMenuWaitPoll(registers, cpu, site, opcode, s_lle_master_deadline);
    if (!cycles)
        return 0;
    Lufia2SpanAccountInstruction(cpu, (unsigned)cycles);
    if (dynamic_epoch != s_interp_dynamic_progress_epoch || write_epoch != g_interp_bridge_write_epoch) {
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        *steps = 0;
    }
    return cycles;
}

static bool ResumeDirectMenuFrameCountdown(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuFrameCountdownHost host = {
        .poll = RunDirectMenuFrameCountdownPoll,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .sprite_frame = ResumeDirectMenuSpriteFrame,
        .menu_wait = RunDirectMenuWait,
#endif
    };
    return Lufia2ResumeMenuFrameCountdown(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
static bool ResumeDirectReloadCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

#include "field_screen_continuation.h"

static const FieldScreenHost field_screen;

#include "map_reload_decompression.h"

static bool MapReloadDecompressionReady(void) {
    return g_snes && s_interp_bridge_depth == 1 && s_lle_sched_depth == 1 &&
        !itrace_enabled() && !s_interp_pctrace && !g_interp_bridge_pc_hook &&
        !Lufia2NativeObserversActive() && !getenv("SNESRECOMP_INTERP_DTRACE") &&
        !getenv("SNESRECOMP_WLOG_STATE") && !getenv("SNESRECOMP_NO_POLLGATE");
}

static bool ResumeMapReloadDecompression(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MapReloadDecompressionHost host = {
        .ready = MapReloadDecompressionReady,
        .owns_hook = Lufia2DecompDecompressHookOwned,
    };
    return Lufia2ResumeMapReloadDecompression(&host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleFrameUpkeep(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *, uint16_t, uint32_t, uint8_t);
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG

static bool BattleEffectFrameBounceReady(void) {
    return lle_yield_bounce_enabled() != 0;
}

static bool RunDirectActorEffectsToFrameWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleEffectFrameHost host = {
        .upload_requests = &battle_upload_requests,
        .bounce_ready = BattleEffectFrameBounceReady,
        .effect_call = Lufia2DecompRunEffectDirectCall,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
        .owner_upkeep = RunDirectResultBattleUpkeep,
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
    };
    return Lufia2ResumeBattleEffectFrame(&host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_actor_effects.h"
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
static const BattleActorEffectsHost battle_actor_effects = {
    .write_word = bridge_bus_write_word,
    .run_vector_call = Lufia2RunBattleDecelerationVectorCall,
    .run_span = RunDirectSpan,
    .run_effect_step = Lufia2DecompRunEffectCommandStep,
    .resume_slot_command = ResumeDirectBattleSlotCommand,
    .resume_effect_slots = RunDirectBattleEffectSlots,
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    .run_effect_tail = RunDirectBattleEffectCommandTail,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    .resume_frame_wait = RunDirectActorEffectsToFrameWait,
#endif
};
#endif
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ReadDirectAccountedOpcode(CpuState *cpu, uint32_t pc,
    Interp816 *registers, uint8_t *opcode) {
    *registers = DirectFieldRegisters(cpu, pc);
    registers->write_word = bridge_bus_write_word;
    return !BoundarySkipsInstruction(registers) && Lufia2FindNativeOpcode(cpu, pc, opcode);
}

#endif

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_effect_presentation.h"

static int RunDirectBattleEffectPopupSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget, long *step_count) {
    return Lufia2DecompRunBattleEffectPopupSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
        step_budget, step_count, &s_lle_master_deadline);
}

static bool ResumeDirectBattleScriptLeaf(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    const DirectContinuationRuntime *const runtime = &lufia2_direct_continuation_runtime;
#else
    static const DirectContinuationRuntime battle_runtime = {
        .boundary_ready = DirectFieldBoundaryReady,
        .run_accounted_span = RunDirectAccountedSpan,
        .finish_wait = FinishDirectWait,
        .owner_crossed = interp_owner_crossed,
        .read_accounted_opcode = ReadDirectAccountedOpcode,
    };
    const DirectContinuationRuntime *const runtime = &battle_runtime;
#endif
    return Lufia2ResumeBattleScriptLeaf(runtime, RunDirectBattleEffectPopupSpan,
        cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static int RunDirectBattleEffectCallersSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget, long *step_count) {
    return Lufia2DecompRunBattleEffectCallersSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
        step_budget, step_count, &s_lle_master_deadline);
}

static int RunDirectBattleTargetStateSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget, long *step_count) {
    return Lufia2DecompRunBattleTargetStateSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
        step_budget, step_count, &s_lle_master_deadline);
}

static const BattleEffectPresentationHost battle_effect_presentation = {
    .run_effect_caller = RunDirectBattleEffectCallersSpan,
    .run_target_state = RunDirectBattleTargetStateSpan,
    .owns_turn_support = Lufia2DecompBattleTurnSupportHookOwned,
    .owns_multiply = Lufia2DecompBattleMultiplyHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    .owns_turn_display = Lufia2DecompTurnDisplayRegionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
    .owns_queue = Lufia2DecompBattleQueueHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    .owns_counter_wait = Lufia2NativeCounterWaitHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .resume_effect = ResumeDirectBattleEffectCommand,
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
#endif
};

static bool RunDirectBattleRefreshTurnSpan(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t exit_site, uint32_t return_site) {
    return Lufia2RunBattleRefreshTurnSpan(&battle_effect_presentation, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, stack, exit_site, return_site);
}



#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RecoveryFrameWaitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x80bf0bu || pc == 0x80bf0du || pc == 0x80bf0fu) &&
        Lufia2DecompFramePollHookIsNative(hook);
}

static bool TextRecoveryObserversActive(void) {
    return g_interp_bridge_pc_hook || Lufia2NativeObserversActive();
}

static bool ResumeDirectTextRecoveryWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const FieldTextRecoveryHost host = {
        .observers_active = TextRecoveryObserversActive,
        .owns_recovery_wait = RecoveryFrameWaitHookOwned,
        .run_wait_boundary = Lufia2DecompRunFrameWaitBoundary,
        .run_instructions = RunDirectMapGraphicsInstructions,
    };
    return Lufia2ResumeFieldTextRecovery(&host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool FrameCounterInterruptsIdle(void) {
    return !g_snes->inNmi && !g_snes->inIrq && !g_snes->hIrqEnabled && !g_snes->vIrqEnabled;
}

static bool FrameCounterSchedulerReady(CpuState *cpu, uint32_t poll) {
    return cpu == &g_cpu && g_snes && cpu->ram && g_snes->ram == cpu->ram &&
        cpu->PB == poll >> 16 && !cpu->emulation && FrameCounterInterruptsIdle() &&
        s_interp_bridge_depth == 1 && s_lle_sched_depth == 1 &&
        !s_interp_bounce_owner_depth && !s_lle_unwind_active && !s_pre_opcode_redirect_valid &&
        s_lle_master_deadline && !itrace_enabled() && !s_interp_pctrace;
}

#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT) && defined(LUFIA2_HAVE_LOGO_WAIT_BATCH)
static bool RunFrameCounterLogoBatch(CpuState *cpu, uint32_t site, long *steps, long cap) {
    Interp816 registers = DirectFieldRegisters(cpu, site);
    if (!Lufia2RunLogoWaitBatch(cpu, &registers, steps, cap))
        return false;
    sync_interp_to_cpu(&registers, cpu);
    return true;
}
#endif

static const FrameCounterWaitHost frame_counter_wait = {
    .wait_ready = FrameCounterSchedulerReady,
    .interrupts_idle = FrameCounterInterruptsIdle,
    .has_hook = SchedulerWaitHasHook,
    .world_owned = MenuWorldWaitHookOwned,
    .frame_return = RunDirectFrameWaitReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    .save_layer_caller = Lufia2SaveLayerCaller,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .status_layer_caller = Lufia2StatusLayerCaller,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
    .sprite_return = RunDirectSpriteWaitReturn,
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    .window_caller = Lufia2MenuWindowCounterCaller,
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .field_owned = Lufia2NativeCounterWaitHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT) && defined(LUFIA2_HAVE_LOGO_WAIT_BATCH)
    .logo_owned = Lufia2DecompBootNmiWaitHookOwned,
    .logo_batch = RunFrameCounterLogoBatch,
#endif
};
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeBattleInputSelection(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleCommandSelection(ResumeDirectBattleCommandDraw, cpu,
        pc, steps, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeBattleInputUpkeep(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return cpu->ram && cpu->S <= 0x1ffcu &&
        ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, cpu->S, 0x81dea1u, cpu->DB);
}
#define LUFIA2_HAVE_BATTLE_INPUT_UPKEEP
#elif defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
static bool ResumeBattleInputUpkeep(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return *pc == 0x85ec81u &&
        RunDirectResultBattleUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#define LUFIA2_HAVE_BATTLE_INPUT_UPKEEP
#endif
#endif

static const BattleInputRouteHost battle_input_route = {
    .command_selection = ResumeBattleInputSelection,
    .target_input = Lufia2RunBattleTargetInput,
    .result_input = Lufia2RunBattleResultInput,
    .party_input_owned = Lufia2DecompBattlePartyInputHookOwned,
    .tile_owned = Lufia2DecompCommandTileHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP)
    .target_name = RunDirectBattleTargetName,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    .tile_loop = RunDirectPartyCommandTileLoop,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
    .result_call = true,
#if defined(LUFIA2_HAVE_BATTLE_INPUT_UPKEEP)
    .result_upkeep = ResumeBattleInputUpkeep,
#undef LUFIA2_HAVE_BATTLE_INPUT_UPKEEP
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
#endif
};
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
static bool ResumeBattleRouteTargetStatus(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleScriptTargetStatus(&battle_effect_presentation, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && \
    defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeBattleRouteActorCommands(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleActorCommands(&battle_actor_effects, cpu, pc, steps,
        write_epoch, dynamic_epoch, result);
}
#endif
#endif

static const BattleEffectRouteHost battle_effect_routes = {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    .frame_return_owned = BattleEffectReturnHookOwned,
    .setup_slot = Lufia2RunBattleScriptSlotSetup,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    .resume_slots = RunDirectBattleEffectSlots,
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    .start_slot = RunDirectBattleSlotStart,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    .frame_wait = RunDirectActorEffectsToFrameWait,
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN)
    .command_tail = RunDirectBattleEffectCommandTail,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    .resume_command = ResumeDirectBattleEffectCommand,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    .slot_command_matches = Lufia2BattleSlotCommandCallerMatches,
    .resume_slot_command = ResumeDirectBattleSlotCommand,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .resume_yield = ResumeDirectBattleScriptYield,
#endif
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    .resume_target_status = ResumeBattleRouteTargetStatus,
    .resume_spawn = Lufia2ResumeBattleActorSpawn,
    .resume_script_leaf = ResumeDirectBattleScriptLeaf,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && \
    defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .resume_actor_commands = ResumeBattleRouteActorCommands,
#endif
#endif
#endif
#endif
#endif
};
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeSchedulerPaletteUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumePaletteUpload(&palette_counter_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeSchedulerScenePalette(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeScenePalette(&field_screen, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static const FieldMapRouteHost field_map_routes = {
    .resume_decompression = ResumeMapReloadDecompression,
    .resume_palette_upload = ResumeSchedulerPaletteUpload,
    .resume_scene_palette = ResumeSchedulerScenePalette,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    .resume_reload_caller = ResumeDirectReloadCaller,
#endif
};
#endif

static bool RunDirectSchedulerWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    (void)write_epoch;
    (void)dynamic_epoch;
    (void)result;
    return false;
#else
#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
    if ((*pc == 0x80bf0du || *pc == 0x80bf0fu) &&
        ResumeDirectTextRecoveryWait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if (*pc == 0x868b7au)
        return ResumeDirectMenuSpriteFrame(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
#endif
    const FieldMapRouteFlow map = Lufia2RouteFieldMap(&field_map_routes, cpu, pc, steps,
        write_epoch, dynamic_epoch, result);
    if (map != FIELD_MAP_ROUTE_CONTINUE)
        return map == FIELD_MAP_ROUTE_FINISHED;
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    if (*pc == 0x85ec9au) {
        if (RunDirectBattleInput(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        const BattleInputRouteFlow input = Lufia2RouteBattleInput(&battle_input_route,
            cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (input != BATTLE_INPUT_ROUTE_CONTINUE)
            return input == BATTLE_INPUT_ROUTE_FINISHED;
        return Lufia2ResumeBattleEffectRoutes(&battle_effect_routes, cpu, pc, steps,
            write_epoch, dynamic_epoch, result);
    }
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    if (*pc == 0x828b40u || *pc == 0x828b0cu || *pc == 0x828b1cu || *pc == 0x828b20u)
        return RunDirectMenuInputResume(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if (*pc == 0x868b48u || *pc == 0x868b49u || *pc == 0x868b4au || *pc == 0x868b4cu) {
        if (RunDirectMenuWait(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x868b4eu)
            return false;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL)
    if (*pc == 0x86929cu && s_interp_bridge_depth == 1 && s_lle_sched_depth == 1 &&
        !s_interp_bounce_owner_depth && !s_lle_unwind_active &&
        !s_interp_bus_timing_active && !g_interp_bridge_pc_hook && !Lufia2NativeObserversActive() &&
        !itrace_enabled() && !s_interp_pctrace && *steps >= 0) {
        const long cap = interp_step_cap();
        if (cap - *steps >= 32) {
            Interp816 registers = DirectFieldRegisters(cpu, *pc);
            const WorldFrameOwnerFlow wait = RunNativeWorldFrameOwner(cpu, &registers,
                pc, steps, false, true, result);
            if (wait != WORLD_FRAME_OWNER_DECLINED) {
                if (wait == WORLD_FRAME_OWNER_FINISHED ||
                    FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
            }
        }
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
        if (*pc == 0x86929cu && cpu->PB == 0x86u && cpu->DB == 0x86u && cpu->m_flag && !cpu->x_flag &&
            !cpu->D && !cpu->_flag_D) {
            const DirectFieldCallFlow call = RunDirectFieldCall(cpu, pc, 0x86974fu, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
            if (call == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
#endif
        if (*pc != 0x869752u && *pc != 0x869754u)
            return false;
    }
#endif
    if (*pc == 0x848d42u)
        return Lufia2RunCaveFrameTail(Lufia2RunBattleSwirlFramePrefix, cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x839012u)
        return RunDirectFrameWaitReturn(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
    return Lufia2RunFrameCounterWait(&frame_counter_wait, cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
}

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
const DirectContinuationRuntime lufia2_direct_continuation_runtime = {
    .boundary_ready = DirectFieldBoundaryReady,
    .make_registers = DirectFieldRegisters,
    .run_boundary = RunDirectFieldBoundary,
    .run_call = RunDirectFieldCall,
    .run_hook = RunDirectFieldHook,
    .run_accounted_span = RunDirectAccountedSpan,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .run_instructions = RunDirectMapGraphicsInstructions,
#endif
    .finish_wait = FinishDirectWait,
    .owner_crossed = interp_owner_crossed,
    .step_cap = interp_step_cap,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .run_services = Lufia2DecompRunDirectFieldServices,
#endif
    .find_opcode = Lufia2FindNativeOpcode,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) || defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    .run_continuation = Lufia2RunNativeContinuation,
#endif
    .read_accounted_opcode = ReadDirectAccountedOpcode,
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
static bool ResumeDirectBattleTargetFrame(CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
static bool ResumeDirectBattleFadeFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static const BattleFrameRenderHost battle_frame_render = {
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    .run_sprite_batch = Lufia2DecompRunBattleSpriteBatch,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    .decision_owned = Lufia2DecompFrameDecisionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    .sprite_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .swirl_wait_owned = Lufia2NativeCounterWaitHookOwned,
    .run_wait_boundary = Lufia2DecompRunFrameWaitBoundary,
#endif
};

static bool ResumeDirectBattleFrameSprites(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleFrameSprites(&battle_frame_render, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL) && \
    defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "world_frame_transitions.h"

static bool WorldFrameTransitionOwnerReady(void) {
    return s_interp_bridge_depth == 1 && s_lle_sched_depth == 1 && !s_interp_bounce_owner_depth &&
        !s_lle_unwind_active && !s_interp_bus_timing_active;
}

static const WorldFrameTransitionHost world_frame_transitions = {
    .transition_owner_ready = WorldFrameTransitionOwnerReady,
    .resume_scheduler_wait = RunDirectSchedulerWait,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .owns_counter_wait = Lufia2NativeCounterWaitHookOwned,
#endif
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleActorPrelude(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x818a5cu || !cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        (stack != 0x1fc9u && stack != 0x1fccu && stack != 0x1fcdu) ||
        cpu->ram[stack + 1u] != 0x97u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, *pc, 0x818a5fu))
        return true;
    if (cpu->DB != 0x81u || cpu->S != stack - 1u)
        return false;

    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x818a5fu, 0x81c2fbu, 2u}, {0x818a62u, 0x81c30eu, 2u},
        {0x818a66u, 0x859aaau, 3u}, {0x818a6au, 0x858a2fu, 3u},
        {0x818a6eu, 0x859abcu, 3u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (*pc == 0x818a65u &&
            RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x818a65u, 0x818a66u))
            return true;
        if (*pc != calls[index].site)
            return false;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, calls[index].target,
            calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunAotCallSite);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc != 0x818a72u || cpu->S != stack || cpu->DB != 0x7eu)
        return false;
    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (frame != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, 0x818a75u, 0x7eu))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            break;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
static bool ResumeDirectBattleEffectDisplayCommand(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleDisplayChildren children = {
        .resume_effect = ResumeDirectBattleEffectCommand,
        .run_effect_tail = RunDirectBattleEffectCommandTail,
        .queue_rows = RunDirectBattleQueueRows,
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
    };
    return Lufia2ResumeBattleEffectDisplayCommand(cpu, pc, steps, write_epoch, dynamic_epoch, result,
        &children);
}

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
static bool ResumeDirectBattleDisplayMode(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleDisplayChildren children = {
        .queue_rows = RunDirectBattleQueueRows,
        .second_upload = Lufia2RunBattleSecondUploadJsl,
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
    };
    return Lufia2ResumeBattleDisplayMode(cpu, pc, steps, write_epoch, dynamic_epoch, result,
        &children);
}

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static const BattleDisplayChildren battle_sprite_upload = {
    .queue_rows = RunDirectBattleQueueRows,
    .frame_upkeep = ResumeDirectBattleFrameUpkeep,
    .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#if defined(LUFIA2_EFFECT_CLEAR_CLOCK_H)
    .effect_clear_owned = Lufia2DecompEffectClearHookOwned,
#endif
};

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_DIRECT_MUSIC_CACHE_SPANS)
static int RunDirectBattleMusicCacheSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    (void)room;
    const int cycles = Lufia2DecompRunMusicCacheSpan(registers, cpu, site, opcode, s_lle_master_deadline);
    if (!cycles)
        return 0;
    Lufia2SpanAccountInstruction(cpu, cycles);
    if (dynamic_epoch != s_interp_dynamic_progress_epoch || write_epoch != g_interp_bridge_write_epoch) {
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        *steps = 0;
    }
    return cycles;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectBattlePartyGrid(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    return RunDirectSpan(cpu, pc, 0x9cu, steps, write_epoch, dynamic_epoch, Lufia2RunBattlePartyGridFill);
}
#endif

static const BattlePreparedDisplayHost battle_prepared_display = {
    .queue_rows = RunDirectBattleQueueRows,
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
    .resume_decompression = ResumeMapReloadDecompression,
    .resume_sprites = ResumeDirectBattleFrameSprites,
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .resume_sprite_records = Lufia2ResumeBattleSpriteRecords,
    .fill_party_grid = RunDirectBattlePartyGrid,
#endif
};

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static const BattleResultHost battle_result_host = {
    .run_queue_rows = RunDirectBattleQueueRows,
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
    .run_command_boundary = Lufia2RunBattleCommandBoundary,
    .sound_hook_owned = Lufia2DecompSoundBoundaryHookOwned,
    .tilemap_hook_owned = Lufia2DecompBattleTilemapHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MUSIC_CACHE_SPANS)
    .music_cache_span = RunDirectBattleMusicCacheSpan,
#endif
};

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "menu_presentation.h"
#include "menu_timing_hooks.h"

static const MenuPresentationHost menu_presentation = {
    .boundary_ready_with_hook = DirectFieldBoundaryReadyWithHook,
    .resume_wait = RunDirectMenuWait,
    .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
    .run_fade_boundary = Lufia2RunMenuDisplayFadeBoundary,
    .owns_fade_hook = Lufia2DecompMenuFadeHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    .resume_input = RunDirectMenuInputResume,
    .redraw = RunDirectMenuRedraw,
    .run_palette_panel = Lufia2RunMenuPalettePanelSpan,
    .owns_sound_hook = Lufia2DecompSoundBoundaryHookOwned,
    .owns_rectangle_hook = Lufia2DecompMenuRectangleHookOwned,
#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN)
    .owns_select_hook = Lufia2DecompSelectResumeHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    .owns_window_number_hook = MenuWindowNumberHookOwned,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
    .poll_sprite_motion = RunDirectMenuFrameCountdownPoll,
    .reset_buttons = RunDirectMenuButtonsReset,
#endif
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) || defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
#include "name_dialog_continuation.h"

#if defined(LUFIA2_HAVE_SAVE_BUFFER_SPANS) || defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
static int AccountNameDialogBuffer(CpuState *cpu, int cycles, uint64_t dynamic_epoch, uint64_t write_epoch, long *steps) {
    if (!cycles)
        return 0;
    Lufia2SpanAccountInstruction(cpu, (unsigned)cycles);
    if (dynamic_epoch != s_interp_dynamic_progress_epoch || write_epoch != g_interp_bridge_write_epoch) {
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        *steps = 0;
    }
    return cycles;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && defined(LUFIA2_HAVE_SAVE_BUFFER_SPANS)
static int RunDirectNameSaveBuffer(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    const int cycles = Lufia2DecompRunSaveBufferSpan(registers, cpu, site, opcode, s_lle_master_deadline);
    return AccountNameDialogBuffer(cpu, cycles, dynamic_epoch, write_epoch, steps);
}
#endif

#if defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
static bool NameMenuBufferObserved(void) {
    return g_interp_bridge_pc_hook || Lufia2NativeObserversActive() ||
        itrace_enabled() || s_interp_pctrace;
}

static int RunDirectMenuFieldBufferSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    const int cycles = Lufia2DecompRunMenuBufferSpan(registers, cpu, site, opcode, s_lle_master_deadline);
    return AccountNameDialogBuffer(cpu, cycles, dynamic_epoch, write_epoch, steps);
}
#endif

static const NameDialogHost name_dialog = {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    .resume_wait = RunDirectMenuWait,
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
    .resume_sprite_frame = ResumeDirectMenuSpriteFrame,
#endif
#if defined(LUFIA2_HAVE_SAVE_BUFFER_SPANS)
    .run_save_buffer = RunDirectNameSaveBuffer,
#endif
#endif
#if defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
    .menu_buffer_observed = NameMenuBufferObserved,
    .run_menu_buffer = RunDirectMenuFieldBufferSpan,
#endif
};
#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
#include "field_scene_return.h"

static const FieldSceneDisplayHost field_scene_display = {
    .resume_field_wait = RunDirectFieldWait,
    .resume_event_timer = ResumeDirectFieldEventTimer,
    .write_word = bridge_bus_write_word,
};
#endif

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectBattleCommandQueue(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

bool Lufia2DecompBackgroundWordHookOwned(uint32_t, InterpPreOpcodeHook);

static const BattleOpeningHost battle_opening = {
    .queue_rows = RunDirectBattleQueueRows,
    .resume_decompression = ResumeMapReloadDecompression,
    .background_boundary_ready = DirectFieldBoundaryReadyWithHook,
    .owns_background_hook = Lufia2DecompBackgroundWordHookOwned,
    .frame_upkeep = ResumeDirectBattleFrameUpkeep,
    .resume_sprites = ResumeDirectBattleFrameSprites,
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    .refresh_turn = RunDirectBattleRefreshTurnSpan,
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    .command_queue = ResumeDirectBattleCommandQueue,
#endif
#endif
};

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
bool Lufia2DecompCommandRenderingHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool ResumeDirectBattlePresentationReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (!cpu->ram || stack != 0x1fd0u || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81b088u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != 0x81a966u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 7u) != 0x81a82fu ||
        cpu->ram[stack + 10u] != 0x97u ||
        cpu->ram[stack + 11u] != 0x2du || cpu->ram[stack + 12u] != 0x89u)
        return false;
    static const uint32_t returns[] = {0x81b0c1u, 0x81b089u, 0x81a967u};
    for (unsigned index = 0u; index < sizeof returns / sizeof returns[0]; ++index) {
        if (*pc != returns[index] || !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x6bu))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81a830u, 0x81a831u))
        return true;
    if (*pc != 0x81a831u || !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x60u))
        return false;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static const BattleCommandContinuation battle_command_runtime = {
    .resume_presentation = ResumeDirectBattlePresentationReturn,
    .resume_upkeep = ResumeDirectBattleFrameUpkeep,
    .run_queue_rows = RunDirectBattleQueueRows,
    .run_tile_block = Lufia2RunBattleTimedTileBlock,
    .resume_command_draw = ResumeDirectBattleCommandDraw,
    .boundary_ready = DirectFieldBoundaryReadyWithHook,
    .owns_multiply = Lufia2DecompBattleMultiplyHookOwned,
#if defined(LUFIA2_ACTION_CLEAR_CLOCK_H)
    .owns_action_clear = Lufia2DecompActionClearStepHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    .owns_turn_display = Lufia2DecompTurnDisplayRegionHookOwned,
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    .is_turn_refresh_site = Lufia2BattleRefreshTurnSite,
#endif
};
#endif



static bool Lufia2DecompRunDirectSchedulerWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
    const uint32_t entry = *pc;
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    if ((entry == 0x8293c8u || entry == 0x8293cau) &&
        RunDirectNameEntryCounterWait(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
    if (entry == 0x8eb2c2u && Lufia2ResumeFieldSceneBrightness(&field_scene_display, cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x8eb2ebu && Lufia2ResumeFieldSceneFade(&field_scene_display, cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (entry == 0x808f66u && cpu->ram && cpu->S >= 0x1f03u && cpu->S <= 0x1ff8u &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 5u) == 0x81ba0bu &&
        ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#if defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
    if ((entry == 0x82f685u || entry == 0x82f690u) &&
        Lufia2ResumeNameMenuBuffer(&name_dialog, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (RunDirectSchedulerWait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (entry >= 0x808eefu && entry <= 0x808f92u && *pc == 0x81ba0cu &&
        Lufia2ResumeBattleBackgroundReturn(&battle_opening, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && Lufia2ResumeBattleCommandPhase(&battle_command_runtime, cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && *pc == 0x8181e3u &&
        Lufia2ResumeBattleSetupWait(&battle_opening, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc == 0x8181e5u &&
        Lufia2ResumeBattleSetupExit(&battle_opening, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if ((entry == 0x868b4eu || entry == 0x868b50u) &&
        (*pc == 0x82ecccu || *pc == 0x82eb0bu) &&
        Lufia2ResumeNameCounterCaller(&name_dialog, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x868b50u && Lufia2ResumeNameConfirmation(&name_dialog, cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
    if ((entry == 0x868b4eu || entry == 0x868b50u) && *pc == 0x829396u &&
        Lufia2ResumeMenuSpriteMotion(&menu_presentation, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if ((entry == 0x868b4eu || entry == 0x868b50u) && *pc == 0x8297f8u &&
        Lufia2ResumeMenuMosaic(&menu_presentation, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    if (entry == 0x85ec9au && *pc == 0x85920eu) {
        const long cap = interp_step_cap();
        if (Lufia2ResumeBattlePartyTargetToggle(&battle_effect_presentation, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818aa7u &&
            (ResumeDirectBattleEffectCommand(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
             RunDirectBattleEffectCommandTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)))
            return true;
        if (Lufia2ResumeBattleTargetRender(&battle_effect_presentation, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if ((entry == 0x868b4eu || entry == 0x868b50u) &&
        (Lufia2ResumeEquipmentSlide(&menu_presentation, cpu, pc, steps, write_epoch, dynamic_epoch, result) ||
         Lufia2ResumeMenuPaletteCursor(&menu_presentation, cpu, pc, steps, write_epoch, dynamic_epoch, result) ||
         ((*pc == 0x82bf1fu || *pc == 0x82bf23u || *pc == 0x82bf4fu ||
           *pc == 0x82bf66u || *pc == 0x82bf72u) &&
          ResumeDirectPalettePanel(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result))))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if (*pc == 0x868b27u && Lufia2ResumeMenuPaletteFade(&menu_presentation, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL) && \
    defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    if ((entry == 0x869752u || entry == 0x869754u) && *pc == 0x86d3a2u &&
        Lufia2ResumeWorldDisplayDelay(&world_frame_transitions, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x869752u || entry == 0x869754u) && *pc == 0x869e38u &&
        Lufia2ResumeWorldSceneGate(&world_frame_transitions, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x869752u || entry == 0x869754u) && *pc == 0x869ecfu &&
        Lufia2ResumeWorldRegionDisplay(&world_frame_transitions, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x869752u || entry == 0x869754u) &&
        (*pc == 0x869279u || *pc == 0x869288u || *pc == 0x869adbu) &&
        Lufia2ResumeWorldFrameTransitions(&world_frame_transitions, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (*pc == 0x868b2bu || *pc == 0x868b41u || *pc == 0x868b3du) {
        const long cap = interp_step_cap();
        if (ResumeDirectMenuDisplayFade(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if ((*pc == 0x868b2bu || *pc == 0x868b27u) &&
            Lufia2ResumeMenuPaletteFade(&menu_presentation, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        if ((entry == 0x868b4eu || entry == 0x868b50u) && *pc == 0x82ec53u) {
            if (ResumeDirectMenuNameEntryChoice(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result))
                return true;
            return ResumeDirectMenuNameEntryParent(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        }
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if ((entry == 0x868b4eu || entry == 0x868b50u) &&
            (*pc == 0x82bf23u || *pc == 0x82bf72u) &&
            ResumeDirectPalettePanel(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
#endif
        return false;
    }
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    if (entry == 0x85ec9au && *pc == 0x85dd63u &&
        Lufia2ResumeBattleDecelerationVector(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    if (entry == 0x85ec9au && *pc == 0x81a12au &&
        Lufia2ResumeBattleActorPackedDraw(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && (*pc == 0x81a1ccu || *pc == 0x81a4f7u || *pc == 0x81a512u || *pc == 0x81a54au)) {
        if (Lufia2ResumeBattleActorSpawn(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818b18u &&
            Lufia2ResumeBattleActorCommands(&battle_actor_effects, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
    }
    if (entry == 0x85ec9au && *pc >= 0x81a69au && *pc <= 0x81a770u &&
        Lufia2ResumeBattleActorMotion(&battle_actor_effects, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc >= 0x81a605u && *pc <= 0x81a655u &&
        (*pc - 0x81a605u) % 10u == 0u && cpu->ram && cpu->PB == 0x81u && cpu->DB == 0x81u &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        Lufia2ResumeBattleActorLeaf(&battle_actor_effects, cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result, *pc + 9u))
        return true;
    if (entry == 0x85ec9au && (*pc == 0x818b18u || *pc == 0x818b08u) &&
        Lufia2ResumeBattleActorCommands(&battle_actor_effects, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (entry == 0x85ec9au && (*pc == 0x81c334u || *pc == 0x81c355u) &&
        ResumeDirectBattleFadeFrame(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (entry == 0x85ec9au && *pc == 0x81d466u &&
        ResumeDirectBattleTargetFrame(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    if (entry == 0x85ec9au && *pc == 0x85ecdeu && cpu->S == 0x1fd6u &&
        ResumeDirectSecondBattleQueue(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    if (entry == 0x85ec9au && *pc == 0x81cb99u &&
        ResumeDirectBattleCommandDraw(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && *pc == 0x818a5cu &&
        ResumeDirectBattleActorPrelude(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    if (entry == 0x85ec9au && (*pc == 0x8195f6u || *pc == 0x819634u) &&
        ResumeDirectBattleEffectDisplayCommand(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    while (entry == 0x85ec9au && (*pc == 0x81917fu || *pc == 0x81918fu || *pc == 0x819198u ||
            *pc == 0x8191adu || *pc == 0x81a5d5u || *pc == 0x81a5edu ||
            *pc == 0x8192e9u || *pc == 0x819e22u || *pc == 0x81940eu ||
            *pc == 0x8194cau || *pc == 0x81920fu || *pc == 0x819af7u || *pc == 0x819f8bu || *pc == 0x8194ebu || *pc == 0x819c76u || *pc == 0x819968u ||
            *pc == 0x819976u || *pc == 0x819e13u ||
            *pc == 0x819393u || *pc == 0x81a455u || *pc == 0x819cccu ||
            (*pc >= 0x81a605u && *pc <= 0x81a655u && (*pc - 0x81a605u) % 10u == 0u))) {
        const long cap = interp_step_cap();
        const uint64_t before = cpu->master_cycles;
        if ((*pc == 0x819f8bu || *pc == 0x819e13u) &&
            Lufia2ResumeBattleActorSound(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x819c76u &&
            Lufia2ResumeBattleScriptTargetStatus(&battle_effect_presentation, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x819968u &&
            Lufia2ResumeBattleRefreshTurn(&battle_effect_presentation, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81a455u &&
            Lufia2ResumeBattleActorSpawn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (ResumeDirectBattleScriptLeaf(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818aa7u &&
            (ResumeDirectBattleEffectCommand(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
             RunDirectBattleEffectCommandTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        if ((*pc == 0x818b08u || *pc == 0x818b18u) &&
            Lufia2ResumeBattleActorCommands(&battle_actor_effects, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        if (*pc == 0x818b2au &&
            RunDirectActorEffectsToFrameWait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
#endif
        if (cpu->master_cycles == before)
            break;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    if (entry == 0x85ec9au && *pc == 0x818c51u &&
        ResumeDirectBattleDisplayMode(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && *pc == 0x818befu &&
        Lufia2ResumeBattleDisplaySpriteUpload(&battle_sprite_upload, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc == 0x818bd6u &&
        Lufia2ResumeBattleDisplayCleanup(&battle_sprite_upload, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && *pc == 0x81b0bbu) {
        if (Lufia2ResumeBattleRoundOutcome(&battle_result_host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81b0c1u && Lufia2ResumeBattleCommandPhase(&battle_command_runtime, cpu, pc, steps,
                write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81892eu && Lufia2ResumeBattleCommandPhase(&battle_command_runtime, cpu, pc, steps,
                write_epoch, dynamic_epoch, result))
            return true;
    }
    if (entry == 0x85ec9au && (*pc == 0x81b196u || *pc == 0x81b1a2u) &&
        Lufia2ResumeBattleActionFinish(&battle_result_host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    if (entry == 0x85ec9au && *pc == 0x81958fu &&
        Lufia2ResumeBattleDisplayCommand(&battle_prepared_display, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (((entry == 0x85ec9au && (*pc == 0x8195c2u || *pc == 0x819602u)) ||
         (entry >= 0x808eefu && entry <= 0x808f92u && (*pc == 0x8195eau || *pc == 0x819628u))) &&
        Lufia2ResumeBattlePreparedCommand(&battle_prepared_display, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && Lufia2BattleResultEntry(*pc) &&
        Lufia2ResumeBattleResult(&battle_result_host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (entry == 0x848d53u && *pc == 0x848c95u)
        return Lufia2ResumeBattleSwirlRows(&battle_frame_render, cpu, pc, steps, write_epoch, dynamic_epoch, result);
    return entry == 0x85ec9au && *pc == 0x81b5c4u &&
        ResumeDirectBattleFrameSprites(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#else
    return RunDirectSchedulerWait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static const FieldScreenHost field_screen = {
    .resume_decompression = ResumeMapReloadDecompression,
    .resume_window_timer = Lufia2ResumeFieldWindowTimer,
    .bounce_target_excluded = lle_bounce_target_excluded,
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static DirectFieldCallFlow ResumeDirectFieldMenuRequest(CpuState *, uint32_t *, long *,
    long, uint64_t *, uint64_t *, int *);
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectServicesScreenTick(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunFieldScreenTick(&field_screen, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

static bool Lufia2DecompRunDirectFieldServices(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    (void)write_epoch;
    (void)dynamic_epoch;
    (void)result;
    return false;
#else
    if (getenv("SNESRECOMP_YIELD_STACK_DIAG"))
        return false;
    static const FieldFrameServicesHost host = {
        .frame_boundary = Lufia2DecompRunFieldFrameBoundary,
        .finish_frame = Lufia2RunFieldFrameEnd,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
        .resume_status = Lufia2ResumeFieldStatusRequest,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_ENTRY)
        .resume_actor_slots = RunDirectActorSlotCalls,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .run_instructions = RunDirectMapGraphicsInstructions,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .resume_menu = ResumeDirectFieldMenuRequest,
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        .resume_window_timer = Lufia2ResumeFieldWindowTimer,
        .resume_idle_effects = Lufia2ResumeIdleScreenEffects,
        .resume_text = Lufia2RunDirectFieldText,
        .screen_tick = RunDirectServicesScreenTick,
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_ENTRY)
        .enter_actor_slots = RunDirectActorSlotEntry,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
        .run_trigger = RunDirectFieldTriggerFront,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        .wait = RunDirectFieldWait,
#endif
    };
    return Lufia2RunFieldFrameServices(&host, cpu, pc, steps, interp_step_cap(),
        write_epoch, dynamic_epoch, result);
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
static bool ResumeDirectFieldRegionTrigger(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldRegionTrigger(&field_trigger, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static const FieldEventTimerHost field_event_timer = {
    .yield_bounce_enabled = lle_yield_bounce_enabled,
    .resume_actor_record = Lufia2ResumeActorRecord,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .resume_region_trigger = ResumeDirectFieldRegionTrigger,
#endif
};

static bool ResumeDirectFieldEventTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldEventTimer(&field_event_timer, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool RunDirectEventTimerBody(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, bool owned_active_slot, int *result) {
    return Lufia2RunFieldEventTimerBody(&field_event_timer, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, owned_active_slot, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
static const BattleQueueTransferHost battle_queue_transfer = {
    .owns_hook = Lufia2DecompBattleQueueHookOwned,
    .run_tail = Lufia2RunDirectRomTail,
};

static bool RunDirectBattleQueueRows(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunBattleQueueRows(&battle_queue_transfer, cpu, pc, steps,
        cap, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectSecondBattleQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleQueueUploadHost host = {
        .queue = &battle_queue_transfer,
        .owns_display_hook = Lufia2DecompTurnDisplayRegionHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
        .resume_owner = RunDirectResultBattleUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .resume_upkeep = ResumeDirectBattleFrameUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
        .owns_frame_decision = Lufia2DecompFrameDecisionHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .owns_counter_wait = Lufia2NativeCounterWaitHookOwned,
#endif
        .frame_opcode = Lufia2DecompRunFrameRegisterBoundary,
    };
    return Lufia2ResumeSecondBattleQueue(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
static bool ResumeDirectUpkeepStatusIcons(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeBattleFrameStatusIcons(&battle_result_host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectBattleFrameUpkeep(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address, uint8_t data_bank) {
    static const BattleFrameUpkeepHost host = {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
        .resume_owner = RunDirectResultBattleUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .resume_status_icons = ResumeDirectUpkeepStatusIcons,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
        .decision_owned = Lufia2DecompFrameDecisionHookOwned,
#else
        .decision_owned = NULL,
#endif
    };
    return Lufia2ResumeBattleFrameUpkeep(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, stack, return_address, data_bank);
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeDirectBattleTargetFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleTargetFrameHost host = {
        .queue_rows = RunDirectBattleQueueRows,
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
        .battle_input = RunDirectBattleInput,
        .display_hook = Lufia2DecompBattleDisplayHookOwned,
        .counter_hook = Lufia2NativeCounterWaitHookOwned,
    };
    return Lufia2ResumeBattleTargetFrame(cpu, pc, steps, write_epoch, dynamic_epoch, result, &host);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeDirectBattleFadeFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleFadeFrameHost host = {
        .resume_upkeep = ResumeDirectBattleFrameUpkeep,
        .counter_owned = Lufia2NativeCounterWaitHookOwned,
        .resume_scheduler = RunDirectSchedulerWait,
    };
    return Lufia2ResumeBattleFadeFrame(&host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectTargetDisplayUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleQueueUploadHost host = {
        .queue = &battle_queue_transfer,
        .owns_display_hook = Lufia2DecompBattleDisplayHookOwned,
        .frame_opcode = Lufia2DecompRunFrameRegisterBoundary,
    };
    return Lufia2ResumeTargetDisplayUpload(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleTargetCursorHost host = {
        .frame_opcode = Lufia2DecompRunFrameRegisterBoundary,
        .cursor_hook = Lufia2DecompTargetCursorHookOwned,
        .input_hook = Lufia2DecompBattleTargetInputHookOwned,
#if defined(LUFIA2_BATTLE_TARGET_MARKER_CLOCK_H)
        .marker_hook = Lufia2DecompTargetMarkerHookOwned,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
        .display_upload = ResumeDirectTargetDisplayUpload,
        .frame_upkeep = ResumeDirectBattleFrameUpkeep,
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .counter_hook = Lufia2NativeCounterWaitHookOwned,
#endif
#endif
    };
    return Lufia2ResumeBattleTargetCursorTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &host);
}
#endif

bool Lufia2DirectHasMapInstallCommitHook(uint32_t site) {
    return FindFrameReturnHook(site) != NULL;
}

static bool RunDirectMapGraphicsInstructions(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint32_t begin, uint32_t end) {
    while (*pc >= begin && *pc < end) {
        if (!DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, *pc);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, *pc, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x6bu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static DirectFieldCallFlow ResumeDirectFieldMenuRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldMenuRequest(Lufia2RunDirectRomTail, cpu, pc, steps,
        cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectBattleCommandQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleCommandQueueHost host = {
        .queue_rows = RunDirectBattleQueueRows,
        .queue_return = Lufia2RunBattleQueueReturn,
        .first_upload = Lufia2RunBattleFirstUpload,
        .second_upload = Lufia2RunBattleSecondUploadJsl,
        .turn_display_owned = Lufia2DecompTurnDisplayRegionHookOwned,
    };
    return Lufia2ResumeBattleCommandQueue(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectBattleCommandDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const BattleCommandDrawHost host = {
        .tile_owned = Lufia2DecompCommandTileHookOwned,
        .loop_owned = Lufia2DecompBattleCommandLoopHookOwned,
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
        .resume_queue = ResumeDirectBattleCommandQueue,
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        .resume_upkeep = ResumeDirectBattleFrameUpkeep,
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
    };
    return Lufia2ResumeBattleCommandDraw(&host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static inline bool MenuSpriteFrameParent(const CpuState *cpu, uint16_t stack) {
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
    if (stack >= 0x1fe3u && stack <= 0x1fedu &&
        (Lufia2PanelVerticalSlideCaller(cpu, stack + 3u) || Lufia2PanelHorizontalSlideCaller(cpu, stack + 3u)) &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x828b05u)
        return true;
#endif
    return cpu->ram && stack >= 0x1fe7u && stack <= 0x1ff1u && (stack & 1u) &&
        (Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x828b3fu ||
         Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x829395u ||
         Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x8297f7u ||
         Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x868b40u ||
         (stack == 0x1febu &&
          Lufia2DecompStackLongReturn(cpu->ram + 0x1fecu) == 0x868b2au &&
          Lufia2DecompStackLongReturn(cpu->ram + 0x1ff0u) == 0x82871eu &&
          cpu->ram[0x1ff3u] == 0x0eu && cpu->ram[0x1ff4u] == 0x9bu &&
          Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u));
}


static bool ResumeDirectMenuSpriteFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const MenuSpriteFrameHost host = {
        .parent_ready = MenuSpriteFrameParent,
        .resume_wait = RunDirectMenuWait,
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        .batch = Lufia2RunMenuSpriteBatch,
#endif
    };
    return Lufia2ResumeMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        &host);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)

bool Lufia2DecompItemRecordHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool EquipmentListDrawHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x82a3b4u || pc == 0x82a3f0u) && hook == Lufia2DecompEquipmentListDraw;
}

static bool ResumeDirectStatusLayer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const MenuStatusHost host = {
        .boundary_ready = DirectFieldBoundaryReadyWithHook,
        .has_hook = SchedulerWaitHasHook,
        .number_hook = MenuWindowNumberHookOwned,
        .item_hook = Lufia2DecompItemRecordHookOwned,
        .equipment_hook = EquipmentListDrawHookOwned,
        .write_word = bridge_bus_write_word,
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        .palette_hook = PalettePanelDispatchHookOwned,
        .correct_palette_sound = Lufia2SoundMenuCorrectTarget,
#endif
    };
    return Lufia2ResumeMenuStatusLayer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &host);
}

static bool ResumeDirectMenuWindowString(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const MenuWindowFrameHost host = {
        .has_hook = SchedulerWaitHasHook,
        .number_hook = MenuWindowNumberHookOwned,
        .write_word = bridge_bus_write_word,
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        .batch = Lufia2RunMenuWindowStringBatch,
#endif
    };
    return Lufia2ResumeMenuWindowString(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        &host);
}

static bool ResumeDirectMenuWindowRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeMenuWindowRequestReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif


static bool ResumeDirectMenuMapReload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeMenuMapReload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        ResumeMapReloadDecompression, ResumeDirectFieldEventTimer);
}

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool ResumeDirectSelectFieldReload(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeSelectFieldReload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        ResumeMapReloadDecompression,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
        ResumeDirectFieldEventTimer
#else
        NULL
#endif
    );
}
#endif

static const MapFadeRecoveryHost map_fade_recovery = {
    .resume_record = Lufia2ResumeActorRecord,
    .resume_event_timer = ResumeDirectFieldEventTimer,
    .resume_decompression = ResumeMapReloadDecompression,
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    .resume_probe = Lufia2ResumeFieldPlayerProbe,
#endif
#if defined(LUFIA2_HAVE_DIRECT_SCENE_REBUILD_FLAGS)
    .resume_rebuild = Lufia2ResumeDirectSceneActorRebuild,
    .resume_fine_position = Lufia2ResumeDirectSceneFinePosition,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .resume_wait = RunDirectFieldWait,
#endif
};

static const FieldMapRecoveryHost field_map_recovery = {
    .fade = &map_fade_recovery,
    .run_actor_slots = RunDirectActorSlotCalls,
    .owns_actor_slot = Lufia2DecompActorSlotPhaseHookOwned,
    .run_trigger_front = RunDirectFieldTriggerFront,
    .timer_frame_matches = Lufia2SceneTransitionEventTimerFrame,
    .resume_event_timer = ResumeDirectFieldEventTimer,
    .run_event_timer_body = RunDirectEventTimerBody,
#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
    .owns_map_poll = Lufia2DecompMapTransitionPollHookOwned,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    .resume_probe = Lufia2ResumeFieldPlayerProbe,
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .resume_wait = Lufia2ResumeMapRecoveryWait,
#endif
};

static bool ResumeDirectRecoveryActorSlotStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeRecoveryActorSlotStart(&field_map_recovery, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectReloadCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeFieldReloadCaller(&field_map_recovery, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG


#endif


#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
const FieldPlayerContinuationHost lufia2_field_player_continuation_host = {
    .resume_probe = Lufia2ResumeFieldPlayerProbe,
    .write_word = bridge_bus_write_word,
    .resume_record = Lufia2ResumeActorRecord,
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    .finish_record_caller = Lufia2RunActorRecordCallerTail,
    .run_player_slot = Lufia2RunPlayerSlotContinuation,
    .run_actor_slots = RunDirectActorSlotCalls,
#endif
};
#endif



static bool ResumeDirectStatusItemRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2ResumeStatusItemRequestReturn(ResumeDirectFieldFrameTail, cpu, pc,
        steps, cap, write_epoch, dynamic_epoch, result);
}


static const FieldFadeChildren field_fade_children = {
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .wait = RunDirectFieldWait,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .region_tail = Lufia2ResumeFieldRegionTail,
#endif
#else
    .wait = NULL,
#endif
};

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
const FieldRegionContinuationHost lufia2_field_region_continuation_host = {
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    .run_owner = RunNativeFieldRegionOwner,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .trigger_exit = Lufia2RunFieldTriggerExitStep,
    .resume_frame = ResumeDirectFieldFrameTail,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    .counter_wait_owned = Lufia2NativeCounterWaitHookOwned,
#endif
#endif
#else
    .run_owner = NULL,
#endif
};
#endif

#if !defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static const DirectContinuationRuntime field_contact_runtime = {
    .boundary_ready = DirectFieldBoundaryReady,
    .make_registers = DirectFieldRegisters,
    .run_boundary = RunDirectFieldBoundary,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    .run_hook = RunDirectFieldHook,
    .run_instructions = RunDirectMapGraphicsInstructions,
#endif
    .finish_wait = FinishDirectWait,
    .owner_crossed = interp_owner_crossed,
    .run_call = RunDirectFieldCall,
    .step_cap = interp_step_cap,
};
#endif

static const FieldContactRuntime field_contact = {
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    .timing = &lufia2_direct_continuation_runtime,
#else
    .timing = &field_contact_runtime,
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    .contact_tail = RunDirectFieldContactTail,
    .owns_trigger_hook = Lufia2DecompFieldTriggerFrontHookOwned,
    .frame_tail = ResumeDirectFieldFrameTail,
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    .region_trigger = ResumeDirectFieldRegionTrigger,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    .region_tail = Lufia2ResumeFieldRegionTail,
#endif
#endif
#endif
};

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
static bool RunDirectContactTimerSlot(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunDueFieldEventTimerSlot(&field_event_timer, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif

static bool RunDirectFieldIdleBody(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return Lufia2RunFieldIdleBody(&field_contact, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && \
    defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool ResumeDirectRewardRecovery(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8ec2aeu || !cpu->ram || cpu->S != 0x1ff0u ||
        cpu->PB != 0x8eu || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x8ec198u)
        return false;
    static const DirectRomStep counter[] = {
        {0x8ec2aeu, 0x42u, 0xa5u, 2u, 3u},
        {0x8ec2b0u, 0xc8u, 0xc9u, 2u, 2u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            counter, sizeof counter / sizeof counter[0]))
        return true;
    if (*pc != 0x8ec2b2u)
        return false;
    const DirectRomStep repeat = {0x8ec2b2u, 0xf6u, 0x90u, 2u, 2u + !cpu->_flag_C};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &repeat, 1u))
        return true;
    if (*pc != 0x8ec2aau)
        return false;
    const DirectFieldCallFlow recovery = RunDirectFieldCall(cpu, pc, 0x838192u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (recovery == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return recovery == DIRECT_FIELD_CALL_HANDOFF &&
        Lufia2ResumeMapRecoveryWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            0x1feau, 0x8ec2adu, result);
}
#endif

static bool Lufia2DecompRunDirectFieldContinuation(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    if (*pc == 0x838113u || *pc == 0x83811du) {
        const long cap = interp_step_cap();
        if (Lufia2ResumeFieldStatusRequest(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x838092u && cpu->S == 0x1fffu) {
            if (Lufia2RunFieldFrameEnd(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
            if (*pc == 0x838004u)
                return RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
        }
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
    if (*pc == 0x838069u && Lufia2ResumeFieldSceneDisplay(&field_scene_display, cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    if (*pc == 0x80b89du && Lufia2ResumeDirectFieldTextCountdown(cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
    if ((*pc == 0x809d00u || *pc == 0x809d3bu || *pc == 0x80a936u || *pc == 0x80a288u || *pc == 0x80afe7u || (*pc == 0x80a812u && cpu->_flag_N)) &&
        Lufia2ResumeDirectFieldTextExpiry(cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
    if (*pc == 0x838007u && cpu->ram && cpu->S == 0x1fffu && cpu->PB == 0x83u &&
        cpu->DB == 0x83u && cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D) {
        const long cap = interp_step_cap();
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x838007u, 0x838071u))
            return true;
        if (*pc == 0x838070u &&
            Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        if (*pc == 0x838004u)
            return RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    if (*pc == 0x83827du || *pc == 0x838281u || *pc == 0x838285u ||
        *pc == 0x83828cu || *pc == 0x838295u || *pc == 0x83829bu || *pc == 0x83829eu)
        return Lufia2ResumeFieldRegionTail(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
#endif
    const uint32_t script_select = 0x0083826bu;
    if (*pc == script_select &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFieldRegionHookOwned))
        return Lufia2RunFieldRegionScriptCall(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result);
    const uint32_t region_call = *pc;
    if ((region_call == 0x838265u || region_call == 0x838268u) &&
        cpu->PB == 0x83u && cpu->DB == 0x7eu && cpu->m_flag && !cpu->x_flag &&
        !cpu->D && !cpu->_flag_D && cpu->ram && cpu->S >= 0x1f20u &&
        cpu->S <= 0x1ffcu && cpu->ram[cpu->S + 1u] == 0x83u) {
        const long cap = interp_step_cap();
        const uint32_t target = region_call == 0x838265u ? 0x83b66eu : 0x83b747u;
        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (flow == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (flow == DIRECT_FIELD_CALL_NEXT && *pc == script_select)
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFieldRegionHookOwned);
        return Lufia2RunFieldRegionScriptCall(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
#endif
    if (*pc == 0x8380cdu || *pc == 0x83808fu
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
        || *pc == 0x83823bu
#endif
    ) {
        const long cap = interp_step_cap();
        if (*pc == 0x8380cdu && RunDirectFieldIdleBody(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
        if (*pc == 0x8381f6u && cpu->ram && cpu->S == 0x1ffbu &&
            cpu->PB == 0x83u && cpu->DB == 0x7eu && cpu->m_flag && !cpu->x_flag &&
            !cpu->D && !cpu->_flag_D && cpu->ram[0x1ffcu] == 0x83u &&
            cpu->ram[0x1ffeu] == 0x8eu && cpu->ram[0x1fffu] == 0x80u) {
            const long cap = interp_step_cap();
            const DirectFieldCallFlow contact = RunDirectFieldContactTail(cpu, pc, steps,
                cap, write_epoch, dynamic_epoch, 0x1ffdu, 0x808eu, result);
            if (contact == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
            if ((*pc == 0x838265u || *pc == 0x838268u || *pc == 0x83826bu ||
                 *pc == 0x83827du || *pc == 0x838285u || *pc == 0x83829eu) &&
                Lufia2ResumeFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
#endif
        }
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
        if (*pc == 0x83823bu && ResumeDirectFieldRegionTrigger(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result))
            return true;
#endif
        return *pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
            cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D &&
            ResumeDirectFieldFrameTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (*pc == 0x83aeb5u &&
        Lufia2ResumeFieldColourFade(cpu, pc, steps, interp_step_cap(), write_epoch,
            dynamic_epoch, result, &field_fade_children))
        return true;
    if (*pc == 0x83afe8u &&
        Lufia2ResumeFieldFadeEpilogue(cpu, pc, steps, interp_step_cap(), write_epoch,
            dynamic_epoch, result, &field_fade_children))
        return true;
    if (*pc == 0x83b005u &&
        Lufia2ResumeFieldMapFadeOut(cpu, pc, steps, interp_step_cap(), write_epoch,
            dynamic_epoch, result, &field_fade_children))
        return true;
    if (*pc == 0x83affdu && Lufia2IsFieldFadeWaitCaller(cpu))
        return RunDirectFieldWait(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result);
#endif
    if (*pc == 0x83afe3u || *pc == 0x83b000u)
        return Lufia2ResumeFieldFadeDecision(cpu, pc, steps, interp_step_cap(), write_epoch,
            dynamic_epoch, result, &field_fade_children);
    if (*pc == 0x838127u && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
        const long cap = interp_step_cap();
        const DirectFieldCallFlow selected = RunDirectFieldCall(cpu, pc, 0x84836au, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2RunStatusItemCall);
        if (selected == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        return selected == DIRECT_FIELD_CALL_NEXT &&
            ResumeDirectStatusItemRequestReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    if (*pc == 0x83ab4fu)
        Lufia2ResumeNestedActorRecord(cpu, pc, steps, write_epoch, dynamic_epoch);
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    if (Lufia2FieldPlayerPage(*pc)) {
        const FieldPlayerFlow player = Lufia2DispatchFieldPlayer(cpu, pc, steps,
            write_epoch, dynamic_epoch, result);
        if (player != FIELD_PLAYER_DECLINED)
            return player == FIELD_PLAYER_FINISHED;
    }
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    if (*pc == 0x83bc20u && Lufia2ResumePlayerSlotEpilogue(RunDirectActorSlotCalls, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x838081u &&
        Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#else
    (void)result;
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    static const FieldScreenRoutes screen_routes = {
        .screen = &field_screen,
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
        .resume_actor_slots = ResumeDirectRecoveryActorSlotStart,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        .resume_reward = ResumeDirectRewardRecovery,
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
        .resume_region = Lufia2ResumeFieldRegionTail,
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
        .resume_player_probe = Lufia2ResumeFieldPlayerProbe,
        .resume_movement_probe = Lufia2ResumeFieldPlayerMovementProbe,
#endif
    };
    const FieldScreenRouteFlow screen = Lufia2RunFieldScreenRoutes(&screen_routes, cpu, pc, steps,
        write_epoch, dynamic_epoch, result);
    if (screen != FIELD_SCREEN_ROUTE_CONTINUE)
        return screen == FIELD_SCREEN_ROUTE_FINISHED;
#endif
    static const FieldContactRoutes routes = {
        .contact = &field_contact,
        .event_timer_slot = RunDirectContactTimerSlot,
        .resume_event_timer = ResumeDirectFieldEventTimer,
        .select_contact = Lufia2RunFieldContactSelection,
        .contact_opcode = Lufia2RunFieldContactOpcode,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
        .owns_region_hook = Lufia2DecompFieldRegionHookOwned,
        .run_region_script = Lufia2RunFieldRegionScriptCall,
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
        .region_tail = Lufia2ResumeFieldRegionTail,
#endif
#endif
    };
    return Lufia2RunFieldContactRoutes(&routes, cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
    return false;
}
#endif
#endif
