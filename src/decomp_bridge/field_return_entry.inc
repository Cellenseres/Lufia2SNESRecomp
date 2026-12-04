#include "decomp_bridge/host_events.h"
#include "lufia2_map_load.h"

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
    const uint32_t key = *pc & 0x7fffffu;
    for (unsigned link = s_pre_opcode_hook_heads[key >> 8]; link;
         link = s_pre_opcode_hook_next[link - 1u]) {
        const unsigned slot = link - 1u;
        if (s_pre_opcode_hooks[slot].pc24 != key)
            continue;
        const InterpPreOpcodeHook hook = s_pre_opcode_hooks[slot].hook;
        if (!owns(*pc, hook))
            return false;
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
    return false;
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
typedef enum DirectFieldCallFlow {
    DIRECT_FIELD_CALL_DECLINED,
    DIRECT_FIELD_CALL_NEXT,
    DIRECT_FIELD_CALL_HANDOFF,
    DIRECT_FIELD_CALL_FINISHED,
} DirectFieldCallFlow;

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
bool Lufia2DecompFieldRebuildHookOwned(uint32_t, InterpPreOpcodeHook);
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

static bool DirectFieldBoundaryReadyWithHook(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap, bool (*owns_hook)(uint32_t, InterpPreOpcodeHook)) {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if (site >= 0x8293c2u && site <= 0x8293c4u)
        owns_hook = Lufia2DecompMenuWaitSaveHookOwned;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
    if (site == 0x83a692u || site == 0x83a6a6u)
        owns_hook = Lufia2DecompSceneSlotResetHookOwned;
    if (site == 0x83a6c7u || site == 0x83a6d5u)
        owns_hook = Lufia2DecompSceneClaimStepHookOwned;
#endif
    if (site == 0x81e7ecu || site == 0x81e308u || site == 0x81e310u ||
        site == 0x81e339u || site == 0x81e33du || site == 0x81e352u ||
        site == 0x81e369u || site == 0x81e380u ||
        (site >= 0x80837eu && site < 0x80844eu && (site - 0x80837eu) % 13u == 0u))
        owns_hook = Lufia2DecompBattleTurnSupportHookOwned;
    if ((site >= 0x8093feu && site <= 0x809553u) ||
        (site >= 0x809911u && site <= 0x8099b1u) ||
        (site >= 0x8099fdu && site <= 0x809a33u))
        owns_hook = Lufia2DecompSoundBoundaryHookOwned;
    if (site == 0x8188e9u)
        owns_hook = Lufia2DecompBattleTilemapHookOwned;
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    if (site == 0x808922u)
        owns_hook = MenuWindowNumberHookOwned;
#endif
    if (site == 0x81b680u)
        owns_hook = Lufia2DecompSpriteOverlayHookOwned;
    if (site >= 0x808eefu && site <= 0x808f92u)
        owns_hook = Lufia2DecompDecompressHookOwned;
#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION)
    if (site == 0x838007u)
        owns_hook = Lufia2DecompFieldFrameHookOwned;
#endif
    if (site == 0x83a746u)
        owns_hook = Lufia2DecompActorFinePositionHookOwned;
    if (site == 0x83a7cau || site == 0x83a804u)
        owns_hook = Lufia2DecompFieldRebuildHookOwned;
    if (site >= 0x8087fcu && site < 0x80882eu)
        owns_hook = Lufia2DecompTilemapStepHookOwned;
    if (site == 0x83b580u)
        owns_hook = MapLoadCommitHookOwned;
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    if (site == 0x00859ddau || site == 0x00859df0u)
        owns_hook = Lufia2DecompTurnDisplayRegionHookOwned;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
    if (site == 0x0085ecdbu || site == 0x0085ecdeu || site == 0x0085ece3u)
        owns_hook = Lufia2DecompBattleQueueHookOwned;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    if (site == 0x85ec85u || site == 0x85ec8fu)
        owns_hook = Lufia2DecompFrameDecisionHookOwned;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
    if (site == 0x859c68u || site == 0x859cc4u)
        owns_hook = Lufia2DecompBattleDisplayHookOwned;
#endif
#if defined(LUFIA2_BATTLE_TARGET_MARKER_CLOCK_H)
    if (site == 0x81d60eu)
        owns_hook = Lufia2DecompTargetMarkerHookOwned;
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    if (site == 0x809cb8u || site == 0x809cd9u || site == 0x809d00u ||
        site == 0x80bce4u || site == 0x80bcf5u || site == 0x80bd02u ||
        site == 0x80bd08u || site == 0x80bd3cu)
        owns_hook = Lufia2DecompTextStepHookOwned;
#endif
    if (site == 0x83823bu)
        owns_hook = Lufia2DecompFieldRegionHookOwned;
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    if (site == 0x008381cfu || site == 0x008381dbu || site == 0x008381fau)
        owns_hook = Lufia2DecompFieldTriggerFrontHookOwned;
#endif
    if (site == 0x80834cu)
        owns_hook = Lufia2DecompBattleMultiplyHookOwned;
    if (site == 0x848c91u)
        owns_hook = Lufia2DecompSwirlRimHookOwned;
    if (site == 0x848cddu || site == 0x848ce7u || site == 0x848cf3u)
        owns_hook = Lufia2DecompSwirlHdmaHookOwned;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (site == 0x848d4du)
        owns_hook = Lufia2NativeCounterWaitHookOwned;
#endif
    if (site == 0x81d593u || site == 0x81d5b2u || site == 0x81d5b7u ||
        site == 0x81d5e7u || site == 0x81d603u || site == 0x81d623u)
        owns_hook = Lufia2DecompTargetCursorHookOwned;
    if (site == 0x80cbaeu || site == 0x80cbbdu || site == 0x80cbf6u ||
        site == 0x80cbf9u || site == 0x80cc09u)
        owns_hook = Lufia2DecompEventTimerStepHookOwned;
    if (site == 0x81ccecu)
        owns_hook = Lufia2DecompBattlePartyInputHookOwned;
    if (site == 0x81d638u || site == 0x81d648u || site == 0x81d64eu)
        owns_hook = Lufia2DecompBattleTargetInputHookOwned;
#if defined(LUFIA2_BATTLE_TARGET_NAME_CLOCK_H)
    if (site == 0x81d58du)
        owns_hook = Lufia2DecompTargetNameHookOwned;
#endif
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
    if (site == 0x818a8cu || site == 0x818acfu)
        owns_hook = Lufia2DecompEffectBeginSlotHookOwned;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    if (site == 0x818b69u || site == 0x818b95u)
        owns_hook = Lufia2DecompEffectBackgroundHookOwned;
    if (site == 0x818a76u || site == 0x818ab9u || site == 0x818bc1u || site == 0x818b2du || site == 0x818b3cu ||
        site == 0x818b4bu || site == 0x818b5au || site == 0x818bcbu)
        owns_hook = BattleEffectReturnHookOwned;
#endif
#if defined(LUFIA2_EFFECT_CLEAR_CLOCK_H)
    if (site == 0x818bfbu)
        owns_hook = Lufia2DecompEffectClearHookOwned;
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    if (site == 0x809d00u || site == 0x809d35u)
        owns_hook = Lufia2DecompTextStepHookOwned;
#endif
    if (site == 0x81de88u || site == 0x81de8eu || site == 0x81de93u ||
        site == 0x81de95u || site == 0x81dea2u)
        owns_hook = Lufia2DecompBattleResultHookOwned;
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    if (site == 0x83bb93u || site == 0x83bba1u)
        owns_hook = Lufia2DecompActorSlotPhaseHookOwned;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    if (site == 0x85ec9au)
        owns_hook = Lufia2DecompBattleInputHookOwned;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    if (site == 0x818a7eu || site == 0x818aaau || site == 0x818ab4u || site == 0x818ac1u ||
        site == 0x818b1bu || site == 0x818b25u)
        owns_hook = Lufia2DecompEffectSlotHookOwned;
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    if (site == 0x83ab4fu)
        owns_hook = Lufia2DecompActorRecordOffsetsHookOwned;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    if (site == 0x83c0efu)
        owns_hook = Lufia2DecompPlayerStepHookOwned;
#endif
    if (site == 0x83bba5u || site == 0x83bbcfu || site == 0x83bbd1u || site == 0x83bbdau)
        owns_hook = Lufia2DecompActorSlotPhaseHookOwned;
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    if (site == 0x828b0cu)
        owns_hook = Lufia2DecompCursorPollHookOwned;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    if (site == 0x869288u)
        owns_hook = Lufia2DecompFrameDecisionHookOwned;
#endif
    if (site == 0x8293ccu || site == 0x868b52u || site == 0x868b6fu || site == 0x869756u)
        owns_hook = Lufia2DecompFrameRestoreHookOwned;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    if (site == 0x818a95u || site == 0x818b08u)
        owns_hook = Lufia2DecompEffectDispatchHookOwned;
#endif
    if (site == 0x81cb99u || site == 0x81cbb8u || site == 0x81cc93u || site == 0x81ccafu)
        owns_hook = Lufia2DecompCommandTileHookOwned;
    if (site == 0x81cbb2u)
        owns_hook = Lufia2DecompBattleCommandLoopHookOwned;
    if (site == 0x818b34u || site == 0x818b3au || site == 0x81cbf1u || site == 0x81cc07u)
        owns_hook = Lufia2DecompBattleCommandInputHookOwned;
    return steps < step_cap && cpu->master_cycles < s_lle_master_deadline &&
        !g_snes->inNmi && !g_snes->inIrq && !g_snes->hIrqEnabled && !g_snes->vIrqEnabled &&
        !cpu->emulation && cpu->S >= 0x1f03u && cpu->S <= 0x1fffu &&
        !g_interp_bridge_bounce_hook && !s_interp_bus_timing_active &&
        !s_pre_opcode_redirect_valid && !s_lle_unwind_active && !s_frame_paired_call.cpu &&
        Lufia2DecompFrameRangeAllows(site, site + length, owns_hook);
}

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN)
bool Lufia2DecompSelectResumeHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

static bool DirectFieldBoundaryReady(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap) {
    return DirectFieldBoundaryReadyWithHook(cpu, site, length, steps, step_cap, NULL);
}

static Interp816 DirectFieldRegisters(CpuState *cpu, uint32_t site) {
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

static void RunDirectFieldBoundary(CpuState *cpu, Interp816 *registers, uint32_t site,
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

static DirectFieldCallFlow RunDirectFieldCall(CpuState *cpu, uint32_t *pc,
    uint32_t target, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t)) {
    const uint32_t site = *pc;
    const uint8_t opcode = frame_size == 2u ? 0x20u : 0x22u;
    const unsigned length = frame_size + 1u;
    const uint32_t return_pc = site + length;
    if (!DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap) ||
        lle_bounce_target_excluded(target) || !cpu_dispatch_has_entry(cpu, target) ||
        cpu_dispatch_inline_arg_bytes(target))
        return DIRECT_FIELD_CALL_DECLINED;

    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &rom_offset);
    if (!cart || cart->rom[rom_offset + 1u] != (uint8_t)target ||
        cart->rom[rom_offset + 2u] != (uint8_t)(target >> 8) ||
        (frame_size == 3u && cart->rom[rom_offset + 3u] != (uint8_t)(target >> 16)))
        return DIRECT_FIELD_CALL_DECLINED;

    Interp816 called = registers;
    called.sp -= frame_size;
    called.k = (uint8_t)(target >> 16);
    called.pc = (uint16_t)target;
    const bool timed = Lufia2DecompNeedsTimedCall(site, target, &called);
    if (timed &&
        !((site == 0x828b1cu && target == 0x828b4bu) ||
          (site == 0x83afddu && target == 0x83aeb5u) ||
          (site == 0x81a6d5u && target == 0x85dd63u) ||
          (site == 0x828b36u && target == 0x829313u) ||
          (site == 0x829327u && target == 0x808878u) ||
          (site == 0x818bc7u && target == 0x85ec81u) ||
          (site == 0x81b62fu && target == 0x81b705u) ||
          (site == 0x858ba4u && target == 0x81bd47u) ||
          (site == 0x858c18u && target == 0x81bd47u) ||
          (site == 0x858a74u && target == 0x858c27u) ||
          (site == 0x00858a7du && target == 0x00858d2eu) ||
          (site == 0x00858db0u && target == 0x0081be54u) ||
          (site == 0x83863eu && target == 0x8eba81u) ||
          (site == 0x838642u && target == 0x83ab61u) ||
          (site == 0x838645u && target == 0x80ef8eu) ||
          (site == 0x80efafu && target == 0x80f2f3u) ||
          (site == 0x80f058u && target == 0x808e9du) ||
          (site == 0x80f24bu && target == 0x808e9du) ||
          (site == 0x80f2e5u && target == 0x80f338u) ||
          (site == 0x828b39u && target == 0x82c627u) ||
          (site == 0x828b3cu && target == 0x868b55u) ||
          (site == 0x829392u && target == 0x868b55u) ||
          (site == 0x8297f4u && target == 0x868b55u) ||
          ((site == 0x868b27u || site == 0x868b3du) && target == 0x868b55u) ||
          (site == 0x829a6au && target == 0x868f45u) ||
          (site == 0x829a6eu && target == 0x868f6fu) ||
          (site == 0x829a72u && target == 0x8690c0u) ||
          (site == 0x829a76u && target == 0x8690e6u) ||
          (site == 0x829a7au && target == 0x8690f9u) ||
          (site == 0x829a7eu && target == 0x86911fu) ||
          (site == 0x829a8cu && target == 0x828069u)))
        return DIRECT_FIELD_CALL_DECLINED;

    RunDirectFieldBoundary(cpu, &registers, site, opcode, frame_size == 2u ? 6u : 8u,
        steps, write_epoch, dynamic_epoch, run_boundary);
    assert(registers.k == called.k && registers.pc == called.pc && registers.sp == called.sp);
    if (timed) {
        *pc = target;
        ++*steps;
        return DIRECT_FIELD_CALL_HANDOFF;
    }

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
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static int RunActorRecordReturn(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, pc, opcode, true, true, true);
}

static bool ResumeDirectActorRecord(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack, uint32_t return_pc) {
    static const struct {
        uint16_t address;
        uint8_t opcode;
        uint8_t operand;
        uint8_t length;
        uint8_t cycles;
    } record[] = {
        {0xab4fu, 0x64u, 0xa8u, 2u, 3u},
        {0xab51u, 0xa5u, 0xa7u, 2u, 3u},
        {0xab53u, 0x0au, 0u, 1u, 2u},
        {0xab54u, 0x85u, 0xa9u, 2u, 3u},
        {0xab56u, 0x64u, 0xaau, 2u, 3u},
        {0xab58u, 0x65u, 0xa7u, 2u, 3u},
        {0xab5au, 0x85u, 0xabu, 2u, 3u},
        {0xab5cu, 0x64u, 0xacu, 2u, 3u},
        {0xab5eu, 0x64u, 0xadu, 2u, 3u},
        {0xab60u, 0x6bu, 0u, 1u, 6u},
    };
    if (cpu->PB != 0x83u || cpu->S + 3u != parent_stack || !cpu->m_flag ||
        cpu->x_flag != (return_pc == 0x83bba5u || return_pc == 0x83a852u || return_pc == 0x83a787u || return_pc == 0x83a692u) || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) + 1u != return_pc)
        return false;
    RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
        Lufia2DecompActorRecordOffsetsHookOwned);
    for (unsigned i = 0; i < sizeof record / sizeof record[0]; ++i) {
        const uint32_t site = 0x830000u | record[i].address;
        if (site < *pc)
            continue;
        if (site != *pc || !DirectFieldBoundaryReady(cpu, site, record[i].length, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = record[i].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(
            &registers, site, opcode, record[i].length, &offset);
        if (!cart || (record[i].length == 2u && cart->rom[offset + 1u] != record[i].operand))
            return false;

        RunDirectFieldBoundary(cpu, &registers, site, opcode, record[i].cycles, steps,
            write_epoch, dynamic_epoch, opcode == 0x6bu
                ? RunActorRecordReturn : Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    return *pc == return_pc && cpu->S == parent_stack;
}

static int RunActorRecordNearReturn(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, pc, opcode, false, true, false);
}

static void RunDirectActorRecordCallerTail(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    static const struct {
        uint32_t site;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } tail[] = {
        {0x83bcc1u, 0x000000u, 0xa9u, 2u, 2u},
        {0x83bcc3u, 0x7fd0aeu, 0x8fu, 4u, 5u},
        {0x83bcc7u, 0x000000u, 0x60u, 1u, 6u},
    };
    if (*pc != 0x83bcc1u || cpu->PB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))
        return;

    const uint16_t stack = cpu->S;
    const uint16_t saved = cpu->ram[stack + 1u] | ((uint16_t)cpu->ram[stack + 2u] << 8);
    if (saved != 0xbc1fu)
        return;
    const long cap = interp_step_cap();
    for (unsigned i = 0; i < sizeof tail / sizeof tail[0]; ++i) {
        const uint32_t site = tail[i].site;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, tail[i].length, *steps, cap))
            return;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site,
            tail[i].opcode, tail[i].length, &offset);
        if (!cart)
            return;
        for (unsigned byte = 1u; byte < tail[i].length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(tail[i].operand >> (8u * (byte - 1u))))
                return;
        RunDirectFieldBoundary(cpu, &registers, site, tail[i].opcode, tail[i].cycles,
            steps, write_epoch, dynamic_epoch, tail[i].opcode == 0x60u
                ? RunActorRecordNearReturn : Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    assert(*pc == (0x830000u | (saved + 1u)) && cpu->S == stack + 2u);
}

static void Lufia2DecompResumeNestedActorRecord(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (cpu->S < 0x1f03u || cpu->S > 0x1ffcu)
        return;
    const uint16_t parent_stack = cpu->S + 3u;
    const uint32_t return_pc = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) + 1u;
    if (return_pc != 0x83bcc1u && return_pc != 0x83bb14u)
        return;

    const uint32_t caller = return_pc - 4u;
    Interp816 registers = DirectFieldRegisters(cpu, caller);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, caller, 0x22u, 4u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x4fu ||
        cart->rom[offset + 2u] != 0xabu || cart->rom[offset + 3u] != 0x83u)
        return;
    if (ResumeDirectActorRecord(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, parent_stack, return_pc))
        RunDirectActorRecordCallerTail(cpu, pc, steps, write_epoch, dynamic_epoch);
}

static void RunDirectActorSlotChildWidths(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t site = 0x83bbcfu;
    if (*pc != site || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->D ||
        !cpu->ram || cpu->ram[0xa7u] >= 40u)
        return;
    if (!DirectFieldBoundaryReady(cpu, site, 2u, *steps, cap))
        return;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xe2u, 2u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x30u)
        return;
    RunDirectFieldBoundary(cpu, &registers, site, 0xe2u, 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
}

static bool RunDirectActorSlotPhase(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    static const struct {
        uint16_t address;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } selection[] = {
        {0xbba5u, 0x00a7u, 0xa4u, 2u, 3u},
        {0xbba7u, 0x0622u, 0xb9u, 3u, 4u},
        {0xbbaau, 0x0004u, 0x89u, 2u, 2u},
        {0xbbacu, 0x0023u, 0xd0u, 2u, 2u},
        {0xbbaeu, 0x0018u, 0x89u, 2u, 2u},
        {0xbbb0u, 0x000cu, 0xd0u, 2u, 2u},
        {0xbbb2u, 0x0001u, 0x89u, 2u, 2u},
        {0xbbb4u, 0x0016u, 0xd0u, 2u, 2u},
        {0xbbb6u, 0x0000u, 0x98u, 1u, 2u},
        {0xbbb7u, 0x0005u, 0xd0u, 2u, 2u},
        {0xbbbeu, 0x7fd0a1u, 0xafu, 4u, 5u},
        {0xbbc2u, 0x002cu, 0x89u, 2u, 2u},
        {0xbbc4u, 0x0003u, 0xf0u, 2u, 2u},
        {0xbbc6u, 0x0000u, 0x98u, 1u, 2u},
        {0xbbc7u, 0x0003u, 0xd0u, 2u, 2u},
        {0xbbd1u, 0x00a7u, 0xa5u, 2u, 3u},
        {0xbbd3u, 0x0000u, 0x1au, 1u, 2u},
        {0xbbd4u, 0x00a7u, 0x85u, 2u, 3u},
        {0xbbd6u, 0x0028u, 0xc9u, 2u, 2u},
        {0xbbd8u, 0x00c7u, 0xd0u, 2u, 2u},
    };
    const bool advance_slot = *pc == 0x83bbd1u;
    if (!cpu->m_flag || !cpu->x_flag || cpu->D || cpu->DB != 0x83u || cpu->ram[0xa7u] >= 40u)
        return false;
    for (unsigned i = 0; i < sizeof selection / sizeof selection[0]; ++i) {
        const uint32_t site = 0x830000u | selection[i].address;
        if (site == 0x83bbd1u && !advance_slot)
            break;
        if (site < *pc)
            continue;
        if (site != *pc)
            break;
        const unsigned length = selection[i].length;
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = selection[i].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(selection[i].operand >> (8u * (byte - 1u))))
                return false;

        const bool taken = (opcode == 0xd0u && !registers.z) || (opcode == 0xf0u && registers.z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, selection[i].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    if (advance_slot)
        return *pc == 0x83bba1u || *pc == 0x83bbdau;
    return *pc == 0x83bbb9u || *pc == 0x83bbc9u || *pc == 0x83bbccu || *pc == 0x83bbd1u;
}

static bool RunDirectActorSlotBranch(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (!DirectFieldBoundaryReady(cpu, *pc, 2u, *steps, step_cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x80u, 2u, &rom_offset);
    if (!cart || cart->rom[rom_offset + 1u] != 0x0eu)
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x80u, 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunActorSlotCall);
    ++*steps;
    *pc = 0x830000u | registers.pc;
    return true;
}

static bool RunDirectActorSlotReturn(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint32_t caller) {
    if (!DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, step_cap) ||
        cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != caller ||
        (caller == 0x008381a7u && interp_owner_crossed(cpu->S + 3u)))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &rom_offset))
        return false;
    const uint16_t actor_stack = cpu->S;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunActorSlotCall);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    assert(*pc == caller + 1u && cpu->S == actor_stack + 3u);
    ++*steps;
    return true;
}

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
static void RunDirectActorProbeBody(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    static const struct {
        uint16_t address;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
    } probe[] = {
        {0xc0efu, 0x06bau, 0xadu, 3u},
        {0xc0f2u, 0x008fu, 0x85u, 2u},
        {0xc0f4u, 0x06e2u, 0xadu, 3u},
        {0xc0f7u, 0x0091u, 0x85u, 2u},
    };
    if (!cpu->m_flag || cpu->DB != 0x83u || cpu->D)
        return;
    for (unsigned i = 0; i < sizeof probe / sizeof probe[0]; ++i) {
        const uint32_t site = 0x830000u | probe[i].address;
        const unsigned length = probe[i].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, probe[i].opcode, length, &offset);
        if (!cart || cart->rom[offset + 1u] != (uint8_t)probe[i].operand ||
            (length == 3u && cart->rom[offset + 2u] != (uint8_t)(probe[i].operand >> 8)))
            return;
        RunDirectFieldBoundary(cpu, &registers, site, probe[i].opcode, length + 1u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = 0x830000u | registers.pc;
        ++*steps;
    }
}

static int RunActorProbeReturn(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, pc, opcode, false, true, true);
}

static void Lufia2DecompResumeFieldPlayerProbe(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (cpu->PB != 0x83u || !cpu->m_flag || cpu->D ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffdu)
        return;
    const uint16_t stack = cpu->S;
    const uint32_t landing = 0x830000u |
        ((uint16_t)((cpu->ram[stack + 2u] << 8 | cpu->ram[stack + 1u]) + 1u));
    if (landing != 0x83822du &&
        landing != 0x83be04u && landing != 0x83bd2bu && landing != 0x83bc64u &&
        landing != 0x83c252u && landing != 0x83c41au && landing != 0x83c3e6u &&
        landing != 0x83c01fu && landing != 0x83c033u &&
        landing != 0x83bf36u && landing != 0x83bda2u &&
        landing != 0x83bf41u && landing != 0x83bcf2u && landing != 0x838526u &&
        landing != 0x83859du)
        return;
    const uint32_t caller = landing - 3u;
    Interp816 caller_registers = DirectFieldRegisters(cpu, caller);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&caller_registers, caller, 0x20u, 3u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0xefu || cart->rom[offset + 2u] != 0xc0u)
        return;
    const long cap = interp_step_cap();
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompPlayerStepHookOwned))
        RunDirectActorProbeBody(cpu, pc, steps, cap, write_epoch, dynamic_epoch);
    if (*pc != 0x83c0f9u || cpu->S != stack ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, RunActorProbeReturn);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    assert(*pc == landing && cpu->S == stack + 2u);
    ++*steps;
}

static void RunDirectActorPlayerProbe(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack) {
    const uint16_t probe_stack = cpu->S;
    if (cpu->PB != 0x83u || probe_stack < 0x1f03u || probe_stack > parent_stack - 2u ||
        Lufia2DecompStackLongReturn(cpu->ram + parent_stack + 1u) != 0x838080u ||
        cpu->ram[probe_stack + 1u] != 0xf1u || cpu->ram[probe_stack + 2u] != 0xc1u)
        return;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompPlayerStepHookOwned))
        RunDirectActorProbeBody(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
    if (*pc != 0x83c0f9u || cpu->S != probe_stack ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, step_cap))
        return;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &rom_offset))
        return;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunAotCallSite);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    assert(*pc == 0x83c1f2u && cpu->S == probe_stack + 2u);
    ++*steps;
    RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
        Lufia2DecompPlayerStepHookOwned);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
static bool RunDirectPlayerSlotEpilogue(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const bool change_width = *pc == 0x83bc25u;
    const unsigned length = change_width ? 2u : 1u;
    const uint8_t opcode = change_width ? 0xe2u : 0x60u;
    if (!DirectFieldBoundaryReady(cpu, *pc, length, *steps, step_cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, opcode, length, &rom_offset);
    if (!cart || (change_width && cart->rom[rom_offset + 1u] != 0x10u))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, opcode, change_width ? 3u : 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return true;
}

static bool RunDirectPlayerSlotSkip(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t site = 0x83bc20u;
    if (*pc != site || !DirectFieldBoundaryReady(cpu, site, 2u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x80u, 2u, &offset);
    if (!cart || cart->rom[offset + 1u] != 3u)
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0x80u, 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = 0x830000u | registers.pc;
    ++*steps;
    return *pc == 0x83bc25u;
}

static DirectFieldCallFlow RunDirectPlayerSlotContinuation(CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    uint16_t parent_stack, int *result) {
    const unsigned frame_depth = *pc == 0x83bc20u ? 2u : 4u;
    if (parent_stack < 0x1f07u || cpu->S != parent_stack - frame_depth)
        return DIRECT_FIELD_CALL_HANDOFF;
    const uint8_t *const frames = cpu->ram + parent_stack - 3u;
    for (unsigned boundary = 0; boundary < 10u; ++boundary) {
        if (cpu->PB != 0x83u || frames[2] != 0xbbu || frames[3] != 0xbbu)
            return DIRECT_FIELD_CALL_HANDOFF;
        uint32_t target;
        switch (*pc) {
        case 0x83c202u: case 0x83c206u: case 0x83c217u: case 0x83c243u:
            if (cpu->S != parent_stack - 4u ||
                !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompPlayerStepHookOwned))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83c245u:
            if (cpu->S != parent_stack - 4u || frames[0] != 0x24u || frames[1] != 0xbcu ||
                !RunDirectPlayerSlotEpilogue(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bc20u:
            if (cpu->S != parent_stack - 2u || !cpu->m_flag || cpu->x_flag ||
                !RunDirectPlayerSlotSkip(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bc25u:
            if (cpu->S != parent_stack - 2u ||
                !RunDirectPlayerSlotEpilogue(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bc27u:
            if (cpu->S != parent_stack - 2u ||
                !RunDirectPlayerSlotEpilogue(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            assert(cpu->S == parent_stack && *pc == 0x83bbbcu);
            return DIRECT_FIELD_CALL_NEXT;
        case 0x83c1feu: target = 0x8ebbafu; break;
        case 0x83c20fu: target = 0x83d350u; break;
        case 0x83c213u: target = 0x8eb63bu; break;
        default: return DIRECT_FIELD_CALL_HANDOFF;
        }
        if (cpu->S != parent_stack - 4u)
            return DIRECT_FIELD_CALL_HANDOFF;
        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, target, 3u,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (flow != DIRECT_FIELD_CALL_NEXT)
            return flow;
    }
    return DIRECT_FIELD_CALL_HANDOFF;
}
#endif

static bool RunDirectActorSlotFinish(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch);

static DirectFieldCallFlow RunDirectActorSlotCalls(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t parent_stack = cpu->S;
    if (parent_stack < 0x1f03u || parent_stack > 0x1ffcu)
        return DIRECT_FIELD_CALL_HANDOFF;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + parent_stack + 1u);
    if (caller != 0x838080u && caller != 0x008381a7u)
        return DIRECT_FIELD_CALL_HANDOFF;
    unsigned previous_slot = UINT32_MAX;
    for (unsigned boundary = 0; boundary < 7u * 40u + 2u; ++boundary) {
        if (cpu->S != parent_stack || cpu->PB != 0x83u)
            return DIRECT_FIELD_CALL_HANDOFF;
        uint32_t target;
        uint8_t frame_size = 2u;
        switch (*pc) {
        case 0x83bba1u:
            /* A repeated traversal boundary must have advanced the slot. */
            if (previous_slot != UINT32_MAX && cpu->ram[0xa7u] <= previous_slot)
                return DIRECT_FIELD_CALL_HANDOFF;
            previous_slot = cpu->ram[0xa7u];
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompActorSlotPhaseHookOwned))
                continue;
            if (!cpu->m_flag || !cpu->x_flag)
                return DIRECT_FIELD_CALL_HANDOFF;
            target = 0x83ab4fu;
            frame_size = 3u;
            break;
        case 0x83bba5u:
        case 0x83bbd1u:
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorSlotPhaseHookOwned) &&
                !RunDirectActorSlotPhase(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bbcfu:
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorSlotPhaseHookOwned))
                continue;
            RunDirectActorSlotChildWidths(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
            if (*pc == 0x83bbd1u)
                continue;
            return DIRECT_FIELD_CALL_HANDOFF;
        case 0x83bbdau:
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorSlotPhaseHookOwned) &&
                !RunDirectActorSlotFinish(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bbbcu:
            if (!RunDirectActorSlotBranch(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bbf2u:
            return RunDirectActorSlotReturn(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, caller)
                ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
        case 0x83bbb9u: target = 0x83bbf3u; break;
        case 0x83bbc9u: target = 0x83c7f8u; break;
        case 0x83bbccu: target = 0x83d508u; break;
        default: return DIRECT_FIELD_CALL_HANDOFF;
        }
        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunActorSlotCall);
        if (flow != DIRECT_FIELD_CALL_NEXT) {
            if (flow == DIRECT_FIELD_CALL_HANDOFF && target == 0x83ab4fu && *pc == target &&
                ResumeDirectActorRecord(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, parent_stack, 0x83bba5u))
                continue;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
            if (flow == DIRECT_FIELD_CALL_HANDOFF && target == 0x83bbf3u && *pc == 0x83ab4fu &&
                cpu->S == parent_stack - 7u &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x83bcc0u &&
                cpu->ram[cpu->S + 4u] == 0x1fu && cpu->ram[cpu->S + 5u] == 0xbcu) {
                Lufia2DecompResumeNestedActorRecord(cpu, pc, steps, write_epoch, dynamic_epoch);
                if (*pc == 0x83bc20u) {
                    const DirectFieldCallFlow player = RunDirectPlayerSlotContinuation(cpu, pc, steps,
                        step_cap, write_epoch, dynamic_epoch, parent_stack, result);
                    if (player == DIRECT_FIELD_CALL_NEXT)
                        continue;
                    return player;
                }
                return DIRECT_FIELD_CALL_HANDOFF;
            }
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
            if (flow == DIRECT_FIELD_CALL_HANDOFF && target == 0x83bbf3u && *pc == 0x83c0efu) {
                RunDirectActorPlayerProbe(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, parent_stack);
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
                const DirectFieldCallFlow player = RunDirectPlayerSlotContinuation(cpu, pc,
                    steps, step_cap, write_epoch, dynamic_epoch, parent_stack, result);
                if (player == DIRECT_FIELD_CALL_NEXT)
                    continue;
                return player;
#endif
            }
#endif
            return flow;
        }
    }
    return DIRECT_FIELD_CALL_HANDOFF;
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
static bool RunDirectFieldTriggerExitStep(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const bool restore_status = *pc == 0x83829eu;
    const uint8_t opcode = restore_status ? 0x28u : 0x60u;
    if (!DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, step_cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, opcode, 1u, &rom_offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, opcode, restore_status ? 4u : 6u,
        steps, write_epoch, dynamic_epoch, restore_status
            ? Lufia2DecompRunFrameRegisterBoundary : Lufia2DecompRunFrameWaitBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return true;
}

static DirectFieldCallFlow RunDirectFieldTriggerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack,
    uint16_t return_word, int *result) {
    if (cpu->PB != 0x83u || cpu->S != parent_stack - 1u)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldRegionHookOwned)) {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        if (*pc != 0x83823bu)
            return DIRECT_FIELD_CALL_HANDOFF;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result, 0x83823bu, 0x838265u))
            return DIRECT_FIELD_CALL_FINISHED;
        if (*pc == 0x83823bu)
            return DIRECT_FIELD_CALL_HANDOFF;
#else
        return DIRECT_FIELD_CALL_HANDOFF;
#endif
    }
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    if (Lufia2DecompFieldRegionEntry(*pc)) {
        const FieldRegionOwnerFlow region = RunNativeFieldRegionOwner(cpu, pc, steps,
            step_cap, write_epoch, dynamic_epoch, false, false, result);
        if (region == FIELD_REGION_OWNER_FINISHED)
            return DIRECT_FIELD_CALL_FINISHED;
    }
#else
    (void)result;
#endif
    if (*pc != 0x83829eu || cpu->S != parent_stack - 1u ||
        !RunDirectFieldTriggerExitStep(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
        return DIRECT_FIELD_CALL_HANDOFF;
    if (*pc != 0x83829fu || cpu->S != parent_stack ||
        cpu->ram[parent_stack + 1u] != (uint8_t)return_word ||
        cpu->ram[parent_stack + 2u] != (uint8_t)(return_word >> 8) ||
        !RunDirectFieldTriggerExitStep(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
        return DIRECT_FIELD_CALL_HANDOFF;
    assert(*pc == 0x830000u + return_word + 1u && cpu->S == parent_stack + 2u);
    return DIRECT_FIELD_CALL_NEXT;
}
#endif

static void RunDirectEventTimerPrefix(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } prefix[] = {
        {0x80cbaeu, 0x0000u, 0x8bu, 1u, 3u},
        {0x80cbafu, 0x0000u, 0x08u, 1u, 3u},
        {0x80cbb0u, 0x0010u, 0xc2u, 2u, 3u},
        {0x80cbb2u, 0x1273u, 0x9cu, 3u, 4u},
        {0x80cbb5u, 0x0002u, 0xa9u, 2u, 2u},
        {0x80cbb7u, 0x05b5u, 0x1cu, 3u, 6u},
        {0x80cbbau, 0x0000u, 0xa2u, 3u, 3u},
    };
    if (cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x1273u))
        return;

    for (unsigned index = 0u; index < sizeof prefix / sizeof prefix[0]; ++index) {
        const uint32_t site = prefix[index].site;
        const unsigned length = prefix[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, prefix[index].opcode, length, &offset);
        if (!cart)
            return;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(prefix[index].operand >> (8u * (byte - 1u))))
                return;
        RunDirectFieldBoundary(cpu, &registers, site, prefix[index].opcode, prefix[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
}

static int RunDirectFieldContactBoundary(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site == 0x8381d8u)
        return Lufia2DecompRunDirectCallWithWidths(
            registers, site, opcode, 0x8380cdu, false, true, true);
    if (site == 0x8381f6u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x83b8bfu, false);
    if (site == 0x83822au)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x83c0efu, false);
    if (site == 0x838233u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x80e722u, true);
    if (site == 0x838237u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x80cbaeu, true);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static DirectFieldCallFlow RunDirectPendingFieldTrigger(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83822au || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag)
        return DIRECT_FIELD_CALL_HANDOFF;
    DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x83c0efu, 2u,
        steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectFieldContactBoundary);
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
    if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83c0efu && cpu->ram &&
        cpu->S == 0x1ffau && cpu->ram[0x1ffbu] == 0x2cu && cpu->ram[0x1ffcu] == 0x82u &&
        cpu->ram[0x1ffeu] == 0x8eu && cpu->ram[0x1fffu] == 0x80u) {
        Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
        if (*pc == 0x83822du && cpu->S == 0x1ffcu)
            flow = DIRECT_FIELD_CALL_NEXT;
    }
#endif
    if (flow != DIRECT_FIELD_CALL_NEXT)
        return flow == DIRECT_FIELD_CALL_DECLINED ? DIRECT_FIELD_CALL_HANDOFF : flow;

    static const uint8_t load_index[] = {0xa2u, 0xa0u};
    for (unsigned index = 0u; index < sizeof load_index / sizeof load_index[0]; ++index) {
        const uint32_t site = 0x83822du + 3u * index;
        if (*pc != site || cpu->x_flag ||
            !DirectFieldBoundaryReady(cpu, site, 3u, *steps, step_cap))
            return DIRECT_FIELD_CALL_HANDOFF;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, load_index[index], 3u, &offset);
        if (!cart || cart->rom[offset + 1u] || cart->rom[offset + 2u])
            return DIRECT_FIELD_CALL_HANDOFF;
        RunDirectFieldBoundary(cpu, &registers, site, load_index[index], 3u, steps,
            write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
    flow = RunDirectFieldCall(cpu, pc, 0x80e722u, 3u,
        steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectFieldContactBoundary);
    if (flow != DIRECT_FIELD_CALL_NEXT)
        return flow == DIRECT_FIELD_CALL_DECLINED ? DIRECT_FIELD_CALL_HANDOFF : flow;
    flow = RunDirectFieldCall(cpu, pc, 0x80cbaeu, 3u,
        steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectFieldContactBoundary);
    return flow == DIRECT_FIELD_CALL_DECLINED ? DIRECT_FIELD_CALL_HANDOFF : flow;
}

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
static bool ResumeDirectFieldEventTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
static bool RunDirectFieldIdleBody(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static DirectFieldCallFlow RunDirectFieldContactTail(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack,
    uint16_t return_word, int *result) {
    if (*pc == 0x8381f6u) {
        const DirectFieldCallFlow contact = RunDirectFieldCall(cpu, pc, 0x83b8bfu, 2u,
            steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectFieldContactBoundary);
        if (contact != DIRECT_FIELD_CALL_NEXT)
            return contact;
        if (cpu->S != parent_stack - 2u || cpu->ram[cpu->S + 1u] != 0x83u ||
            !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, step_cap))
            return DIRECT_FIELD_CALL_HANDOFF;
        Interp816 registers = DirectFieldRegisters(cpu, *pc);
        unsigned rom_offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0xabu, 1u, &rom_offset))
            return DIRECT_FIELD_CALL_HANDOFF;
        RunDirectFieldBoundary(cpu, &registers, *pc, 0xabu, 4u,
            steps, write_epoch, dynamic_epoch, RunDirectFieldContactBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    if (*pc == 0x8381fau) {
        const bool prepared = RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned);
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        if (!prepared && RunDirectMapGraphicsInstructions(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result, 0x8381fau, 0x83822au))
            return DIRECT_FIELD_CALL_FINISHED;
#else
        (void)prepared;
#endif
    }
    if (*pc == 0x83822au) {
        const DirectFieldCallFlow pending = RunDirectPendingFieldTrigger(
            cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        if (pending != DIRECT_FIELD_CALL_NEXT) {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
            if (pending != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x80cbaeu || cpu->PB != 0x80u ||
                cpu->S != parent_stack - 4u ||
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x83823au)
                return pending;
            if (ResumeDirectFieldEventTimer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return DIRECT_FIELD_CALL_FINISHED;
            if (*pc != 0x83823bu || cpu->S != parent_stack - 1u)
                return DIRECT_FIELD_CALL_HANDOFF;
#else
            return pending;
#endif
        }
    }
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    if (*pc == 0x83823bu)
        return RunDirectFieldTriggerReturn(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, parent_stack, return_word, result);
#endif
    return DIRECT_FIELD_CALL_HANDOFF;
}

static bool FinishDirectWait(CpuState *, uint32_t, long, long, int *);

static bool RunDirectFieldContactSelection(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (*pc != 0x8381cfu || cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->ram ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned))
        return true;

    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } checks[] = {
        {0x8381cfu, 0x09a7u, 0xadu, 3u, 4u},
        {0x8381d2u, 0x0001u, 0x89u, 2u, 2u},
        {0x8381d4u, 0x0024u, 0xf0u, 2u, 2u},
        {0x8381d6u, 0x0010u, 0xe2u, 2u, 3u},
    };
    for (unsigned index = 0u; index < sizeof checks / sizeof checks[0]; ++index) {
        const uint32_t site = checks[index].site;
        if (*pc != site)
            break;
        const uint8_t opcode = checks[index].opcode;
        const unsigned length = checks[index].length;
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte) {
            if (cart->rom[offset + byte] != (uint8_t)(checks[index].operand >> (8u * (byte - 1u))))
                return false;
        }
        const unsigned cycles = checks[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
    return *pc == 0x8381d8u || *pc == 0x8381fau;
}

static DirectFieldCallFlow RunDirectFieldTriggerFront(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t return_word, int *result) {
    const uint16_t parent_stack = cpu->S;
    if (cpu->PB != 0x83u || parent_stack < 0x1f20u || parent_stack > 0x1ffdu ||
        cpu->ram[parent_stack + 1u] != (uint8_t)return_word ||
        cpu->ram[parent_stack + 2u] != (uint8_t)(return_word >> 8) ||
        !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned) || *pc != 0x8381cbu)
        return DIRECT_FIELD_CALL_HANDOFF;

    const DirectFieldCallFlow timers = RunDirectFieldCall(cpu, pc, 0x80cbaeu, 3u,
        steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (timers != DIRECT_FIELD_CALL_NEXT) {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
        if (timers != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x80cbaeu ||
            cpu->PB != 0x80u || cpu->S != parent_stack - 4u ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x8381ceu)
            return timers;
        if (ResumeDirectFieldEventTimer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return DIRECT_FIELD_CALL_FINISHED;
        if (cpu->S != parent_stack - 1u)
            return DIRECT_FIELD_CALL_HANDOFF;
#else
        return timers;
#endif
    }

    if (!RunDirectFieldContactSelection(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch)) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return DIRECT_FIELD_CALL_FINISHED;
        return DIRECT_FIELD_CALL_HANDOFF;
    }
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return DIRECT_FIELD_CALL_FINISHED;

    if (*pc == 0x8381d8u) {
        const DirectFieldCallFlow idle = RunDirectFieldCall(cpu, pc, 0x8380cdu, 2u,
            steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectFieldContactBoundary);
        if (idle != DIRECT_FIELD_CALL_NEXT) {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
            if (idle != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x8380cdu ||
                return_word != 0x81b5u || cpu->S != parent_stack - 3u)
                return idle;
            if (RunDirectFieldIdleBody(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return DIRECT_FIELD_CALL_FINISHED;
#else
            return idle;
#endif
        } else if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned)) {
            return DIRECT_FIELD_CALL_HANDOFF;
        }
    }
    return RunDirectFieldContactTail(cpu, pc, steps, step_cap, write_epoch,
        dynamic_epoch, parent_stack, return_word, result);
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectFieldFrameEnd(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const struct {
        uint16_t site;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
        uint32_t operand;
    } ending[] = {
        {0x8092u, 0xadu, 3u, 4u, 0x17acu},
        {0x8095u, 0xc9u, 2u, 2u, 0xffu},
        {0x8097u, 0xf0u, 2u, 2u, 0x04u},
        {0x8099u, 0x22u, 4u, 8u, 0x80953bu},
        {0x809du, 0xadu, 3u, 4u, 0x099bu},
        {0x80a0u, 0x10u, 2u, 2u, 0x03u},
        {0x80a2u, 0x82u, 3u, 4u, 0xff5fu},
        {0x80a5u, 0xadu, 3u, 4u, 0x057cu},
        {0x80a8u, 0xf0u, 2u, 2u, 0x04u},
        {0x80aau, 0x22u, 4u, 8u, 0x8ebb2eu},
        {0x80aeu, 0xa9u, 2u, 2u, 0x40u},
        {0x80b0u, 0x20u, 3u, 6u, 0x83867bu},
        {0x80b3u, 0xf0u, 2u, 2u, 0x15u},
        {0x80b5u, 0xafu, 4u, 5u, 0x7fd0a1u},
        {0x80b9u, 0xd0u, 2u, 2u, 0x0fu},
        {0x80bbu, 0x20u, 3u, 6u, 0x8380cdu},
        {0x80beu, 0xd0u, 2u, 2u, 0x0au},
        {0x80c0u, 0xafu, 4u, 5u, 0x7fd0feu},
        {0x80c4u, 0xd0u, 2u, 2u, 0x04u},
        {0x80c6u, 0x22u, 4u, 8u, 0x8eb000u},
        {0x80cau, 0x82u, 3u, 4u, 0xff37u},
    };
    if (*pc != 0x838092u)
        return false;

    bool returned_from_sound = false;
    for (unsigned index = 0u; index < sizeof ending / sizeof ending[0]; ++index) {
        const uint32_t site = 0x830000u | ending[index].site;
        if (site < *pc)
            continue;
        /* The sound hook advances the return PC while leaving PB in bank 80. */
        const bool sound_return = returned_from_sound && site == 0x83809du && cpu->PB == 0x80u;
        if (site != *pc || (cpu->PB != 0x83u && !sound_return) || cpu->DB != 0x83u ||
            cpu->m_flag != 1u || cpu->D || cpu->_flag_D)
            break;

        const uint8_t opcode = ending[index].opcode;
        const unsigned length = ending[index].length;
        const uint32_t operand = ending[index].operand;
        if (opcode == 0x20u || opcode == 0x22u) {
            const uint16_t caller_stack = cpu->S;
            const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, operand,
                length - 1u, steps, step_cap, write_epoch, dynamic_epoch, result,
                Lufia2DecompRunFieldFrameBoundary);
            if (flow != DIRECT_FIELD_CALL_NEXT)
                return flow == DIRECT_FIELD_CALL_FINISHED;
            returned_from_sound = site == 0x838099u && *pc == 0x83809du && cpu->S == caller_stack;
            continue;
        }
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            break;

        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned rom_offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &rom_offset);
        if (!cart)
            break;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[rom_offset + byte] != (uint8_t)(operand >> (8u * (byte - 1u))))
                return false;
        const bool taken = (opcode == 0xf0u && registers.z) ||
            (opcode == 0xd0u && !registers.z) || (opcode == 0x10u && !registers.n);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, ending[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunFieldFrameBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    return false;
}

static bool FinishDirectWait(CpuState *cpu, uint32_t pc, long steps, long step_cap, int *result) {
    if (steps >= step_cap || !s_lle_master_deadline || cpu->master_cycles < s_lle_master_deadline)
        return false;

    s_lle_resume_pc24 = pc;
    cpu_mirrors_to_p(cpu);
    bridge_apu_flush(cpu);
    *result = 1;
    return true;
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool RunDirectFieldWait(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t caller_stack = cpu->S;
    const uint16_t return_word = (uint16_t)(*pc + 2u);
    const bool nested = *pc == 0x83afe0u || *pc == 0x83affdu || *pc == 0x83b1a4u;
    const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x83900cu, 2u,
        steps, step_cap, write_epoch, dynamic_epoch, result,
        nested ? Lufia2DecompRunRomCall : Lufia2DecompRunFieldFrameBoundary);
    if (flow != DIRECT_FIELD_CALL_HANDOFF)
        return flow == DIRECT_FIELD_CALL_FINISHED;

    if ((*pc != 0x83900cu && *pc != 0x83900eu) || cpu->PB != 0x83u ||
        cpu->S != caller_stack - 2u ||
        cpu->ram[caller_stack - 1u] != (uint8_t)return_word || cpu->ram[caller_stack] != (uint8_t)(return_word >> 8))
        return false;
    do {
        if (cpu->master_cycles >= s_lle_master_deadline)
            return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            return false;
    } while (nested && *steps < step_cap &&
        (*pc == 0x83900cu || *pc == 0x83900eu || *pc == 0x839010u));
    return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeDirectFieldStatusRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool ResumeDirectFieldFrameTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->S != 0x1fffu)
        return false;
    if (*pc == 0x83808fu) {
        const DirectFieldCallFlow idle = RunDirectFieldCall(cpu, pc, 0x838103u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFieldFrameBoundary);
        if (idle == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (idle != DIRECT_FIELD_CALL_NEXT) {
            if (idle != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            if (ResumeDirectFieldStatusRequest(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x838092u)
                return false;
        }
    }
    if (RunDirectFieldFrameEnd(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (*pc == 0x838004u)
        return RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
    return false;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeActorSlotEpilogue(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->PB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffau)
        return false;
    const uint16_t parent_stack = cpu->S + 2u;
    if (cpu->ram[parent_stack - 1u] != 0xbbu || cpu->ram[parent_stack] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + parent_stack + 1u) != 0x838080u)
        return false;
    const long cap = interp_step_cap();
    if (!RunDirectPlayerSlotSkip(cpu, pc, steps, cap, write_epoch, dynamic_epoch) ||
        !RunDirectPlayerSlotEpilogue(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch) || *pc != 0x83bc27u ||
        !RunDirectPlayerSlotEpilogue(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
        return FinishDirectWait(cpu, *pc, *steps, cap, result);
    assert(cpu->S == parent_stack && *pc == 0x83bbbcu);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const DirectFieldCallFlow resumed = RunDirectActorSlotCalls(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
    return resumed == DIRECT_FIELD_CALL_FINISHED ||
        FinishDirectWait(cpu, *pc, *steps, cap, result);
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
    const uint32_t key = pc & 0x7fffffu;
    for (unsigned link = s_pre_opcode_hook_heads[key >> 8]; link;
         link = s_pre_opcode_hook_next[link - 1u]) {
        const unsigned slot = link - 1u;
        if (s_pre_opcode_hooks[slot].pc24 == key)
            return owns(pc, s_pre_opcode_hooks[slot].hook);
    }
    return false;
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool RunDirectMenuWait(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu != &g_cpu || !g_snes || !cpu->ram || g_snes->ram != cpu->ram ||
        cpu->PB != 0x86u || cpu->emulation || g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        s_interp_bounce_owner_depth || s_lle_unwind_active || !s_lle_master_deadline ||
        itrace_enabled() || s_interp_pctrace || g_interp_bridge_pc_hook ||
        Lufia2NativeObserversActive())
        return false;

    static const uint32_t entries[] = {0x868b48u, 0x868b49u, 0x868b4au, 0x868b4cu, 0x868b4eu};
    for (unsigned i = 0; i + 1u < sizeof entries / sizeof entries[0]; ++i) {
        if (*pc != entries[i])
            continue;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        bool (*owns)(uint32_t, InterpPreOpcodeHook) = *pc == 0x868b4cu
            ? MenuWorldWaitHookOwned : Lufia2DecompMenuWaitSaveHookOwned;
        if (!Lufia2DecompFrameRangeAllows(*pc, entries[i + 1u], owns) ||
            !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, owns))
            return false;
        if (*pc != entries[i + 1u])
            break;
    }
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (*pc != 0x868b4eu ||
        !SchedulerWaitHasHook(0x868b4eu, MenuWorldWaitHookOwned) ||
        !SchedulerWaitHasHook(0x868b50u, MenuWorldWaitHookOwned) ||
        !Lufia2DecompFrameRangeAllows(0x868b4eu, 0x868b52u, MenuWorldWaitHookOwned))
        return false;

    do {
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                MenuWorldWaitHookOwned))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    } while (*pc == 0x868b4eu || *pc == 0x868b50u);
    return false;
}
#endif

static int RunDirectMenuWindowRequestOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site == 0x82932fu)
        return Lufia2DecompRunReturn(registers, site, opcode, false, true, false);
    if (site == 0x829327u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x808878u, true);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
typedef int (*DirectSpanRunner)(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

static bool RunDirectSpan(CpuState *cpu, uint32_t *pc, uint8_t opcode, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectSpanRunner span) {
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    const uint64_t saved_coprocessor = cpu->coprocessor_master_cycles;
    const uint64_t saved_bus_master = s_interp_bus_master;
    const unsigned saved_bus_cycles = s_interp_bus_cycles;
    s_interp_bus_master = 0u;
    s_interp_bus_cycles = 0u;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    long tail_steps;
    const int cycles = span(&registers, cpu, *pc, opcode, *dynamic_epoch, *write_epoch, &tail_steps, true);
    s_interp_bus_timing_active = 0;
    if (!cycles) {
        cpu->coprocessor_master_cycles = saved_coprocessor;
        s_interp_bus_master = saved_bus_master;
        s_interp_bus_cycles = saved_bus_cycles;
        return false;
    }
    *write_epoch = g_interp_bridge_write_epoch;
    *dynamic_epoch = s_interp_dynamic_progress_epoch;
    *steps = (tail_steps < 0 ? *steps - tail_steps : tail_steps) + 1;
    sync_interp_to_cpu(&registers, cpu);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    return true;
}

static bool ResumeDirectMenuWindowString(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
static bool ResumeDirectMenuWindowRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool RunDirectMenuWindowStringSetup(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x808878u;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->ram || cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x0082932au ||
        cap - *steps < 8 || !DirectFieldBoundaryReady(cpu, entry, 17u, *steps, cap))
        return false;

    if (!RunDirectSpan(cpu, pc, 0x08u, steps,
            write_epoch, dynamic_epoch, RunMenuStringCallFrame))
        return false;
    assert(*pc == 0x80888cu);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (cap - *steps < 7L || !DirectFieldBoundaryReady(cpu, *pc, 11u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch, RunMenuStringStart))
        return false;
    assert(*pc == 0x808897u);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (cap - *steps < 9L || !DirectFieldBoundaryReady(cpu, *pc, 19u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xc2u, steps, write_epoch, dynamic_epoch, RunMenuStringStart))
        return false;
    assert(*pc == 0x8088aau);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return ResumeDirectMenuWindowString(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool RunDirectMenuWindowRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x829313u || cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag ||
        !cpu->ram || cpu->S > 0x1ffdu || cpu->ram[cpu->S + 1u] != 0x38u || cpu->ram[cpu->S + 2u] != 0x8bu ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x156au))
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } request[] = {
        {0x829313u, 0x156au, 0xadu, 3u, 4u},
        {0x829316u, 0x17u, 0xf0u, 2u, 2u},
        {0x829318u, 0x20u, 0xa9u, 2u, 2u},
        {0x82931au, 0x0564u, 0x8du, 3u, 4u},
        {0x82931du, 0x8eu, 0xa9u, 2u, 2u},
        {0x82931fu, 0x5fu, 0x85u, 2u, 3u},
        {0x829321u, 0xd4deu, 0xa0u, 3u, 3u},
        {0x829324u, 0x35e0u, 0xa2u, 3u, 3u},
        {0x82932fu, 0u, 0x60u, 1u, 6u},
    };
    for (unsigned index = 0u; index < sizeof request / sizeof request[0]; ++index) {
        const uint32_t site = request[index].site;
        const unsigned length = request[index].length;
        if (*pc == 0x82932fu && site != *pc)
            continue;
        if (*pc == 0x829327u) {
            const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x808878u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectMenuWindowRequestOpcode);
            if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
            if (drawn == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x808878u) {
                if (RunDirectMenuWindowStringSetup(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
                    ResumeDirectMenuWindowRequestReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x82932fu && site != *pc)
                    continue;
            }
#endif
            if (*pc != site)
                return false;
        }
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, request[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(request[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned cycles = request[index].cycles +
            (site == 0x829316u && cpu->_flag_Z) +
            (request[index].opcode == 0x85u && (cpu->D & 0xffu) != 0u);
        RunDirectFieldBoundary(cpu, &registers, site, request[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, RunDirectMenuWindowRequestOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectMenuCursorBlink(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x82c627u;
    if (*pc != entry || cpu->PB != 0x82u || !cpu->ram || cpu->S > 0x1ffdu ||
        cpu->ram[cpu->S + 1u] != 0x3bu || cpu->ram[cpu->S + 2u] != 0x8bu ||
        interp_owner_crossed(cpu->S + 2u) || cap - *steps < 13 ||
        !DirectFieldBoundaryReady(cpu, entry, 32u, *steps, cap))
        return false;

    if (!RunDirectSpan(cpu, pc, 0xadu, steps,
            write_epoch, dynamic_epoch, RunMenuCursorBlink))
        return false;
    assert(*pc == 0x828b3cu);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool ResumeDirectMenuSpriteFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool ResumeDirectMenuClearCarry(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

static bool RunDirectMenuRedraw(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x828b20u && *pc != 0x828b36u) ||
        cpu->PB != 0x82u || cpu->m_flag != 1u || cpu->x_flag)
        return false;
    if (*pc == 0x828b20u) {
        if (!DirectFieldBoundaryReady(cpu, *pc, 2u, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, *pc);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xb0u, 2u, &offset);
        if (!cart || cart->rom[offset + 1u] != 0x14u)
            return false;
        RunDirectFieldBoundary(cpu, &registers, *pc, 0xb0u, 2u + registers.c,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunMenuInputBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (*pc == 0x828b22u && ResumeDirectMenuClearCarry(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result))
            return true;
    }

    static const struct {
        uint32_t site;
        uint32_t target;
        uint8_t frame_size;
    } calls[] = {
        {0x828b36u, 0x829313u, 2u},
        {0x828b39u, 0x82c627u, 2u},
        {0x828b3cu, 0x868b55u, 3u},
    };
    for (unsigned i = 0; i < sizeof calls / sizeof calls[0]; ++i) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc != calls[i].site || cpu->PB != 0x82u || cpu->m_flag != 1u || cpu->x_flag)
            return false;
        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, calls[i].target,
            calls[i].frame_size, steps, step_cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunMenuInputBoundary);
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x82c627u) {
            if (RunDirectMenuCursorBlink(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x828b3cu)
                continue;
            return false;
        }
#endif
        if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x829313u) {
            if (RunDirectMenuWindowRequest(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x828b39u)
                continue;
            return false;
        }
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
        if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b55u)
            return ResumeDirectMenuSpriteFrame(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
#endif
        if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b48u)
            return RunDirectMenuWait(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
#endif
        if (flow != DIRECT_FIELD_CALL_NEXT)
            return flow == DIRECT_FIELD_CALL_FINISHED;
    }
    return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
}

static bool RunDirectMenuCursorPrefix(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } prefix[] = {
        {0x828b0cu, 0x14a9u, 0xaeu, 3u, 5u},
        {0x828b0fu, 0x0000u, 0xcau, 1u, 2u},
        {0x828b10u, 0x0000u, 0xcau, 1u, 2u},
        {0x828b11u, 0x0000u, 0xcau, 1u, 2u},
        {0x828b12u, 0x0000u, 0xcau, 1u, 2u},
        {0x828b13u, 0x0000u, 0xcau, 1u, 2u},
        {0x828b14u, 0x14c1u, 0xbdu, 3u, 4u},
        {0x828b17u, 0x0001u, 0x29u, 2u, 2u},
        {0x828b19u, 0x14c1u, 0x9du, 3u, 6u},
    };
    const uint32_t data_bank = (uint32_t)cpu->DB << 16;
    if (!Lufia2DecompIsWramByte(data_bank | 0x14aau))
        return false;
    for (unsigned index = 0u; index < sizeof prefix / sizeof prefix[0]; ++index) {
        const uint32_t site = prefix[index].site;
        const unsigned length = prefix[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, prefix[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(prefix[index].operand >> (8u * (byte - 1u))))
                return false;
        const bool indexed_read = site == 0x828b14u;
        if ((indexed_read || site == 0x828b19u) &&
            !Lufia2DecompIsWramByte((data_bank | 0x14c1u) + cpu->X))
            return false;
        const bool page_crossed = ((0x14c1u + cpu->X) >> 8) != (0x14c1u >> 8);
        const unsigned cycles = prefix[index].cycles + (indexed_read && page_crossed);
        RunDirectFieldBoundary(cpu, &registers, site, prefix[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunMenuInputBoundary);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
    return true;
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectMenuButtonsMasks(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    for (unsigned span = 0u; span < 13u; ++span) {
        const uint32_t site = *pc;
        const bool returning = site == 0x828c35u;
        if (!returning && (site < 0x828b51u || site >= 0x828c35u || (site - 0x828b51u) % 19u))
            return false;
        const uint32_t end = returning ? 0x828c43u : 0x828c35u;
        if (!DirectFieldBoundaryReady(cpu, site, end - site, *steps, step_cap) ||
            (returning && step_cap - *steps < 6))
            return false;

        Interp816 registers = DirectFieldRegisters(cpu, site);
        const uint64_t saved_coprocessor = cpu->coprocessor_master_cycles;
        const uint64_t saved_bus_master = s_interp_bus_master;
        const unsigned saved_bus_cycles = s_interp_bus_cycles;
        s_interp_bus_master = 0u;
        s_interp_bus_cycles = 0u;
        s_interp_bus_timing_active = 1;
        cpu->coprocessor_master_cycles = cpu->master_cycles;
        long tail_steps;
        const int cycles = returning
            ? RunMenuButtonBoundary(&registers, cpu, site, 0xadu, *dynamic_epoch, *write_epoch, &tail_steps, true)
            : RunMenuButtonMasks(&registers, cpu, site, 0xa9u, *dynamic_epoch, *write_epoch,
                step_cap - *steps, &tail_steps, true);
        s_interp_bus_timing_active = 0;
        if (!cycles) {
            cpu->coprocessor_master_cycles = saved_coprocessor;
            s_interp_bus_master = saved_bus_master;
            s_interp_bus_cycles = saved_bus_cycles;
            return false;
        }
        *write_epoch = g_interp_bridge_write_epoch;
        *dynamic_epoch = s_interp_dynamic_progress_epoch;
        *steps = (tail_steps < 0 ? *steps - tail_steps : tail_steps) + 1;
        sync_interp_to_cpu(&registers, cpu);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (returning)
            return RunDirectMenuRedraw(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    }
    return false;
}

#endif

static bool RunDirectMenuButtonsReset(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x828b4bu || cpu->PB != 0x82u || !cpu->m_flag ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x14acu))
        return false;
    for (unsigned byte = 0u; byte < 2u; ++byte) {
        const uint32_t site = 0x828b4bu + 3u * byte;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, 3u, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x9cu, 3u, &offset);
        if (!cart || cart->rom[offset + 1u] != 0xabu + byte || cart->rom[offset + 2u] != 0x14u)
            return false;
        RunDirectFieldBoundary(cpu, &registers, site, 0x9cu, 4u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    return RunDirectMenuButtonsMasks(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
}

static bool RunDirectMenuInputResume(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x828b40u && *pc != 0x828b0cu && *pc != 0x828b1cu && *pc != 0x828b20u) ||
        cpu != &g_cpu || !g_snes || !cpu->ram || g_snes->ram != cpu->ram ||
        cpu->PB != 0x82u || cpu->m_flag != 1u || cpu->x_flag || cpu->emulation ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        s_interp_bounce_owner_depth || s_lle_unwind_active || !s_lle_master_deadline ||
        itrace_enabled() || s_interp_pctrace || g_interp_bridge_pc_hook ||
        Lufia2NativeObserversActive())
        return false;

    if (*pc == 0x828b40u) {
        if (!DirectFieldBoundaryReady(cpu, *pc, 2u, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, *pc);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x80u, 2u, &offset);
        if (!cart || cart->rom[offset + 1u] != 0xcau)
            return false;
        RunDirectFieldBoundary(cpu, &registers, *pc, 0x80u, 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunMenuInputBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }

    if (*pc == 0x828b0cu) {
        if (!Lufia2DecompFrameRangeAllows(*pc, 0x828b1cu, Lufia2DecompCursorPollHookOwned) ||
            (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                 Lufia2DecompCursorPollHookOwned) &&
             !RunDirectMenuCursorPrefix(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch)))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    if (*pc == 0x828b20u)
        return RunDirectMenuRedraw(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
    if (*pc != 0x828b1cu)
        return false;

    const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x828b4bu,
        3u, steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunMenuInputBoundary);
    if (flow == DIRECT_FIELD_CALL_FINISHED ||
        FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x828b4bu)
        return RunDirectMenuButtonsReset(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    return flow == DIRECT_FIELD_CALL_NEXT &&
        RunDirectMenuRedraw(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}
#endif

static void RunDirectWaitRegisterRestore(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    static const uint8_t menu_pulls[] = {0x28u, 0x68u};
    static const uint8_t sprite_pulls[] = {0x28u, 0xfau, 0x7au};
    static const uint8_t world_pulls[] = {0x68u};
    const uint32_t entry = *pc;
    const bool sprite = entry == 0x868b6fu;
    const bool world = entry == 0x869756u;
    if ((!sprite && !world && entry != 0x868b52u && entry != 0x8293ccu && entry != 0x8293cdu) ||
        cpu->S > (sprite ? 0x1ff7u : 0x1ffau))
        return;
    const uint8_t *pulls = menu_pulls;
    unsigned count = sizeof menu_pulls;
    if (sprite) {
        pulls = sprite_pulls;
        count = sizeof sprite_pulls;
    } else if (world) {
        pulls = world_pulls;
        count = sizeof world_pulls;
    } else if (entry == 0x8293cdu) {
        ++pulls;
        --count;
    }
    for (unsigned index = 0; index < count; ++index) {
        const uint32_t site = entry + index;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, step_cap))
            return;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        const uint8_t opcode = pulls[index];
        const bool wide = opcode == 0x68u ? !registers.mf : opcode != 0x28u && !registers.xf;
        unsigned offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, site, opcode, 1u, &offset))
            return;
        RunDirectFieldBoundary(cpu, &registers, site, opcode, 4u + wide,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
}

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
    if ((*pc != 0x868b6fu && *pc != 0x868b72u) ||
        g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;

    if (*pc == 0x868b6fu) {
        if (!Lufia2DecompFrameRangeAllows(*pc, 0x868b72u, Lufia2DecompFrameRestoreHookOwned))
            return false;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompFrameRestoreHookOwned))
            RunDirectWaitRegisterRestore(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    if (*pc != 0x868b72u || cpu->S > 0x1ffcu ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, step_cap))
        return false;

    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &rom_offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
    if (*pc == 0x828b06u) {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if (cpu->DB == 0x83u &&
            ResumeDirectVerticalMenuSlide(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x828b06u)
            return false;
#endif
        return ResumeDirectHorizontalMenuSlide(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    }
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
    if (*pc == 0x82934cu)
        return ResumeDirectMenuFrameCountdown(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    return RunDirectMenuInputResume(cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
static int RunDirectWorldFrameSpriteCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCall(registers, site, opcode, 0x8699bfu, false);
}

static bool RunDirectWorldWaitLoop(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x86929fu;
    if (*pc != site || cpu->PB != 0x86u ||
        !DirectFieldBoundaryReady(cpu, site, 2u, *steps, step_cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x80u, 2u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0xbbu)
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0x80u, 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    if (*pc == 0x86925cu &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFrameDecisionHookOwned)) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc != 0x869264u ||
            !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFrameDecisionHookOwned))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
    if ((*pc == 0x86925cu || *pc == 0x869276u || *pc == 0x86927fu) &&
        s_interp_bridge_depth == 1 && s_lle_sched_depth == 1 &&
        !s_interp_bounce_owner_depth && !s_lle_unwind_active &&
        !s_interp_bus_timing_active && *steps >= 0 && step_cap - *steps >= 32) {
        Interp816 owner_registers = DirectFieldRegisters(cpu, *pc);
        return RunNativeWorldFrameOwner(cpu, &owner_registers, pc, steps,
            false, true, result) == WORLD_FRAME_OWNER_FINISHED;
    }
#endif
    return false;
}
#endif

static int RunDirectCaveFrameReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, true, true);
}

static bool RunDirectBattleSwirlFramePrefix(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x848c65u || cpu->PB != 0x84u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } setup[] = {
        {0x848c65u, 0x0020u, 0xc2u, 2u, 3u},
        {0x848c67u, 0u, 0xa5u, 2u, 4u},
        {0x848c69u, 0u, 0x1au, 1u, 2u},
        {0x848c6au, 0u, 0x1au, 1u, 2u},
        {0x848c6bu, 0x00ffu, 0x29u, 3u, 3u},
        {0x848c6eu, 0u, 0x85u, 2u, 4u},
        {0x848c70u, 0u, 0x18u, 1u, 2u},
        {0x848c71u, 0x0050u, 0x69u, 3u, 3u},
        {0x848c74u, 0x00ffu, 0x29u, 3u, 3u},
        {0x848c77u, 0u, 0xaau, 1u, 2u},
        {0x848c78u, 4u, 0xa5u, 2u, 4u},
        {0x848c7au, 0u, 0x18u, 1u, 2u},
        {0x848c7bu, 8u, 0x69u, 3u, 3u},
        {0x848c7eu, 0x00ffu, 0x29u, 3u, 3u},
        {0x848c81u, 4u, 0x85u, 2u, 4u},
        {0x848c83u, 0x0020u, 0xe2u, 2u, 3u},
        {0x848c85u, 0x211bu, 0x8fu, 4u, 5u},
        {0x848c89u, 0u, 0xebu, 1u, 3u},
        {0x848c8au, 0x211bu, 0x8fu, 4u, 5u},
        {0x848c8eu, 0u, 0xa0u, 3u, 3u},
    };
    for (unsigned index = 0u; index < sizeof setup / sizeof setup[0]; ++index) {
        const uint32_t site = setup[index].site;
        const unsigned length = setup[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = setup[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(setup[index].operand >> (8u * (byte - 1u))))
                return false;
        RunDirectFieldBoundary(cpu, &registers, site, opcode, setup[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    const uint32_t row_entry = 0x848c91u;
    while (*pc == row_entry &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSwirlRimHookOwned)) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != row_entry || !DirectFieldBoundaryReady(cpu, row_entry, 4u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, row_entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, row_entry, 0xbfu, 4u, &offset);
    if (!cart || memcmp(cart->rom + offset + 1u, "\xed\x84\x80", 3u))
        return false;
    RunDirectFieldBoundary(cpu, &registers, row_entry, 0xbfu, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectCaveFrameTail(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x848d42u;
    if (*pc != entry || cpu->PB != 0x84u || cpu->DB != 0x7eu || cpu->D ||
        !cpu->m_flag || cpu->x_flag ||
        g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;
    static const uint8_t signature[] = {
        0xa5u, 0x00u, 0xc9u, 0x40u, 0xf0u, 0x03u, 0x82u, 0x1au, 0xffu, 0xabu, 0x6bu,
    };
    static const struct {
        uint8_t offset;
        uint8_t length;
        uint8_t cycles;
    } tail[] = {
        {0u, 2u, 3u}, {2u, 2u, 2u}, {4u, 2u, 2u},
        {6u, 3u, 4u}, {9u, 1u, 4u}, {10u, 1u, 6u},
    };
    const Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry,
        signature[0], sizeof signature, &rom_offset);
    if (!cart || memcmp(cart->rom + rom_offset, signature, sizeof signature))
        return false;

    for (unsigned index = 0; index < sizeof tail / sizeof tail[0]; ++index) {
        const uint32_t site = entry + tail[index].offset;
        if (site == 0x848d48u && *pc == 0x848d4bu)
            continue;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, tail[index].length, *steps, step_cap))
            return false;
        const uint8_t opcode = signature[tail[index].offset];
        const bool returning = opcode == 0x6bu;
        if (returning && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u)))
            return false;
        if (opcode == 0xabu && cpu->S > 0x1ffeu)
            return false;
        Interp816 boundary = DirectFieldRegisters(cpu, site);
        const unsigned cycles = tail[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &boundary, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, returning ?
                RunDirectCaveFrameReturn : Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)boundary.k << 16) | boundary.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc == 0x848c65u)
            return RunDirectBattleSwirlFramePrefix(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
    }
    return false;
}

bool Lufia2DecompMenuFadeHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static int RunDirectMenuDisplayFadeBoundary(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (opcode == 0x22u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x868b55u, true);
    return Lufia2DecompRunReturn(registers, site, opcode, true, registers->mf, registers->xf);
}

static bool ResumeDirectMenuDisplayFade(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc == 0x868b3du ? 0x868b41u : *pc;
    if (*pc != 0x868b3du &&
        ((entry != 0x868b2bu && entry != 0x868b41u) ||
         !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompMenuFadeHookOwned)))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == entry - 4u) {
        const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x868b55u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectMenuDisplayFadeBoundary);
        if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if (frame == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b48u)
            return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if (frame == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b55u)
            return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
        return false;
    }
    const uint32_t site = entry + 6u;
    if (*pc != site || cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u) ||
        !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectMenuDisplayFadeBoundary);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectMenuCounterCaller(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static int RunDirectSelectCallerOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    (void)site;
    return Lufia2RunCompiledInstruction(registers, opcode);
}

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeDirectSelectFieldReload(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ResumeDirectSelectCaller(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    if (*pc == 0x868296u)
        return ResumeDirectSelectFieldReload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
    const bool fade_parent = *pc == 0x8681e1u && stack == 0x1febu &&
        cpu->ram[stack + 1u] == 0x87u && cpu->ram[stack + 2u] == 0x2du;
    const bool choice_parent = (*pc == 0x868201u || *pc == 0x868214u) && stack == 0x1fe9u &&
        cpu->ram[stack + 1u] == 0xe9u && cpu->ram[stack + 2u] == 0x81u;
    if ((!fade_parent && !choice_parent) || cpu->PB != 0x86u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (((site < 0x8681e1u || site > 0x868214u) &&
             (site < 0x868289u || site > 0x868296u)) || cpu->S != stack)
            return false;
        uint32_t target = 0u;
        uint8_t width = 2u;
        switch (site) {
        case 0x8681e7u: target = 0x8681fbu; break;
        case 0x86820eu: target = 0x86835bu; break;
        case 0x868211u: target = 0x8682c8u; break;
        case 0x86828bu: target = 0x8096ccu; width = 3u; break;
        case 0x86828fu: target = 0x809692u; width = 3u; break;
        case 0x868293u: target = 0x86830fu; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, width,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b4eu)
                return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = 0x86u;
            continue;
        }
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x40u || opcode == 0x60u ||
            opcode == 0x6bu || opcode == 0xfcu)
            return false;
        RunDirectFieldBoundary(cpu, &registers, site, opcode, 0u,
            steps, write_epoch, dynamic_epoch, RunDirectSelectCallerOpcode);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    return true;
}

static bool ResumeDirectSelectPoll(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool fade = *pc == 0x868333u;
    const bool input = *pc == 0x868352u;
    const uint16_t stack = cpu->S;
    if (!cpu->ram || cpu->DB != 0x7eu || cpu->PB != 0x86u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D ||
        (fade ? (stack != 0x1fe9u || cpu->ram[stack + 1u] != 0xe0u ||
                     cpu->ram[stack + 2u] != 0x81u) &&
                (stack != 0x1fe7u || cpu->ram[stack + 1u] != 0x95u ||
                     cpu->ram[stack + 2u] != 0x82u) : input ? stack != 0x1fe5u :
            (*pc != 0x8682fcu || stack != 0x1fe7u ||
                cpu->ram[stack + 1u] != 0x13u || cpu->ram[stack + 2u] != 0x82u)))
        return false;

    const uint32_t begin = fade ? 0x868317u : input ? 0x868339u : 0x8682c8u;
    const uint32_t end = fade ? 0x868338u : input ? 0x86835au : 0x868304u;
    while (*pc >= begin && *pc <= end) {
        const uint32_t site = *pc;
        if (cpu->PB != 0x86u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
            cpu->S < stack - 2u || cpu->S > stack + 2u)
            return false;
        if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompSelectResumeHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }

        uint32_t target = 0u;
        uint8_t call_frame = 2u;
        switch (site) {
        case 0x8682ceu: case 0x86833au: target = 0x828b4bu; call_frame = 3u; break;
        case 0x8682e0u: case 0x86831au: target = 0x868637u; break;
        case 0x8682e5u: case 0x868317u: case 0x86834cu: target = 0x8686edu; break;
        case 0x8682e8u: case 0x86831fu: target = 0x86838cu; break;
        case 0x8682ebu: case 0x868322u: target = 0x868996u; break;
        case 0x8682eeu: case 0x868325u: target = 0x868bcfu; call_frame = 3u; break;
        case 0x8682f2u: case 0x868329u: target = 0x8688beu; break;
        case 0x8682f9u: case 0x868330u: case 0x86834fu: target = 0x868b48u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, call_frame,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunSelectTransitionBoundary);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && target == 0x868b48u &&
                *pc >= 0x868b48u && *pc <= 0x868b4eu)
                return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = (uint8_t)(*pc >> 16);
            continue;
        }

        if (!DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap,
                Lufia2DecompSelectResumeHookOwned))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x6bu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))))
            return false;
        RunDirectFieldBoundary(cpu, &registers, site, opcode, 0u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunSelectTransitionBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return ResumeDirectSelectCaller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool RunDirectFrameWaitReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = *pc;
    if (g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;

    uint32_t return_site = site;
    switch (site) {
    case 0x8293ccu: case 0x8293cdu: return_site = 0x8293ceu; break;
    case 0x868b52u: return_site = 0x868b54u; break;
    case 0x869756u: return_site = 0x869757u; break;
    case 0x839012u:
        if (cpu != &g_cpu || !cpu->ram || !g_snes || g_snes->ram != cpu->ram ||
            cpu->PB != 0x83u || s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
            s_interp_bounce_owner_depth || cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))
            return false;
        break;
    case 0x8293ceu: case 0x848d53u: case 0x868b54u: case 0x869757u: break;
    default: return false;
    }
    if (*pc != return_site) {
        if (!Lufia2DecompFrameRangeAllows(site, return_site, Lufia2DecompFrameRestoreHookOwned))
            return false;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompFrameRestoreHookOwned))
            RunDirectWaitRegisterRestore(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    if (*pc != return_site || cpu->S > 0x1ffdu ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, step_cap))
        return false;

    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &rom_offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameWaitBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if (return_site == 0x868b54u &&
        (*pc == 0x868333u || *pc == 0x868352u || *pc == 0x8682fcu))
        return ResumeDirectSelectPoll(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#endif
    if (return_site == 0x8293ceu)
        return ResumeDirectMenuCounterCaller(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x848d42u)
        return RunDirectCaveFrameTail(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
    if (*pc == 0x86929fu) {
        if (RunDirectWorldWaitLoop(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x869282u || cpu->PB != 0x86u || cpu->DB != 0x86u ||
            !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
            return false;
        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x86e11fu, 2u,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (flow == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (flow != DIRECT_FIELD_CALL_NEXT || *pc != 0x869285u || !cpu->m_flag || cpu->x_flag)
            return false;
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
        if (s_interp_bridge_depth == 1 && s_lle_sched_depth == 1 &&
            !s_interp_bounce_owner_depth && !s_lle_unwind_active &&
            !s_interp_bus_timing_active && *steps >= 0 && step_cap - *steps >= 32) {
            Interp816 registers = DirectFieldRegisters(cpu, *pc);
            const WorldFrameOwnerFlow owner = RunNativeWorldFrameOwner(cpu, &registers,
                pc, steps, false, true, result);
            if (owner != WORLD_FRAME_OWNER_DECLINED) {
                return owner == WORLD_FRAME_OWNER_FINISHED ||
                    FinishDirectWait(cpu, *pc, *steps, step_cap, result);
            }
        }
#endif
        const DirectFieldCallFlow sprites = RunDirectFieldCall(cpu, pc, 0x8699bfu, 2u,
            steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectWorldFrameSpriteCall);
        return sprites == DIRECT_FIELD_CALL_FINISHED ||
            FinishDirectWait(cpu, *pc, *steps, step_cap, result);
    }
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
    return RunDirectSpriteWaitReturn(cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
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

static bool RunDirectBattleEffectSlotCursor(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const bool actor = entry == 0x818b1bu;
    const uint8_t signature[] = {
        0xc2u, 0x20u, 0x98u, 0x18u, 0x69u, actor ? 0x2du : 0x2cu, 0u, 0xa8u, 0xe2u, 0x20u,
    };
    static const unsigned lengths[] = {2u, 1u, 1u, 3u, 1u, 2u};
    if ((!actor && entry != 0x818aaau) || cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || g_interp_bridge_pc_hook)
        return false;
    const long step_cap = interp_step_cap();
    if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc != entry || !cpu->m_flag || cpu->x_flag ||
            cpu->DB != 0x7eu || cpu->D || cpu->_flag_D)
            return false;
    }

    unsigned offset;
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned i = 0u; i < sizeof lengths / sizeof lengths[0]; ++i) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[i];
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        if (registers.e || registers.xf || (i != 0u && registers.mf) ||
            registers.waiting || registers.stopped || registers.nmiWanted || registers.irqWanted)
            return false;
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], length == 1u ? 2u : 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunEffectSlotCursorOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        position += length;
    }
    if (*pc == entry + 10u &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
        return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
    }
    return false;
}

static bool RunDirectBattleEffectSlotHead(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const bool actor = entry == 0x818ac1u;
    if ((!actor && entry != 0x818a7eu) || !cpu->m_flag || cpu->x_flag || cpu->Y < 0x100u ||
        !DirectFieldBoundaryReady(cpu, *pc, 3u, *steps, step_cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xb9u, 3u, &offset);
    if (!cart || cart->rom[offset + 1u] || cart->rom[offset + 2u])
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0xb9u, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;

    if (*pc != (actor ? 0x818ac4u : 0x818a81u) || !DirectFieldBoundaryReady(cpu, *pc, 2u, *steps, step_cap))
        return false;
    registers = DirectFieldRegisters(cpu, *pc);
    cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xf0u, 2u, &offset);
    if (!cart || cart->rom[offset + 1u] != (actor ? 0x55u : 0x27u))
        return false;
    const unsigned cycles = 2u + cpu->_flag_Z;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0xf0u, cycles,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
}
static bool RunDirectBattleEffectSlotCounter(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const bool actor = entry == 0x818b25u;
    const uint32_t counter_site = actor ? 0x818b25u : 0x818ab4u;
    if ((entry != counter_site && entry != 0x818ab9u) || cpu->PB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D)
        return false;
    if (entry == counter_site &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
        return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
    }

    const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } counter[] = {
        {counter_site, 0x15ebu, 0xceu, 3u, 6u},
        {actor ? 0x818b28u : 0x818ab7u, actor ? 0x97u : 0xc5u, 0xd0u, 2u, 2u},
        {0x818ab9u, 0x0040u, 0xa9u, 2u, 2u},
        {0x818abbu, 0x15ebu, 0x8du, 3u, 4u},
        {0x818abeu, 0x54b7u, 0xa0u, 3u, 3u},
    };
    const unsigned count = actor ? 2u : sizeof counter / sizeof counter[0];
    for (unsigned index = entry == counter_site ? 0u : 2u; index < count; ++index) {
        const uint32_t site = counter[index].site;
        const unsigned length = counter[index].length;
        if (*pc != site)
            return false;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        if (site == 0x818ab9u &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, BattleEffectReturnHookOwned)) {
            return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
        }
#endif
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, counter[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(counter[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned cycles = counter[index].cycles + (counter[index].opcode == 0xd0u && !cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, counter[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return false;
}

static bool RunDirectBattleActiveSlotTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const bool actor_slot = entry == 0x818ac6u;
    if ((!actor_slot && entry != 0x818a83u) || cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D ||
        !cpu->m_flag || cpu->x_flag || cpu->Y < 0x100u || cpu->Y == 0xffffu)
        return false;
    const uint32_t branch_site = actor_slot ? entry + 7u : 0x818a8au;
    const uint8_t signature[] = {0xb9u, 1u, 0u, 0x3au, 0x99u, 1u, 0u, 0xd0u, actor_slot ? 0x4cu : 0x1eu};
    static const unsigned lengths[] = {3u, 1u, 3u, 2u};
    static const unsigned cycles[] = {5u, 2u, 5u, 2u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;

    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[index];
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        const unsigned instruction_cycles = cycles[index] + (site == branch_site && !cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], instruction_cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        position += length;
    }
    return false;
}

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN)
static int RunDirectBattleDecelerationVectorCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCall(registers, site, opcode, 0x85dd63u, true);
}

static bool RunDirectBattleEffectCommandTail(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    for (unsigned span = 0u; span < 2u; ++span) {
        const uint32_t site = *pc;
        const bool returning = site == 0x819552u || site == 0x819566u ||
            site == 0x81957au || site == 0x81958eu;
        const bool displacement = site == 0x81a6c6u;
        const unsigned length = returning ? 1u : displacement ? 15u : 20u;
        if ((!returning && !displacement && site != 0x81953fu &&
             site != 0x819553u && site != 0x819567u && site != 0x81957bu) ||
            cpu->PB != 0x81u || (!returning && step_cap - *steps < (displacement ? 8 : 10)) ||
            !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;

        Interp816 registers = DirectFieldRegisters(cpu, site);
        const uint64_t saved_coprocessor = cpu->coprocessor_master_cycles;
        const uint64_t saved_bus_master = s_interp_bus_master;
        const unsigned saved_bus_cycles = s_interp_bus_cycles;
        s_interp_bus_master = 0u;
        s_interp_bus_cycles = 0u;
        s_interp_bus_timing_active = 1;
        cpu->coprocessor_master_cycles = cpu->master_cycles;
        long tail_steps;
        int cycles;
        if (returning)
            cycles = RunBattleEffectDispatchReturn(&registers, cpu, site, 0x60u,
                *dynamic_epoch, *write_epoch, &tail_steps, true);
        else if (displacement)
            cycles = RunBattleEffectDisplacementSetup(&registers, cpu, site, 0xa9u,
                *dynamic_epoch, *write_epoch, &tail_steps, true);
        else
            cycles = RunBattleEffectRepeat(&registers, cpu, site, 0xa9u,
                *dynamic_epoch, *write_epoch, &tail_steps, true);
        s_interp_bus_timing_active = 0;
        if (!cycles) {
            cpu->coprocessor_master_cycles = saved_coprocessor;
            s_interp_bus_master = saved_bus_master;
            s_interp_bus_cycles = saved_bus_cycles;
            return false;
        }
        *write_epoch = g_interp_bridge_write_epoch;
        *dynamic_epoch = s_interp_dynamic_progress_epoch;
        *steps = (tail_steps < 0 ? *steps - tail_steps : tail_steps) + 1;
        sync_interp_to_cpu(&registers, cpu);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (displacement && *pc == 0x81a6d5u) {
            const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x85dd63u, 3u,
                steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectBattleDecelerationVectorCall);
            return flow == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, step_cap, result);
        }
        if (returning || displacement)
            return false;
    }
    return false;
}

#endif

#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
static int RunDirectBattleSlotStartOpcode(Interp816 *, uint32_t, uint8_t);
static bool RunDirectBattleMovingSlotStart(CpuState *, uint32_t *, long *,
    long, uint64_t *, uint64_t *, int *);

static bool RunDirectActorSlotMotion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x818acfu || cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag || cpu->Y < 0x54b7u ||
        (cpu->Y - 0x54b7u) % 0x2du || (cpu->Y - 0x54b7u) / 0x2du >= 64u ||
        !cpu->ram)
        return false;
    if (!(cpu->ram[cpu->Y + 0x25u] & 0x80u))
        return RunDirectBattleMovingSlotStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    static const struct {
        uint32_t site;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } motion[] = {
        {0x818acfu, 0x00000000u, 0x8bu, 1u, 3u},
        {0x818ad0u, 0x00000025u, 0xb9u, 3u, 5u},
        {0x818ad3u, 0x0000002bu, 0x30u, 2u, 2u},
        {0x818b00u, 0x00000003u, 0xbeu, 3u, 6u},
        {0x818b03u, 0x000000c3u, 0x86u, 2u, 4u},
        {0x818b05u, 0x00008b19u, 0xf4u, 3u, 5u},
    };
    for (unsigned index = 0u; index < sizeof motion / sizeof motion[0]; ++index) {
        const uint32_t site = motion[index].site;
        const unsigned length = motion[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, motion[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(motion[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned cycles = motion[index].cycles + (site == 0x818ad3u && cpu->_flag_N);
        RunDirectFieldBoundary(cpu, &registers, site, motion[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, RunDirectBattleSlotStartOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

static bool RunDirectBattleEffectSlots(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long step_cap = interp_step_cap();
    for (unsigned slot = 0u; slot < 30u; ++slot) {
        const uint64_t prior_clock = cpu->master_cycles;
        if (*pc == 0x818ac6u &&
            RunDirectBattleActiveSlotTimer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
        if (*pc == 0x818acfu &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompEffectBeginSlotHookOwned)) {
            return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
        }
        if (*pc == 0x818acfu)
            return RunDirectActorSlotMotion(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#endif
        if ((*pc == 0x818aaau || *pc == 0x818b1bu) &&
            RunDirectBattleEffectSlotCursor(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818a7eu || *pc == 0x818ac1u) {
            const uint32_t entry = *pc;
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                    return true;
            }
            if (*pc == entry) {
                if (RunDirectBattleEffectSlotHead(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                    return true;
            }
        }
        if (*pc == 0x818a83u &&
            RunDirectBattleActiveSlotTimer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if ((*pc == 0x818ab4u || *pc == 0x818ab9u || *pc == 0x818b25u) &&
            RunDirectBattleEffectSlotCounter(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if ((*pc != 0x818aaau && *pc != 0x818a7eu && *pc != 0x818ab4u && *pc != 0x818ab9u && *pc != 0x818ac1u && *pc != 0x818ac6u && *pc != 0x818acfu && *pc != 0x818b1bu && *pc != 0x818b25u) ||
            cpu->master_cycles == prior_clock)
            break;
    }
    return false;
}

#endif

static DirectFieldCallFlow RunDirectBattleInputFilter(CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const struct {
        uint32_t pc;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
        bool accumulator_8_bit;
    } body[] = {
        {0x85ec9au, 0x057cu, 0xadu, 3u, 4u, true},
        {0x85ec9du, 0x002fu, 0xf0u, 2u, 2u, true},
        {0x85ec9fu, 0x0047u, 0xa5u, 2u, 3u, true},
        {0x85eca1u, 0x004bu, 0x25u, 2u, 3u, true},
        {0x85eca3u, 0x0010u, 0x29u, 2u, 2u, true},
        {0x85eca5u, 0x0027u, 0xf0u, 2u, 2u, true},
        {0x85ecceu, 0x0020u, 0xc2u, 2u, 3u, true},
        {0x85ecd0u, 0x0046u, 0xa5u, 2u, 4u, false},
        {0x85ecd2u, 0x004au, 0x25u, 2u, 4u, false},
        {0x85ecd4u, 0x004au, 0x14u, 2u, 7u, false},
        {0x85ecd6u, 0x00ddu, 0x85u, 2u, 4u, false},
        {0x85ecd8u, 0x0020u, 0xe2u, 2u, 3u, false},
    };
    for (unsigned retired = 0; *pc != 0x85ecdau && retired < sizeof body / sizeof body[0]; ++retired) {
        unsigned index = 0;
        while (index < sizeof body / sizeof body[0] && body[index].pc != *pc)
            ++index;
        if (index == sizeof body / sizeof body[0])
            return DIRECT_FIELD_CALL_HANDOFF;
        const uint32_t site = body[index].pc;
        const uint8_t opcode = body[index].opcode;
        const unsigned length = body[index].length;
        if (cpu->m_flag != body[index].accumulator_8_bit ||
            !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return DIRECT_FIELD_CALL_HANDOFF;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return DIRECT_FIELD_CALL_HANDOFF;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(body[index].operand >> (8u * (byte - 1u))))
                return DIRECT_FIELD_CALL_HANDOFF;
        const unsigned cycles = body[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return DIRECT_FIELD_CALL_FINISHED;
    }
    return *pc == 0x85ecdau ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
static bool RunDirectEffectCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = *pc;
    if ((site != 0x818aa4u && site != 0x818b15u) || cpu->PB != 0x81u || g_interp_bridge_pc_hook ||
        !DirectFieldBoundaryReady(cpu, site, 3u, *steps, step_cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    if (!registers.mf || registers.xf || registers.x > 0x1feu || (registers.x & 1u) ||
        registers.waiting || registers.stopped || registers.nmiWanted || registers.irqWanted)
        return false;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xfcu, 3u, &offset);
    if (!cart || cart->dsp1 || cart->sdd1 ||
        cart->rom[offset + 1u] != 0x5cu || cart->rom[offset + 2u] != 0x8cu)
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0xfcu, 8u, steps,
        write_epoch, dynamic_epoch, Lufia2DecompRunEffectCommandStep);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
static bool ResumeDirectBattleEffectDispatch(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

static bool BattleSlotCommandCallerMatches(const CpuState *cpu, uint32_t pc) {
    if ((pc != 0x818a95u && pc != 0x818b08u) || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !cpu->ram || cpu->S < 0x1f03u || cpu->S > 0x1ffcu)
        return false;
    const uint16_t caller = cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8;
    return caller == (pc == 0x818b08u ? 0x8b19u : 0x8aa8u);
}

static bool ResumeDirectBattleSlotCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompEffectDispatchHookOwned)) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    } else if (ResumeDirectBattleEffectDispatch(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result)) {
        return true;
    }
    return (*pc == 0x818aa4u || *pc == 0x818b15u) &&
        RunDirectEffectCommand(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
static int RunDirectBattleSlotStartOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return opcode == 0xf4u ? Lufia2DecompRunStackOpcode(registers, site, opcode)
        : Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static bool RunDirectBattleSlotStart(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x818a8cu;
    const long step_cap = interp_step_cap();
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D ||
        !cpu->m_flag || cpu->x_flag || cpu->Y < 0x100u || cpu->Y > 0xfffbu ||
        cpu->S < 0x1f06u)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectBeginSlotHookOwned)) {
        static const uint8_t signature[] = {0x8bu, 0xbeu, 3u, 0u, 0x86u, 0xc3u, 0xf4u, 0xa8u, 0x8au};
        static const unsigned lengths[] = {1u, 3u, 2u, 3u};
        static const unsigned cycles[] = {3u, 6u, 4u, 5u};
        Interp816 registers = DirectFieldRegisters(cpu, entry);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
        if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
            return false;
        unsigned position = 0u;
        for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
            const uint32_t site = entry + position;
            const unsigned length = lengths[index];
            if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
                return false;
            registers = DirectFieldRegisters(cpu, site);
            RunDirectFieldBoundary(cpu, &registers, site, signature[position], cycles[index],
                steps, write_epoch, dynamic_epoch, RunDirectBattleSlotStartOpcode);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
            if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                return true;
            position += length;
        }
    }
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    if (BattleSlotCommandCallerMatches(cpu, *pc))
        return ResumeDirectBattleSlotCommand(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
    if (*pc == 0x818a95u &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectDispatchHookOwned)) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
        return RunDirectEffectCommand(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#endif
    }
#endif
    return false;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
static bool ResumeDirectBattleEffectDispatch(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool actor = *pc == 0x818b08u;
    if ((!actor && *pc != 0x818a95u) || cpu->D || cpu->_flag_D || !cpu->ram)
        return false;
    static const struct EffectDispatchOpcode {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } script_dispatch[] = {
        {0x818a95u, 0x00c3u, 0xa7u, 2u, 6u},
        {0x818a97u, 0x0020u, 0xc2u, 2u, 3u},
        {0x818a99u, 0x00ffu, 0x29u, 3u, 3u},
        {0x818a9cu, 0x0000u, 0x0au, 1u, 2u},
        {0x818a9du, 0x0000u, 0xaau, 1u, 2u},
        {0x818a9eu, 0x00c3u, 0xe6u, 2u, 7u},
        {0x818aa0u, 0x0020u, 0xe2u, 2u, 3u},
        {0x818aa2u, 0x0000u, 0x4bu, 1u, 3u},
        {0x818aa3u, 0x0000u, 0xabu, 1u, 4u},
    };
    static const struct EffectDispatchOpcode actor_dispatch[] = {
        {0x818b08u, 0x0000u, 0x7bu, 1u, 2u},
        {0x818b09u, 0x00c3u, 0xa7u, 2u, 6u},
        {0x818b0bu, 0x0020u, 0xc2u, 2u, 3u},
        {0x818b0du, 0x0000u, 0x0au, 1u, 2u},
        {0x818b0eu, 0x0000u, 0xaau, 1u, 2u},
        {0x818b0fu, 0x00c3u, 0xe6u, 2u, 7u},
        {0x818b11u, 0x0020u, 0xe2u, 2u, 3u},
        {0x818b13u, 0x0000u, 0x4bu, 1u, 3u},
        {0x818b14u, 0x0000u, 0xabu, 1u, 4u},
    };
    const struct EffectDispatchOpcode *dispatch = actor ? actor_dispatch : script_dispatch;
    const unsigned count = actor ? sizeof actor_dispatch / sizeof actor_dispatch[0]
                                 : sizeof script_dispatch / sizeof script_dispatch[0];
    for (unsigned index = 0u; index < count; ++index) {
        const uint32_t site = dispatch[index].site;
        const unsigned length = dispatch[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, dispatch[index].opcode, length, &offset);
        if (!cart)
            return false;
        if (site == 0x818a95u || site == 0x818b09u) {
            const uint32_t address = (uint32_t)cpu->ram[0xc5u] << 16 |
                (uint16_t)cpu->ram[0xc4u] << 8 | cpu->ram[0xc3u];
            if (!Lufia2DecompIsLoRomDataByte(cart, address))
                return false;
        }
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(dispatch[index].operand >> (8u * (byte - 1u))))
                return false;
        RunDirectFieldBoundary(cpu, &registers, site, dispatch[index].opcode, dispatch[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
static int RunDirectBattleSpriteRebuildCall(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, pc, opcode, 0x858a2fu, true, true, false);
}

static int RunDirectBattleSpriteModeReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, true, false);
}

static bool ResumeDirectBattleSpriteMode(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x858a2fu;
    if (*pc != entry || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || !cpu->ram ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x819e05u)
        return false;
    static const uint8_t signature[] = {0xadu, 0xabu, 0x15u, 0x3au, 0xf0u, 0x37u, 0x3au, 0xf0u, 0x66u, 0x6bu};
    static const uint8_t lengths[] = {3u, 1u, 2u, 1u, 2u, 1u};
    static const uint8_t cycles[] = {4u, 2u, 2u, 2u, 2u, 6u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        if (opcode == 0x6bu && interp_owner_crossed(cpu->S + 3u))
            return false;
        const unsigned clocks = cycles[index] + (opcode == 0xf0u && cpu->_flag_Z);
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, clocks, steps, write_epoch, dynamic_epoch,
            opcode == 0x6bu ? RunDirectBattleSpriteModeReturn : Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}

static int RunDirectBattleSpriteRecordsCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x858b4bu, true, true, false);
}

static int RunDirectBattleSpriteRecordDrawOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCall(registers, site, opcode, 0x81bd47u, true);
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectBattleSpriteTileLoop(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const struct {
        uint16_t address;
        uint8_t opcode;
        uint8_t length;
        uint8_t min_steps;
        DirectSpanRunner run;
    } tiles[] = {
        {0xbd74u, 0xa5u, 32u, 16u, RunBattleSpriteTileRecord},
        {0xbd94u, 0xe6u, 31u, 16u, RunBattleSpriteTileAdvance},
        {0xbdb3u, 0xa5u, 15u, 8u, RunBattleSpriteTileFinish},
        {0xbd70u, 0xa5u, 4u, 2u, RunBattleSpriteTileSetup},
        {0xbdc2u, 0x86u, 6u, 4u, RunBattleSpriteTileFinish},
        {0xbd4au, 0x6bu, 1u, 1u, RunBattleSpriteTileFar},
    };
    for (;;) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t site = *pc;
        if (cpu->PB != 0x81u || site >> 16 != 0x81u ||
            ((site == 0x81bdc2u || site == 0x81bd4au) && interp_owner_crossed(cpu->S + 3u)))
            return false;
        unsigned index = 0u;
        while (index < sizeof tiles / sizeof tiles[0] && (uint16_t)site != tiles[index].address)
            ++index;
        if (index == sizeof tiles / sizeof tiles[0] || cap - *steps < tiles[index].min_steps ||
            !DirectFieldBoundaryReady(cpu, site, tiles[index].length, *steps, cap) ||
            !RunDirectSpan(cpu, pc, tiles[index].opcode, steps,
                write_epoch, dynamic_epoch, tiles[index].run))
            return false;
    }
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectBattleSpriteTileDraw(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81bd47u || cpu->PB != 0x81u || cpu->DB ||
        !DirectFieldBoundaryReady(cpu, *pc, 3u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x20u, steps, write_epoch, dynamic_epoch, RunBattleSpriteTileFar))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x81bd4bu || cap - *steps < 25 || !DirectFieldBoundaryReady(cpu, *pc, 41u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch, RunBattleSpriteTileSetup))
        return false;
    return RunDirectBattleSpriteTileLoop(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static int RunDirectBattleSpriteRosterCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x858c27u, true, true, false);
}

static int RunDirectBattleSpriteSingleCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x858bc0u, true, true, false);
}
#endif


static int RunDirectBattlePartyGridCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x00858d2eu, true, true, false);
}

static int RunDirectBattlePartyGridFill(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first) {
    (void)dynamic_epoch;
    (void)write_epoch;
    /* Match the scheduler's step count after a port fill. */
    *tail_steps = 2;
    return RunWramPortFill(registers, cpu, pc, opcode, probe_first);
}

static int RunDirectBattlePartyGridDrawCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCall(registers, site, opcode, 0x81be54u, true);
}

static int RunDirectBattlePartyGridBlockCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCall(registers, site, opcode, 0x81be58u, false);
}

static int RunDirectBattlePartyGridExitOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, true, false);
}

static int RunDirectBattleSpriteRefreshReturnOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, false, true, false);
}

static bool ResumeDirectBattleSpriteRefreshReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t exit_site = 0x00858a95u;
    const uint32_t caller = cpu->ram && cpu->S <= 0x1ffcu ?
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) : 0u;
    if (*pc != exit_site || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || (caller != 0x819e05u && caller != 0x8195abu) ||
        interp_owner_crossed(cpu->S + 3u) ||
        !DirectFieldBoundaryReady(cpu, exit_site, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, exit_site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, exit_site, 0x6bu, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, exit_site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectBattlePartyGridExitOpcode);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (caller == 0x8195abu)
        return FinishDirectWait(cpu, *pc, *steps, cap, result);
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } requests[] = {
        {0x00819e06u, 0x00ffu, 0xa9u, 2u, 2u},
        {0x00819e08u, 0x15aeu, 0x8du, 3u, 4u},
        {0x00819e0bu, 0x00ffu, 0xa9u, 2u, 2u},
        {0x00819e0du, 0x12f3u, 0x8fu, 4u, 5u},
    };
    for (unsigned index = 0u; index < sizeof requests / sizeof requests[0]; ++index) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t site = requests[index].site;
        const unsigned length = requests[index].length;
        if (*pc != site || cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag ||
            !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 request = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = requests[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&request, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte) {
            if (cart->rom[offset + byte] != (uint8_t)((uint32_t)requests[index].operand >> (8u * (byte - 1u))))
                return false;
        }
        RunDirectFieldBoundary(cpu, &request, site, opcode, requests[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)request.k << 16) | request.pc;
        ++*steps;
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t restore_effect_index = 0x00819e11u;
    if (*pc != restore_effect_index || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->S > 0x1ffbu ||
        cpu->ram[cpu->S + 3u] != 0xa6u || cpu->ram[cpu->S + 4u] != 0x8au ||
        interp_owner_crossed(cpu->S + 4u) ||
        !DirectFieldBoundaryReady(cpu, restore_effect_index, 1u, *steps, cap))
        return false;
    Interp816 return_regs = DirectFieldRegisters(cpu, restore_effect_index);
    unsigned return_offset;
    if (!Lufia2DecompPlainRomOpcode(&return_regs, restore_effect_index, 0x7au, 1u, &return_offset))
        return false;
    RunDirectFieldBoundary(cpu, &return_regs, restore_effect_index, 0x7au, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)return_regs.k << 16) | return_regs.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t effect_return = 0x00819e12u;
    if (*pc != effect_return || !DirectFieldBoundaryReady(cpu, effect_return, 1u, *steps, cap))
        return false;
    return_regs = DirectFieldRegisters(cpu, effect_return);
    if (!Lufia2DecompPlainRomOpcode(&return_regs, effect_return, 0x60u, 1u, &return_offset))
        return false;
    RunDirectFieldBoundary(cpu, &return_regs, effect_return, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectBattleSpriteRefreshReturnOpcode);
    *pc = ((uint32_t)return_regs.k << 16) | return_regs.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectBattleTimedTileBlock(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint8_t caller_bank, uint16_t saved_return) {
    static const struct {
        uint32_t site;
        uint8_t opcode;
        uint8_t length;
        uint8_t instructions;
        DirectSpanRunner span;
    } tiles[] = {
        {0x0081be58u, 0x8bu, 24u, 14u, RunBattleTileBlockBoundaries},
        {0x0081be70u, 0xa5u, 9u, 5u, RunBattleTileBlockColumn},
        {0x0081be79u, 0xc2u, 23u, 12u, RunBattleTilePair},
        {0x0081be90u, 0x69u, 21u, 11u, RunBattleTilePairAdvance},
        {0x0081bea5u, 0x85u, 21u, 11u, RunBattleTileBlockRow},
        {0x0081bebau, 0xabu, 2u, 2u, RunBattleTileBlockBoundaries},
    };
    for (;;) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t site = *pc;
        const bool at_entry = site == 0x81be58u;
        if (cpu->PB != 0x81u || cpu->DB != (at_entry ? caller_bank : 0x7eu))
            return false;
        if (at_entry || site == 0x81bebau) {
            const unsigned return_slot = cpu->S + (at_entry ? 1u : 2u);
            if (!cpu->ram || return_slot >= 0x1fffu || interp_owner_crossed(return_slot + 1u) ||
                (cpu->ram[return_slot] | (uint16_t)cpu->ram[return_slot + 1u] << 8) != saved_return)
                return false;
        }
        unsigned index = 0u;
        while (index < sizeof tiles / sizeof tiles[0] && site != tiles[index].site)
            ++index;
        if (index == sizeof tiles / sizeof tiles[0] || cap - *steps < tiles[index].instructions ||
            !DirectFieldBoundaryReady(cpu, site, tiles[index].length, *steps, cap) ||
            !RunDirectSpan(cpu, pc, tiles[index].opcode, steps,
                write_epoch, dynamic_epoch, tiles[index].span))
            return false;
    }
}

static bool ResumeDirectBattlePartyGridRecords(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t party_grid_select = 0x00858d4bu;
    if (*pc != party_grid_select || cpu->PB != 0x85u || cpu->DB != 0x85u ||
        cap - *steps < 8 ||
        !DirectFieldBoundaryReady(cpu, party_grid_select, 16u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattlePartyGridSetup))
        return false;
    const uint32_t slot_check = 0x00858d5bu;
    const uint32_t slot_advance = 0x00858db5u;
    for (unsigned slot = 0u; slot < 6u && *pc == slot_check; ++slot) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->PB != 0x85u || cpu->DB != 0x7eu || cap - *steps < 2 ||
            !DirectFieldBoundaryReady(cpu, slot_check, 5u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xb9u, steps, write_epoch, dynamic_epoch,
                RunBattlePartyTilemapSlot))
            return false;
        if (*pc == 0x00858d60u) {
            static const struct {
                uint32_t site;
                uint8_t opcode;
                uint8_t length;
                uint8_t instructions;
                DirectSpanRunner span;
            } record[] = {
                {0x00858d60u, 0x5au, 32u, 17u, RunBattlePartyTilemapRecord},
                {0x00858d80u, 0x8fu, 28u, 12u, RunBattlePartyTilemapMultiply},
                {0x00858d9cu, 0xb9u, 20u, 10u, RunBattlePartyTilemapAttributes},
            };
            for (unsigned index = 0u; index < sizeof record / sizeof record[0]; ++index) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                const uint32_t site = record[index].site;
                if (*pc != site || cpu->PB != 0x85u || cpu->DB != 0x7eu ||
                    cap - *steps < record[index].instructions ||
                    !DirectFieldBoundaryReady(cpu, site, record[index].length, *steps, cap) ||
                    !RunDirectSpan(cpu, pc, record[index].opcode, steps,
                        write_epoch, dynamic_epoch, record[index].span))
                    return false;
            }
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t draw_call = 0x00858db0u;
            if (*pc != draw_call || cpu->PB != 0x85u || cpu->DB != 0x7eu ||
                !cpu->m_flag || cpu->x_flag || !lle_yield_bounce_enabled())
                return false;
            const DirectFieldCallFlow draw = RunDirectFieldCall(cpu, pc, 0x0081be54u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattlePartyGridDrawCall);
            if (draw == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (draw == DIRECT_FIELD_CALL_HANDOFF) {
                const uint32_t draw_entry = 0x0081be54u;
                if (draw != DIRECT_FIELD_CALL_HANDOFF || *pc != draw_entry ||
                    cpu->PB != 0x81u || cpu->DB != 0x7eu)
                    return false;
                const DirectFieldCallFlow block = RunDirectFieldCall(cpu, pc, 0x0081be58u, 2u,
                    steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattlePartyGridBlockCall);
                if (block == DIRECT_FIELD_CALL_FINISHED ||
                    FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                const bool timed_block = block == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x0081be58u;
                if (timed_block &&
                    RunDirectBattleTimedTileBlock(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                        result, 0x7eu, 0xbe56u))
                    return true;
                const uint32_t tile_block_return = 0x0081be57u;
                if ((!timed_block && block != DIRECT_FIELD_CALL_NEXT) || *pc != tile_block_return ||
                    cpu->PB != 0x81u || cpu->DB != 0x7eu || interp_owner_crossed(cpu->S + 3u) ||
                    !DirectFieldBoundaryReady(cpu, tile_block_return, 1u, *steps, cap) ||
                    !RunDirectSpan(cpu, pc, 0x6bu, steps, write_epoch, dynamic_epoch,
                        RunBattleSpriteTileFar))
                    return false;
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
            } else if (draw != DIRECT_FIELD_CALL_NEXT || *pc != 0x00858db4u) {
                return false;
            } else {
                cpu->PB = (uint8_t)(*pc >> 16);
            }
            const uint32_t restore_slot_index = 0x00858db4u;
            if (*pc != restore_slot_index || cpu->PB != 0x85u || cpu->DB != 0x7eu ||
                cpu->x_flag || cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u) ||
                !DirectFieldBoundaryReady(cpu, restore_slot_index, 1u, *steps, cap))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, restore_slot_index);
            unsigned offset;
            if (!Lufia2DecompPlainRomOpcode(&registers, restore_slot_index, 0x7au, 1u, &offset))
                return false;
            RunDirectFieldBoundary(cpu, &registers, restore_slot_index, 0x7au, 5u,
                steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
        }
        if (*pc != slot_advance)
            break;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cap - *steps < 8 ||
            !DirectFieldBoundaryReady(cpu, slot_advance, 14u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xc2u, steps, write_epoch, dynamic_epoch,
                RunBattlePartyTilemapSlot))
            return false;
    }

    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t party_grid_return = 0x00858dc3u;
    if (*pc != party_grid_return || cpu->PB != 0x85u ||
        (cpu->DB != 0x85u && cpu->DB != 0x7eu) ||
        cap - *steps < 2 || interp_owner_crossed(cpu->S + 4u) ||
        !DirectFieldBoundaryReady(cpu, party_grid_return, 2u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xabu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapReturn))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t empty_grid_skip = 0x00858a81u;
    if (*pc != empty_grid_skip || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !DirectFieldBoundaryReady(cpu, empty_grid_skip, 2u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x80u, steps, write_epoch, dynamic_epoch,
            RunBattleSpriteSelection))
        return false;
    return ResumeDirectBattleSpriteRefreshReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectBattleSpriteRecordsCall(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x858a6cu;
    if (*pc != site || cpu->PB != 0x85u || cpu->DB != 0x81u || !cpu->m_flag ||
        cpu->x_flag || !DirectFieldBoundaryReady(cpu, site, 4u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x22u, 4u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x4bu ||
        cart->rom[offset + 2u] != 0x8bu || cart->rom[offset + 3u] != 0x85u)
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0x22u, 8u, steps, write_epoch, dynamic_epoch,
        RunDirectBattleSpriteRecordsCall);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    const uint32_t entry = 0x858b4bu;
    if (*pc != entry || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        cap - *steps < 10 || !DirectFieldBoundaryReady(cpu, entry, 18u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch, RunBattleTilemapSetup))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t selection = 0x858b5du;
    if (*pc != selection || cpu->PB != 0x85u || cpu->DB ||
        cap - *steps < 4 || !DirectFieldBoundaryReady(cpu, selection, 10u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch, RunBattleSpriteSelection))
        return false;
    static const struct {
        uint32_t site;
        uint8_t opcode;
        uint8_t length;
        uint8_t min_steps;
        DirectSpanRunner run;
    } layout[] = {
        {0x858b6cu, 0x5au, 33u, 16u, RunBattleTilemapLayout},
        {0x858b8du, 0xadu, 23u, 10u, RunBattleTilemapLayoutStyle},
    };
    const uint32_t check_slot = 0x858b67u;
    const uint32_t advance_slot = 0x858bb0u;
    while (*pc == check_slot) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->PB != 0x85u || cpu->DB ||
            cap - *steps < 2 || !DirectFieldBoundaryReady(cpu, check_slot, 5u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xb9u, steps, write_epoch, dynamic_epoch, RunBattlePartyTilemapSlot))
            return false;
        if (*pc != advance_slot) {
            for (unsigned index = 0u; index < sizeof layout / sizeof layout[0]; ++index) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                const uint32_t site = layout[index].site;
                if (*pc != site || cpu->PB != 0x85u || cpu->DB ||
                    cap - *steps < layout[index].min_steps ||
                    !DirectFieldBoundaryReady(cpu, site, layout[index].length, *steps, cap) ||
                    !RunDirectSpan(cpu, pc, layout[index].opcode, steps,
                        write_epoch, dynamic_epoch, layout[index].run))
                    return false;
            }
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x858ba4u || cpu->PB != 0x85u || cpu->DB ||
                !cpu->m_flag || cpu->x_flag || !lle_yield_bounce_enabled())
                return false;
            const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81bd47u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattleSpriteRecordDrawOpcode);
            if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (drawn == DIRECT_FIELD_CALL_HANDOFF) {
                if (RunDirectBattleSpriteTileDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            } else if (drawn == DIRECT_FIELD_CALL_NEXT && *pc == 0x858ba8u) {
                cpu->PB = (uint8_t)(*pc >> 16);
            } else {
                return false;
            }
            const uint32_t count_tiles = 0x858ba8u;
            if (*pc != count_tiles || cpu->PB != 0x85u || cpu->DB ||
                cap - *steps < 4 || !DirectFieldBoundaryReady(cpu, count_tiles, 8u, *steps, cap) ||
                !RunDirectSpan(cpu, pc, 0x18u, steps, write_epoch, dynamic_epoch, RunBattleTilemapCount))
                return false;
        }
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != advance_slot || cpu->PB != 0x85u || cpu->DB ||
            cap - *steps < 8 || !DirectFieldBoundaryReady(cpu, advance_slot, 14u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xc2u, steps, write_epoch, dynamic_epoch, RunBattlePartyTilemapSlot))
            return false;
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t return_site = 0x858bbeu;
    if (*pc != return_site || cpu->PB != 0x85u || cpu->DB ||
        interp_owner_crossed(cpu->S + 4u) || cap - *steps < 4 ||
        !DirectFieldBoundaryReady(cpu, return_site, 2u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xabu, steps, write_epoch, dynamic_epoch, RunBattleTilemapReturn))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t single = 0x858a70u;
    if (*pc != single || cpu->PB != 0x85u || cpu->DB != 0x81u || !cpu->m_flag ||
        cpu->x_flag || !DirectFieldBoundaryReady(cpu, single, 4u, *steps, cap))
        return false;
    Interp816 single_registers = DirectFieldRegisters(cpu, single);
    Interp816 called = single_registers;
    called.sp -= 3u;
    called.pc = 0x8bc0u;
    if (!Lufia2DecompNeedsTimedCall(single, 0x858bc0u, &called))
        return false;
    unsigned single_offset;
    const Cart *single_cart = Lufia2DecompPlainRomOpcode(&single_registers, single, 0x22u, 4u, &single_offset);
    if (!single_cart || single_cart->rom[single_offset + 1u] != 0xc0u ||
        single_cart->rom[single_offset + 2u] != 0x8bu || single_cart->rom[single_offset + 3u] != 0x85u)
        return false;
    RunDirectFieldBoundary(cpu, &single_registers, single, 0x22u, 8u, steps, write_epoch, dynamic_epoch,
        RunDirectBattleSpriteSingleCall);
    *pc = ((uint32_t)single_registers.k << 16) | single_registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t setup = 0x858bc0u;
    if (*pc != setup || cpu->PB != 0x85u || cpu->DB != 0x81u || cap - *steps < 7 ||
        !DirectFieldBoundaryReady(cpu, setup, 13u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapSetup))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t select = 0x858bcdu;
    if (*pc != select || cpu->PB != 0x85u || cpu->DB || cap - *steps < 4 ||
        !DirectFieldBoundaryReady(cpu, select, 10u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattleSingleSpriteStart))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t layout_entry = 0x858bd7u;
    if (*pc != layout_entry || cpu->PB != 0x85u || cpu->DB || cap - *steps < 16 ||
        !DirectFieldBoundaryReady(cpu, layout_entry, 32u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x7bu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapLayout))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t style = 0x858bf7u;
    if (*pc != style || cpu->PB != 0x85u || cpu->DB || cap - *steps < 12 ||
        !DirectFieldBoundaryReady(cpu, style, 27u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapFixedStyle))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t tile_select = 0x858c12u;
    if (*pc != tile_select || cpu->PB != 0x85u || cpu->DB || cap - *steps < 3 ||
        !DirectFieldBoundaryReady(cpu, tile_select, 6u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xa5u, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapSelect))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t tile_call = 0x858c18u;
    if (*pc != tile_call || cpu->PB != 0x85u || cpu->DB ||
        !cpu->m_flag || cpu->x_flag || !lle_yield_bounce_enabled())
        return false;
    const DirectFieldCallFlow single_draw = RunDirectFieldCall(cpu, pc, 0x81bd47u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattleSpriteRecordDrawOpcode);
    if (single_draw == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (single_draw == DIRECT_FIELD_CALL_HANDOFF) {
        if (RunDirectBattleSpriteTileDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    } else if (single_draw != DIRECT_FIELD_CALL_NEXT || *pc != 0x858c1cu) {
        return false;
    } else {
        cpu->PB = (uint8_t)(*pc >> 16);
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t skip = 0x858c1cu;
    if (*pc != skip || cpu->PB != 0x85u || cpu->DB ||
        !DirectFieldBoundaryReady(cpu, skip, 2u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x80u, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapSelect))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t publish_entry = 0x858c22u;
    if (*pc != publish_entry || cpu->PB != 0x85u || cpu->DB || cap - *steps < 3 ||
        interp_owner_crossed(cpu->S + 4u) ||
        !DirectFieldBoundaryReady(cpu, publish_entry, 5u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8du, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapReturn))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t roster_call = 0x858a74u;
    if (*pc != roster_call || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || !lle_yield_bounce_enabled())
        return false;
    const DirectFieldCallFlow roster = RunDirectFieldCall(cpu, pc, 0x858c27u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattleSpriteRosterCall);
    if (roster == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t roster_setup = 0x858c27u;
    if (roster != DIRECT_FIELD_CALL_HANDOFF || *pc != roster_setup || cpu->PB != 0x85u ||
        cpu->DB != 0x81u || cap - *steps < 10 ||
        !DirectFieldBoundaryReady(cpu, roster_setup, 20u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapSetup))
        return false;
    for (unsigned slot = 0u; slot < 5u; ++slot) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t check_slot = 0x00858c3bu;
        if (*pc != check_slot || cpu->PB != 0x85u || cpu->DB ||
            cap - *steps < 2 || !DirectFieldBoundaryReady(cpu, check_slot, 5u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xb9u, steps, write_epoch, dynamic_epoch,
                RunBattlePartyTilemapSlot))
            return false;
        const uint32_t advance_slot = 0x00858c82u;
        if (*pc != advance_slot)
            break;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cap - *steps < 8 || !DirectFieldBoundaryReady(cpu, advance_slot, 14u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xc2u, steps, write_epoch, dynamic_epoch,
                RunBattlePartyTilemapSlot))
            return false;
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t roster_return = 0x00858c90u;
    if (*pc != roster_return || cpu->PB != 0x85u || cpu->DB ||
        cap - *steps < 4 || interp_owner_crossed(cpu->S + 4u) ||
        !DirectFieldBoundaryReady(cpu, roster_return, 8u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapReturn))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t frame_select = 0x00858a78u;
    if (*pc != frame_select || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        cap - *steps < 2 ||
        !DirectFieldBoundaryReady(cpu, frame_select, 5u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattleSpriteSelection))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t party_grid_call = 0x00858a7du;
    if (*pc != party_grid_call || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || !lle_yield_bounce_enabled())
        return false;
    const DirectFieldCallFlow party_grid = RunDirectFieldCall(cpu, pc, 0x00858d2eu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattlePartyGridCall);
    if (party_grid == DIRECT_FIELD_CALL_FINISHED ||
        FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t party_grid_setup = 0x00858d2eu;
    if (party_grid != DIRECT_FIELD_CALL_HANDOFF || *pc != party_grid_setup ||
        cpu->PB != 0x85u || cpu->DB != 0x81u || cap - *steps < 9 ||
        !DirectFieldBoundaryReady(cpu, party_grid_setup, 20u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch,
            RunBattlePartyGridSetup))
        return false;
    const uint32_t party_grid_fill = 0x00858d42u;
    while (*pc == party_grid_fill) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!DirectFieldBoundaryReady(cpu, party_grid_fill, 9u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0x9cu, steps, write_epoch, dynamic_epoch,
                RunDirectBattlePartyGridFill))
            return false;
    }
    return ResumeDirectBattlePartyGridRecords(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
}

static bool ResumeDirectBattleSpriteRebuild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x819df6u || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || !cpu->ram ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
        cpu->ram[cpu->S + 1u] != 0xa6u || cpu->ram[cpu->S + 2u] != 0x8au)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } rebuild[] = {
        {0x819df6u, 0xc3u, 0xa7u, 2u, 6u},
        {0x819df8u, 0x20u, 0xc2u, 2u, 3u},
        {0x819dfau, 0xc3u, 0xe6u, 2u, 7u},
        {0x819dfcu, 0x20u, 0xe2u, 2u, 3u},
        {0x819dfeu, 0x00u, 0x5au, 1u, 4u},
        {0x819dffu, 0x15abu, 0x8du, 3u, 4u},
    };
    for (unsigned index = 0u; index < sizeof rebuild / sizeof rebuild[0]; ++index) {
        const uint32_t site = rebuild[index].site;
        const unsigned length = rebuild[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, rebuild[index].opcode, length, &offset);
        if (!cart)
            return false;
        if (index == 0u) {
            const uint32_t address = (uint32_t)cpu->ram[0xc5u] << 16 |
                (uint16_t)cpu->ram[0xc4u] << 8 | cpu->ram[0xc3u];
            if (!Lufia2DecompIsLoRomDataByte(cart, address))
                return false;
        }
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(rebuild[index].operand >> (8u * (byte - 1u))))
                return false;
        RunDirectFieldBoundary(cpu, &registers, site, rebuild[index].opcode, rebuild[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    const uint32_t call = 0x819e02u;
    if (*pc != call || !DirectFieldBoundaryReady(cpu, call, 4u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, call);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, call, 0x22u, 4u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x2fu ||
        cart->rom[offset + 2u] != 0x8au || cart->rom[offset + 3u] != 0x85u)
        return false;
    RunDirectFieldBoundary(cpu, &registers, call, 0x22u, 8u, steps, write_epoch, dynamic_epoch,
        RunDirectBattleSpriteRebuildCall);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (ResumeDirectBattleSpriteMode(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    return ResumeDirectBattleSpriteRecordsCall(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool ResumeDirectBattleScriptYield(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t yield_entry = *pc;
    const bool effect_done = yield_entry == 0x81915bu;
    if (!cpu->ram || cpu->S > 0x1ffbu)
        return false;
    const bool actor_dispatch = cpu->ram[cpu->S + 1u] == 0x17u &&
        cpu->ram[cpu->S + 2u] == 0x8bu && cpu->ram[cpu->S + 3u] == 0x19u &&
        cpu->ram[cpu->S + 4u] == 0x8bu;
    const uint16_t dispatch_stack = cpu->S;
    if ((!effect_done && yield_entry != 0x819169u) || cap - *steps < (effect_done ? 7 : 10) ||
        !DirectFieldBoundaryReady(cpu, yield_entry, effect_done ? 14u : 22u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xa9u, steps, write_epoch, dynamic_epoch, RunBattleEffectYield))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t drop_command = 0x00818c58u;
    if (*pc != drop_command || cpu->S != dispatch_stack ||
        cpu->ram[cpu->S + 1u] != (actor_dispatch ? 0x17u : 0xa6u) ||
        cpu->ram[cpu->S + 2u] != (actor_dispatch ? 0x8bu : 0x8au) ||
        cpu->ram[cpu->S + 3u] != (actor_dispatch ? 0x19u : 0xa8u) ||
        cpu->ram[cpu->S + 4u] != (actor_dispatch ? 0x8bu : 0x8au) ||
        interp_owner_crossed(cpu->S + 4u) ||
        !DirectFieldBoundaryReady(cpu, drop_command, 1u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xfau, steps,
            write_epoch, dynamic_epoch, RunBattleEffectDispatchReturn))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t return_command = 0x00818c59u;
    if (*pc != return_command ||
        !DirectFieldBoundaryReady(cpu, return_command, 1u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x60u, steps,
            write_epoch, dynamic_epoch, RunBattleEffectDispatchReturn))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t restore_bank = actor_dispatch ? 0x818b1au : 0x818aa9u;
    if (*pc != restore_bank || !cpu->ram || cpu->S > 0x1ffeu ||
        !cpu->m_flag || cpu->x_flag || interp_owner_crossed(cpu->S + 1u) ||
        !DirectFieldBoundaryReady(cpu, restore_bank, 1u, *steps, cap))
        return false;
    Interp816 restored = DirectFieldRegisters(cpu, restore_bank);
    unsigned restore_offset;
    if (!Lufia2DecompPlainRomOpcode(&restored, restore_bank, 0xabu, 1u, &restore_offset))
        return false;
    RunDirectFieldBoundary(cpu, &restored, restore_bank, 0xabu, 4u, steps,
        write_epoch, dynamic_epoch, Lufia2DecompRunEffectCommandStep);
    *pc = ((uint32_t)restored.k << 16) | restored.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    const uint32_t slot_cursor = restore_bank + 1u;
    if (*pc == slot_cursor) {
        if (RunDirectBattleEffectSlots(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
        if (*pc == 0x00818a8cu)
            return RunDirectBattleSlotStart(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
    }
#endif
    return false;
}
#endif

static bool ResumeDirectBattleEffectCommand(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x818aa7u;
    for (;;) {
        if (*pc != site || cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag ||
            !DirectFieldBoundaryReady(cpu, site, 2u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x80u, 2u, &offset);
        if (!cart || cart->rom[offset + 1u] != 0xecu)
            return false;
        RunDirectFieldBoundary(cpu, &registers, site, 0x80u, 3u, steps,
            write_epoch, dynamic_epoch, Lufia2DecompRunEffectCommandStep);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
        if (*pc == 0x818a95u) {
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompEffectDispatchHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
            } else if (ResumeDirectBattleEffectDispatch(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result)) {
                return true;
            }
        }
        if (*pc == 0x818aa4u) {
            if (RunDirectEffectCommand(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
            if (ResumeDirectBattleScriptYield(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
#endif
            if (*pc == 0x819df6u) {
                if (ResumeDirectBattleSpriteRebuild(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == site)
                    continue;
            }
        }
#endif
        return false;
    }
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
static bool RunDirectBattleScriptSlotSetup(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t entry = 0x818a76u;
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;

    const uint8_t signature[] = {0xa9u, 30u, 0x8du, 0xebu, 0x15u, 0xa0u, 0x8fu, 0x4fu};
    static const uint8_t lengths[] = {2u, 3u, 3u};
    static const uint8_t cycles[] = {2u, 4u, 3u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;

    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], cycles[index],
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        position += lengths[index];
    }
    return true;
}

static bool RunDirectBattleEffectFrameEnd(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (*pc != 0x818bcbu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } frame_end[] = {
        {0x818bcbu, 0x1493u, 0xeeu, 3u, 6u},
        {0x818bceu, 0x1becu, 0xadu, 3u, 4u},
        {0x818bd1u, 0x0003u, 0xf0u, 2u, 2u},
        {0x818bd3u, 0x8a76u, 0x4cu, 3u, 3u},
    };
    for (unsigned index = 0u; index < sizeof frame_end / sizeof frame_end[0]; ++index) {
        const uint32_t site = frame_end[index].site;
        const unsigned length = frame_end[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return index != 0u;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site,
            frame_end[index].opcode, length, &offset);
        if (!cart)
            return index != 0u;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(frame_end[index].operand >> (8u * (byte - 1u))))
                return index != 0u;
        const unsigned cycles = frame_end[index].cycles + (site == 0x818bd1u && cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, frame_end[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
    return true;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool RunDirectBattleQueueRows(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static const uint32_t battle_layer_uploads[] = {
    0x859bdau, 0x859bf1u, 0x859af4u, 0x859c08u,
};

static int RunDirectBattleLayerUploadCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    const unsigned layer = (site - 0x818b36u) / 15u;
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode,
        battle_layer_uploads[layer], true, false, false);
}

static int RunDirectBattleLayerUploadReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, false, false);
}

static bool ResumeDirectBattleLayerUpload(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, unsigned layer) {
    const uint32_t target = battle_layer_uploads[layer];
    const uint32_t widen = 0x818b34u + 15u * layer;
    const uint32_t narrow = widen + 6u;
    const uint16_t parent = cpu->S;
    if (*pc != widen || cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        parent < 0x1f06u || parent > 0x1fffu)
        return false;
    for (unsigned phase = 0u; phase < 2u; ++phase) {
        const uint32_t site = phase ? narrow : widen;
        const uint8_t opcode = phase ? 0xe2u : 0xc2u;
        if (*pc != site || cpu->m_flag == (phase != 0u) || cpu->x_flag ||
            !DirectFieldBoundaryReady(cpu, site, 2u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        if (layer != 0u || !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleCommandInputHookOwned)) {
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, 2u, &offset);
            if (!cart || cart->rom[offset + 1u] != 0x20u || BoundarySkipsInstruction(&registers))
                return false;
            RunDirectFieldBoundary(cpu, &registers, site, opcode, 3u, steps,
                write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
        }
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (phase)
            break;

        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, target, 3u, steps,
            cap, write_epoch, dynamic_epoch, result, RunDirectBattleLayerUploadCall);
        if (flow == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (flow == DIRECT_FIELD_CALL_NEXT)
            continue;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ecdbu &&
            cpu->ram && cpu->S == parent - 6u && cpu->PB == 0x85u &&
            cpu->DB == 0x7eu && !cpu->m_flag && !cpu->x_flag &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == target + 3u &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) + 1u == narrow) {
            if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x85ecefu || interp_owner_crossed(cpu->S + 3u) ||
                !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
                return false;
            registers = DirectFieldRegisters(cpu, *pc);
            if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset) ||
                BoundarySkipsInstruction(&registers))
                return false;
            RunDirectFieldBoundary(cpu, &registers, *pc, 0x6bu, 6u, steps,
                write_epoch, dynamic_epoch, RunDirectBattleLayerUploadReturn);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
#endif
        if (flow != DIRECT_FIELD_CALL_HANDOFF || layer == 2u || *pc != target + 4u ||
            !cpu->ram || cpu->S != parent - 3u || cpu->PB != 0x85u ||
            cpu->DB != 0x7eu || cpu->m_flag || cpu->x_flag ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) + 1u != narrow)
            return false;
        for (unsigned index = 0u; index < 7u; ++index) {
            const uint32_t transfer = target + 4u + 3u * index;
            const bool returning = index == 6u;
            const uint8_t op = returning ? 0x6bu : (index & 1u) ? 0x99u : 0xa9u;
            if (*pc != transfer || (returning && interp_owner_crossed(parent)) ||
                !DirectFieldBoundaryReady(cpu, transfer, returning ? 1u : 3u, *steps, cap))
                return false;
            registers = DirectFieldRegisters(cpu, transfer);
            registers.write_word = bridge_bus_write_word;
            if (!Lufia2DecompPlainRomOpcode(&registers, transfer, op, returning ? 1u : 3u, &offset) ||
                BoundarySkipsInstruction(&registers))
                return false;
            RunDirectFieldBoundary(cpu, &registers, transfer, op, returning ? 6u : (index & 1u) ? 7u : 3u,
                steps, write_epoch, dynamic_epoch, returning ?
                    RunDirectBattleLayerUploadReturn : Lufia2DecompRunBattleDisplayOpcode);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
    }
    return false;
}
#endif

static bool RunDirectBattleUploadRequests(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x818b2du || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint16_t flags[] = {0x15b0u, 0x15aeu, 0x15adu, 0x15afu};
    for (unsigned layer = 0u; layer < sizeof flags / sizeof flags[0]; ++layer) {
        const uint32_t entry = 0x818b2du + 15u * layer;
        if (*pc != entry)
            return false;
        if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, BattleEffectReturnHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        } else {
            const uint8_t signature[] = {0xa9u, 0xffu, 0x1cu,
                (uint8_t)flags[layer], (uint8_t)(flags[layer] >> 8), 0xf0u, 8u};
            static const uint8_t lengths[] = {2u, 3u, 2u};
            static const uint8_t cycles[] = {2u, 6u, 2u};
            Interp816 registers = DirectFieldRegisters(cpu, entry);
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
            if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
                return false;
            unsigned position = 0u;
            for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
                const uint32_t site = entry + position;
                if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
                    return false;
                const uint8_t opcode = signature[position];
                const unsigned clocks = cycles[index] + (opcode == 0xf0u && cpu->_flag_Z);
                registers = DirectFieldRegisters(cpu, site);
                RunDirectFieldBoundary(cpu, &registers, site, opcode, clocks,
                    steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
                *pc = ((uint32_t)registers.k << 16) | registers.pc;
                ++*steps;
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                position += lengths[index];
            }
        }
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
        if (*pc == entry + 7u && ResumeDirectBattleLayerUpload(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, layer))
            return true;
#endif
    }
    return false;
}

static bool RunDirectBattleSpriteRefreshRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x818bc1u;
    if (*pc != entry || (cpu->PB != 0x81u && cpu->PB != 0x85u) ||
        cpu->DB != 0x7eu || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    /* The paired return can leave the child bank cached until the next instruction. */
    const uint8_t return_bank = cpu->PB;
    cpu->PB = 0x81u;
    if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, BattleEffectReturnHookOwned)) {
        return FinishDirectWait(cpu, *pc, *steps, cap, result);
    }
    cpu->PB = return_bank;

    static const uint8_t signature[] = {0xa9u, 0xffu, 0x8fu, 0xf3u, 0x12u, 0u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry,
        signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;

    const uint32_t store = entry + 2u;
    if (!DirectFieldBoundaryReady(cpu, entry, 2u, *steps, cap))
        return false;
    RunDirectFieldBoundary(cpu, &registers, entry, 0xa9u, 2u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != store || !DirectFieldBoundaryReady(cpu, store, 4u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, store);
    RunDirectFieldBoundary(cpu, &registers, store, 0x8fu, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectBattleBackgroundFlags(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const bool hold = entry == 0x818b95u;
    if ((!hold && entry != 0x818b69u) || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompEffectBackgroundHookOwned)) {
        return FinishDirectWait(cpu, *pc, *steps, cap, result);
    }
    static const uint8_t upload_signature[] = {0xadu, 0xb4u, 0x15u, 0x30u, 0x27u};
    static const uint8_t hold_signature[] = {0xadu, 0x60u, 0x12u, 0xf0u, 0x23u};
    const uint8_t *signature = hold ? hold_signature : upload_signature;
    static const uint8_t lengths[] = {3u, 2u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof upload_signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof upload_signature))
        return false;

    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        const unsigned clocks = index == 0u ? 4u : 2u + (hold ? cpu->_flag_Z : cpu->_flag_N);
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}
#endif

static bool RunDirectBattleInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long step_cap = interp_step_cap();
    if (cpu != &g_cpu || !g_snes || !cpu->ram || g_snes->ram != cpu->ram ||
        cpu->PB != 0x85u || cpu->D || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->emulation || cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
        g_snes->inNmi || g_snes->inIrq || g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        s_interp_bounce_owner_depth || s_lle_unwind_active ||
        !s_lle_master_deadline || itrace_enabled() || s_interp_pctrace ||
        Lufia2NativeObserversActive() ||
        !SchedulerWaitHasHook(*pc, Lufia2DecompBattleInputHookOwned))
        return false;

    const uint16_t stack = cpu->S;
    const uint32_t after_return = Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) + 1u;
    const bool known_caller = ((after_return >> 16) == 0x81u && (uint16_t)after_return >= 0x8000u) ||
        after_return == 0x85e7bbu || after_return == 0x859665u;
    if (!known_caller)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompBattleInputHookOwned)) {
        const DirectFieldCallFlow flow = RunDirectBattleInputFilter(
            cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        if (flow != DIRECT_FIELD_CALL_NEXT)
            return flow == DIRECT_FIELD_CALL_FINISHED;
    }

    if (*pc != 0x85ecdau || cpu->S != stack || cpu->PB != 0x85u ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, step_cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &rom_offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    assert(*pc == after_return && cpu->S == stack + 3u);
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
    if (*pc == 0x818bcbu &&
        (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, BattleEffectReturnHookOwned) ||
         RunDirectBattleEffectFrameEnd(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc == 0x818a76u &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, BattleEffectReturnHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
            if (*pc == 0x818a7eu) {
                if (RunDirectFieldHook(cpu, pc, steps,
                        write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
                    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                        return true;
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
                    if (*pc == 0x818a8cu &&
                        RunDirectFieldHook(cpu, pc, steps,
                            write_epoch, dynamic_epoch, Lufia2DecompEffectBeginSlotHookOwned)) {
                        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                            return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
                        if (*pc == 0x818a95u &&
                            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                                Lufia2DecompEffectDispatchHookOwned)) {
                            if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                                return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
                            return RunDirectEffectCommand(cpu, pc, steps, step_cap,
                                write_epoch, dynamic_epoch, result);
#endif
                        }
#endif
                    }
#endif
                    return false;
                }
                return RunDirectBattleEffectSlotHead(
                    cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
            }
#endif
        }
    }
#endif
    return false;
}
#endif

#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectBattleResultInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81dea2u || cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || (cpu->DB != 0x81u && cpu->DB != 0x7eu))
        return false;
    const long step_cap = interp_step_cap();
    if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleResultHookOwned)) {
        return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
    }

    static const struct {
        uint32_t site;
        uint8_t opcode;
        uint8_t operand;
        uint8_t cycles;
    } check[] = {
        {0x81dea2u, 0xa5u, 0xddu, 3u},
        {0x81dea4u, 0x89u, 0xa0u, 2u},
        {0x81dea6u, 0xf0u, 0xf6u, 2u},
    };
    for (unsigned index = 0u; index < sizeof check / sizeof check[0]; ++index) {
        const uint32_t site = check[index].site;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, 2u, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, check[index].opcode, 2u, &offset);
        if (!cart || cart->rom[offset + 1u] != check[index].operand)
            return false;
        const unsigned cycles = check[index].cycles + (site == 0x81dea6u && cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, check[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return false;
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectBattleTargetInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81d64eu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const long step_cap = interp_step_cap();
    if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleTargetInputHookOwned)) {
        return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
    }

    static const struct {
        uint16_t address;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } check[] = {
        {0xd64eu, 0xddu, 0xa5u, 2u, 3u},
        {0xd650u, 0xa0u, 0x89u, 2u, 2u},
        {0xd652u, 0x03u, 0xf0u, 2u, 2u},
        {0xd654u, 0xd7bbu, 0x4cu, 3u, 3u},
        {0xd657u, 0x30u, 0x89u, 2u, 2u},
        {0xd659u, 0x0bu, 0xf0u, 2u, 2u},
        {0xd65bu, 0x24u, 0xa5u, 2u, 3u},
        {0xd65du, 0x03u, 0x29u, 2u, 2u},
        {0xd65fu, 0x01u, 0xc9u, 2u, 2u},
        {0xd661u, 0x03u, 0xd0u, 2u, 2u},
        {0xd663u, 0xd6d0u, 0x4cu, 3u, 3u},
        {0xd666u, 0xdeu, 0xa5u, 2u, 3u},
        {0xd668u, 0x03u, 0x10u, 2u, 2u},
        {0xd66au, 0xd8c2u, 0x4cu, 3u, 3u},
        {0xd66du, 0x20u, 0xc2u, 2u, 3u},
        {0xd66fu, 0x000fu, 0x29u, 3u, 3u},
        {0xd672u, 0u, 0xaau, 1u, 2u},
        {0xd673u, 0x20u, 0xe2u, 2u, 3u},
        {0xd675u, 0x97b5aau, 0xbfu, 4u, 5u},
        {0xd679u, 0x03u, 0xd0u, 2u, 2u},
        {0xd67bu, 0xd589u, 0x4cu, 3u, 3u},
        {0xd67eu, 0x01u, 0x89u, 2u, 2u},
        {0xd680u, 0x03u, 0xd0u, 2u, 2u},
        {0xd682u, 0xd70bu, 0x4cu, 3u, 3u},
    };
    for (unsigned index = 0u; index < sizeof check / sizeof check[0]; ++index) {
        const uint32_t site = 0x810000u | check[index].address;
        const uint8_t opcode = check[index].opcode;
        const unsigned length = check[index].length;
        if (site < *pc)
            continue;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart || (site == 0x81d675u && cpu->X > 15u))
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(check[index].operand >> (8u * (byte - 1u))))
                return false;
        const bool taken = (opcode == 0xf0u && cpu->_flag_Z) ||
            (opcode == 0xd0u && !cpu->_flag_Z) || (opcode == 0x10u && !cpu->_flag_N);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, check[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return false;
}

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
static bool RunDirectBattlePartyInputScalar(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81ccecu || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const long step_cap = interp_step_cap();
    static const struct {
        uint32_t site;
        uint8_t opcode;
        uint8_t operand;
        uint8_t cycles;
    } input[] = {
        {0x81ccecu, 0xa5u, 0xddu, 3u},
        {0x81cceeu, 0x89u, 0xa0u, 2u},
        {0x81ccf0u, 0xd0u, 0x47u, 2u},
        {0x81ccf2u, 0xa5u, 0xdeu, 3u},
        {0x81ccf4u, 0x10u, 0x9du, 2u},
        {0x81cd39u, 0xa9u, 0x02u, 2u},
    };
    for (unsigned index = 0u; index < sizeof input / sizeof input[0]; ++index) {
        const uint32_t site = input[index].site;
        if (*pc == 0x81cd39u && site < *pc)
            continue;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, 2u, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, input[index].opcode, 2u, &offset);
        if (!cart || cart->rom[offset + 1u] != input[index].operand)
            return false;
        const bool taken = (site == 0x81ccf0u && !cpu->_flag_Z) ||
            (site == 0x81ccf4u && !cpu->_flag_N);
        RunDirectFieldBoundary(cpu, &registers, site, input[index].opcode, input[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return false;
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectPartyCommandTileStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x81cc93u;
    const bool next_slot = *pc == entry + 3u && cpu->X >= 3u && cpu->X <= 12u && cpu->X % 3u == 0u;
    if ((*pc != entry && !next_slot) || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {
        0xa2u, 0u, 0u,
        0xbfu, 0x67u, 0xb5u, 0x97u, 0x85u, 0u,
        0xbfu, 0x68u, 0xb5u, 0x97u, 0x85u, 8u,
        0xbfu, 0x69u, 0xb5u, 0x97u, 0x85u, 9u,
        0xe8u, 0xe8u, 0xe8u, 0xdau,
    };
    static const uint8_t lengths[] = {3u, 4u, 2u, 4u, 2u, 4u, 2u, 1u, 1u, 1u, 1u};
    static const uint8_t cycles[] = {3u, 5u, 3u, 5u, 3u, 5u, 3u, 2u, 2u, 2u, 4u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature) ||
        !Lufia2DecompIsLoRomDataByte(cart, 0x0097b567u) || !Lufia2DecompIsLoRomDataByte(cart, 0x0097b569u))
        return false;
    unsigned position = next_slot ? 3u : 0u;
    for (unsigned index = next_slot ? 1u : 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], cycles[index],
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_BATTLE_TARGET_NAME_CLOCK_H)
static bool RunDirectBattleTargetNameByte(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t entry = 0x81d58du;
    if (*pc != entry || cpu->Y > 127u)
        return false;
    static const uint8_t signature[] = {0x99u, 0u, 0x38u, 0x88u, 0x10u, 0xfau};
    static const uint8_t lengths[] = {3u, 1u, 2u};
    static const uint8_t cycles[] = {6u, 2u, 2u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return index != 0u;
        const unsigned clocks = cycles[index] + (index == 2u && !cpu->_flag_N);
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], clocks, steps,
            write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        position += lengths[index];
    }
    return true;
}
#endif

static bool RunDirectBattleTargetSelectionDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81d593u || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } draw[] = {
        {0x81d593u, 0x0000u, 0xa2u, 3u, 3u},
        {0x81d596u, 0x15dau, 0x9cu, 3u, 4u},
        {0x81d599u, 0x0026u, 0xa5u, 2u, 3u},
        {0x81d59bu, 0x0020u, 0xc2u, 2u, 3u},
        {0x81d59du, 0x00ffu, 0x29u, 3u, 3u},
        {0x81d5a0u, 0x0000u, 0x0au, 1u, 2u},
        {0x81d5a1u, 0x0000u, 0x0au, 1u, 2u},
        {0x81d5a2u, 0x0000u, 0xa8u, 1u, 2u},
        {0x81d5a3u, 0x0020u, 0xe2u, 2u, 3u},
        {0x81d5a5u, 0x0027u, 0xa5u, 2u, 3u},
        {0x81d5a7u, 0x000bu, 0xd0u, 2u, 2u},
        {0x81d5a9u, 0x4201u, 0x9cu, 3u, 4u},
        {0x81d5acu, 0x4203u, 0x9cu, 3u, 4u},
    };
    for (unsigned index = 0u; index < sizeof draw / sizeof draw[0]; ++index) {
        const uint32_t site = draw[index].site;
        const unsigned length = draw[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = draw[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(draw[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned clocks = draw[index].cycles + (opcode == 0xd0u && !cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleTargetDrawPrefix(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = *pc;
    const bool cursor = site == 0x81d5b7u;
    if ((!cursor && site != 0x81d5b2u) || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || !DirectFieldBoundaryReady(cpu, site, cursor ? 1u : 2u, *steps, cap))
        return false;
    const uint8_t opcode = cursor ? 0xdau : 0x80u;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, cursor ? 1u : 2u, &offset);
    if (!cart || (!cursor && cart->rom[offset + 1u] != 0x4fu))
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, opcode, cursor ? 4u : 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool RunDirectBattleTargetName(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x81d589u;
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const long cap = interp_step_cap();
    static const uint8_t signature[] = {0xa0u, 0x7fu, 0u, 0x7bu};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature) ||
        !DirectFieldBoundaryReady(cpu, entry, 3u, *steps, cap))
        return false;
    RunDirectFieldBoundary(cpu, &registers, entry, signature[0], 3u, steps,
        write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t value = 0x81d58cu;
    if (*pc != value || !DirectFieldBoundaryReady(cpu, value, 1u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, value);
    RunDirectFieldBoundary(cpu, &registers, value, signature[3], 2u, steps,
        write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_BATTLE_TARGET_NAME_CLOCK_H)
    while (*pc == 0x81d58du) {
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTargetNameHookOwned) &&
            !RunDirectBattleTargetNameByte(cpu, pc, steps, cap, write_epoch, dynamic_epoch)) {
            return false;
        }
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
#endif
    if (*pc == 0x81d593u &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTargetCursorHookOwned) &&
        FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == 0x81d593u &&
        RunDirectBattleTargetSelectionDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if ((*pc == 0x81d5afu || *pc == 0x81d5b4u) && cpu->PB == 0x81u && cpu->DB == 0x7eu &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
        const uint32_t target = *pc == 0x81d5afu ? 0x81d92cu : 0x81d920u;
        const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (drawn == DIRECT_FIELD_CALL_NEXT && (*pc == 0x81d5b2u || *pc == 0x81d5b7u) &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTargetCursorHookOwned)) {
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        }
        if (drawn != DIRECT_FIELD_CALL_NEXT)
            return false;
        if (ResumeDirectBattleTargetDrawPrefix(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81d5b8u)
            return ResumeDirectBattleTargetCursorTail(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
    }
#endif
    return false;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectBattleCommandPreview(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x81cbf1u;
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {
        0xa5u, 0x46u, 0x0au, 0x25u, 0x47u, 0x29u, 0x20u,
        0x2du, 0x7cu, 0x05u, 0xf0u, 0x0au, 0xa9u, 0x1bu,
    };
    static const uint8_t lengths[] = {2u, 1u, 2u, 2u, 3u, 2u, 2u};
    static const uint8_t cycles[] = {3u, 2u, 3u, 2u, 4u, 2u, 2u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        const unsigned clocks = cycles[index] + (opcode == 0xf0u && cpu->_flag_Z);
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}

static bool ResumeDirectBattleCommandDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool RunDirectBattleCommandRepeatIndex(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x81cb96u;
    if (*pc != site || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || !DirectFieldBoundaryReady(cpu, site, 3u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xa2u, 3u, &offset);
    if (!cart || cart->rom[offset + 1u] || cart->rom[offset + 2u])
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0xa2u, 3u, steps, write_epoch, dynamic_epoch,
        Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectBattleCommandChoice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81cc07u || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } choice[] = {
        {0x81cc07u, 0x00ddu, 0xa5u, 2u, 3u},
        {0x81cc09u, 0x00a0u, 0x89u, 2u, 2u},
        {0x81cc0bu, 0x0007u, 0xd0u, 2u, 2u},
        {0x81cc0du, 0x0040u, 0x89u, 2u, 2u},
        {0x81cc0fu, 0x000fu, 0xd0u, 2u, 2u},
        {0x81cc11u, 0xcb96u, 0x4cu, 3u, 3u},
        {0x81cc14u, 0x0002u, 0xa9u, 2u, 2u},
        {0x81cc20u, 0x0002u, 0xa9u, 2u, 2u},
    };
    for (unsigned index = 0u; index < sizeof choice / sizeof choice[0]; ++index) {
        const uint32_t site = choice[index].site;
        if (*pc != site)
            continue;
        const unsigned length = choice[index].length;
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = choice[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(choice[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned clocks = choice[index].cycles + (opcode == 0xd0u && !cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectSelectedPartyCommandTile(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x0081ccb5u;
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {
        0xe2u, 0x10u, 0xa5u, 0x47u, 0x29u, 0x0fu, 0xa8u,
        0xbeu, 0x7au, 0xb5u, 0xc2u, 0x10u, 0x86u, 0x26u,
        0xbfu, 0x67u, 0xb5u, 0x97u, 0x38u, 0xe9u, 0x08u, 0x85u, 0u,
        0xbfu, 0x68u, 0xb5u, 0x97u, 0x85u, 8u,
        0xbfu, 0x69u, 0xb5u, 0x97u, 0x85u, 9u,
    };
    static const uint8_t lengths[] = {2u, 2u, 2u, 1u, 3u, 2u, 2u, 4u, 1u, 2u, 2u, 4u, 2u, 4u, 2u};
    static const uint8_t cycles[] = {3u, 3u, 2u, 2u, 4u, 3u, 4u, 5u, 2u, 2u, 3u, 5u, 3u, 5u, 3u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature) ||
        !Lufia2DecompIsLoRomDataByte(cart, 0x0097b57au) || !Lufia2DecompIsLoRomDataByte(cart, 0x0097b668u))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], cycles[index],
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectSecondBattleQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool RunDirectBattleQueueSearch(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x0085ecdbu;
    if (*pc != entry || cpu->PB != 0x85u || (cpu->DB != 0x97u && cpu->DB != 0x7eu) ||
        cpu->emulation || cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {0xa0u, 0u, 0u, 0xbeu, 0x8fu, 0x1au, 0xf0u, 0x0cu};
    static const struct { uint8_t offset, length, cycles; } timing[] = {
        {0u, 3u, 3u}, {3u, 3u, 5u}, {6u, 2u, 2u}
    };
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    for (unsigned index = 0u; index < sizeof timing / sizeof timing[0]; ++index) {
        const unsigned position = timing[index].offset;
        const uint32_t site = entry + position;
        if (*pc != site)
            return false;
        /* The row hook can become eligible after LDY. */
        if (site == 0x0085ecdeu &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleQueueHookOwned)) {
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        }
        if (!DirectFieldBoundaryReady(cpu, site, timing[index].length, *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, timing[index].cycles + (opcode == 0xf0u && cpu->_flag_Z),
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static int RunBattleQueueRtl(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, pc, opcode, true, false, false);
}

static void RunDirectBattleQueueReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t site = 0x0085ecefu;
    if (*pc != site || cpu->PB != 0x85u || cpu->m_flag || cpu->x_flag || !cpu->ram ||
        cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u) ||
        !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap) ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x00859dd9u)
        return;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return;
    RunDirectFieldBoundary(cpu, &registers, site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, RunBattleQueueRtl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool RunDirectBattleFirstUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x00859ddau;
    if (*pc != entry || cpu->PB != 0x85u || (cpu->DB != 0x97u && cpu->DB != 0x7eu) ||
        cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || cpu->Y > 90u || cpu->Y % 6u)
        return false;
    static const uint8_t signature[] = {
        0xa9u, 0x00u, 0x2cu, 0x99u, 0x91u, 0x1au,
        0xa9u, 0x00u, 0x5eu, 0x99u, 0x93u, 0x1au,
        0xa9u, 0x00u, 0x03u, 0x99u, 0x8fu, 0x1au,
    };
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    for (unsigned position = 0u; position < sizeof signature; position += 3u) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, 3u, *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, opcode == 0x99u ? 7u : 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static int RunBattleSecondUploadJsl(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, pc, opcode, 0x0085ecdbu, true, false, false);
}
#endif

static bool RunDirectPartyCommandTileLoop(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x81ccafu;
    for (unsigned draw_slot = 0u; draw_slot < 5u; ++draw_slot) {
        if (*pc != site || cpu->PB != 0x81u || cpu->DB != 0x97u || !cpu->ram ||
            !cpu->m_flag || cpu->x_flag || cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))
            return false;
        const unsigned slot = cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8;
        if (!slot || slot > 15u || slot % 3u || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, site, 0xfau, 1u, &offset))
            return false;
        RunDirectFieldBoundary(cpu, &registers, site, 0xfau, 5u, steps, write_epoch, dynamic_epoch,
            Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t compare_slot = site + 1u;
        if (*pc != compare_slot || !DirectFieldBoundaryReady(cpu, compare_slot, 3u, *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, compare_slot);
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, compare_slot, 0xe0u, 3u, &offset);
        if (!cart || cart->rom[offset + 1u] != 15u || cart->rom[offset + 2u])
            return false;
        RunDirectFieldBoundary(cpu, &registers, compare_slot, 0xe0u, 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t next_slot = compare_slot + 3u;
        if (*pc != next_slot || !DirectFieldBoundaryReady(cpu, next_slot, 2u, *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, next_slot);
        cart = Lufia2DecompPlainRomOpcode(&registers, next_slot, 0xd0u, 2u, &offset);
        if (!cart || cart->rom[offset + 1u] != 0xe1u)
            return false;
        RunDirectFieldBoundary(cpu, &registers, next_slot, 0xd0u, cpu->_flag_Z ? 2u : 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == 0x0081ccb5u) {
            if (RunDirectSelectedPartyCommandTile(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            const uint32_t selected_tile = 0x0081ccd8u;
            if (*pc != selected_tile || cpu->PB != 0x81u || cpu->DB != 0x97u ||
                !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
                return false;
            const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81be58u, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
            if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t refresh = 0x0081ccdbu;
            if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != refresh || cpu->PB != 0x81u ||
                !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
                return false;
            const DirectFieldCallFlow refreshed = RunDirectFieldCall(cpu, pc, 0x859dd4u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
            if (refreshed == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
            const uint32_t queue = 0x0085ecdbu;
            if (refreshed == DIRECT_FIELD_CALL_HANDOFF && *pc == queue &&
                !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleQueueHookOwned)) {
                if (RunDirectBattleQueueSearch(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            }
            RunDirectBattleQueueReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch);
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
            const uint32_t first_upload = 0x00859ddau;
            if (*pc == first_upload && !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompTurnDisplayRegionHookOwned)) {
                if (RunDirectBattleFirstUpload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            }
            const uint32_t second_upload = 0x00859decu;
            if (*pc == second_upload && cpu->PB == 0x85u &&
                (cpu->DB == 0x97u || cpu->DB == 0x7eu) &&
                !cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
                const DirectFieldCallFlow queued = RunDirectFieldCall(cpu, pc, 0x0085ecdbu, 3u,
                    steps, cap, write_epoch, dynamic_epoch, result, RunBattleSecondUploadJsl);
                if (queued == DIRECT_FIELD_CALL_FINISHED)
                    return true;
                if (queued == DIRECT_FIELD_CALL_HANDOFF && *pc == queue &&
                    !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleQueueHookOwned) &&
                    RunDirectBattleQueueSearch(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)) {
                    return true;
                }
                if (ResumeDirectSecondBattleQueue(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            }
#endif
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
#else
            return false;
#endif
        }
        if (*pc != 0x0081cc96u)
            return false;
        if (RunDirectPartyCommandTileStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        const uint32_t draw = 0x0081ccacu;
        if (*pc != draw || cpu->PB != 0x81u || cpu->DB != 0x97u ||
            !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
            return false;
        const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81be58u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != site)
            return false;
        if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompCommandTileHookOwned))
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
    }
    return false;
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
typedef int (*DirectAccountedSpan)(Interp816 *, CpuState *, uint32_t, uint8_t,
    uint64_t, uint64_t, unsigned, long *);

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
    return Lufia2DecompRunCursorPixelSpan(registers, cpu, site, opcode, Lufia2SpanAccountInstruction);
}

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool PanelVerticalSlideCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || cpu->DB != 0x83u || stack < 0x1fe6u || stack > 0x1fecu ||
        cpu->ram[stack + 1u] != 0x9au || cpu->ram[stack + 2u] != 0x8au)
        return false;
    switch (stack) {
    case 0x1fe6u:
        return cpu->ram[0x1fe9u] == 0xf8u && cpu->ram[0x1feau] == 0x89u &&
            cpu->ram[0x1febu] == 0xb0u && cpu->ram[0x1fecu] == 0x9cu &&
            cpu->ram[0x1fedu] == 0x02u && cpu->ram[0x1feeu] == 0xacu;
    case 0x1fe8u:
        return cpu->ram[0x1febu] == 0xd0u && cpu->ram[0x1fecu] == 0x92u &&
            cpu->ram[0x1fedu] == 0x15u && cpu->ram[0x1feeu] == 0xacu &&
            cpu->ram[0x1fefu] == 0x70u && cpu->ram[0x1ff0u] == 0xabu;
    case 0x1feau:
    case 0x1fecu:
        return cpu->ram[stack + 3u] == 0xf8u && cpu->ram[stack + 4u] == 0x89u &&
            cpu->ram[stack + 5u] == (stack == 0x1fecu ? 0x0au : 0xc2u) &&
            cpu->ram[stack + 6u] == 0x9fu;
    default:
        return false;
    }
}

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
    const uint16_t stack = cpu->S;
    if (*pc != 0x828b06u || !PanelVerticalSlideCaller(cpu, stack) || cpu->PB != 0x82u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || interp_owner_crossed(stack + 2u))
        return false;
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x868b55u)
            return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        const bool moving = site >= 0x828a75u && site <= 0x828a9bu;
        const bool correction = site >= 0x828ad8u && site <= 0x828ae8u;
        const bool frame = site >= 0x828afau && site <= 0x828b06u;
        if ((!moving && !correction && !frame) || cpu->S < stack ||
            cpu->S > stack + 2u || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu || opcode == 0x6bu ||
            (opcode == 0x20u && site != 0x828a7eu && site != 0x828a98u) ||
            (opcode == 0x22u && site != 0x828b02u) ||
            (opcode == 0x60u && (cpu->S + 2u > stack + 2u || interp_owner_crossed(cpu->S + 2u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectCursorSlideSpan);
    }
    return true;
}
#endif

static bool PanelHorizontalSlideCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || cpu->DB != 0x83u ||
        (stack != 0x1fecu && stack != 0x1feeu && stack != 0x1ff0u) ||
        cpu->ram[stack + 1u] != 0xd5u || cpu->ram[stack + 2u] != 0x8au)
        return false;
    if (stack == 0x1feeu)
        return cpu->ram[0x1ff1u] == 0xe8u && cpu->ram[0x1ff2u] == 0xa7u &&
            cpu->ram[0x1ff3u] == 0x5du && cpu->ram[0x1ff4u] == 0xa6u &&
            cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
    if (stack == 0x1ff0u)
        return cpu->ram[0x1ff3u] == 0xe2u && cpu->ram[0x1ff4u] == 0xb6u &&
            cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
    return cpu->ram[0x1fefu] == 0xf8u && cpu->ram[0x1ff0u] == 0x89u &&
        cpu->ram[0x1ff1u] == 0x0au && cpu->ram[0x1ff2u] == 0x9fu &&
        ((cpu->ram[0x1ff3u] == 0x7eu && cpu->ram[0x1ff4u] == 0xb6u) ||
         (cpu->ram[0x1ff3u] == 0x00u && cpu->ram[0x1ff4u] == 0xb3u));
}

static bool ResumeDirectHorizontalMenuSlide(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x828b06u || !cpu->ram || cpu->PB != 0x82u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D || interp_owner_crossed(stack + 2u))
        return false;
    const bool shop = cpu->DB == 0x87u && (stack == 0x1fedu || stack == 0x1fefu) &&
        cpu->ram[stack + 1u] == 0xd5u && cpu->ram[stack + 2u] == 0x8au &&
        (stack == 0x1fedu || (cpu->ram[0x1ff2u] == 0x9cu && cpu->ram[0x1ff3u] == 0xdbu &&
         cpu->ram[0x1ff4u] == 0x02u && cpu->ram[0x1ff5u] == 0xdbu));
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    const bool panel = PanelHorizontalSlideCaller(cpu, stack);
#else
    const bool panel = false;
#endif
    if (!shop && !panel)
        return false;

    for (;;) {
        const uint32_t site = *pc;
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if (panel && site == 0x868b55u)
            return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
#endif
        if (shop && (site == 0x828aafu || site == 0x828ad3u)) {
            const uint32_t target = site == 0x828aafu ? 0x828ae9u : 0x828afau;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x828ad3u && *pc == 0x868b48u &&
                cpu->S == stack - 10u &&
                cpu->ram[cpu->S + 1u] == 0x6eu && cpu->ram[cpu->S + 2u] == 0x8bu &&
                Lufia2DecompStackLongReturn(cpu->ram + stack - 2u) == 0x828b05u)
                return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x828ad3u && *pc == 0x868b55u)
                return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
#endif
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        const bool returning = site == 0x828b06u && cpu->S == stack;
        const bool moving = site >= 0x828aa6u && site <= 0x828ad6u && cpu->S == stack + 2u;
        const bool correction = panel && site >= 0x828ae9u && site <= 0x828af9u && cpu->S == stack;
        const bool frame = panel && site >= 0x828afau && site < 0x828b06u && cpu->S == stack;
        if ((!returning && !moving && !correction && !frame) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;

        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (opcode == 0x60u && !returning && (!correction || site != 0x828af9u)) ||
            (opcode == 0x20u && (!panel || (site != 0x828aafu && site != 0x828ad3u))) ||
            (opcode == 0x22u && (!frame || site != 0x828b02u)) ||
            opcode == 0xfcu || opcode == 0x6bu || opcode == 0x40u)
            return false;
        DirectAccountedSpan batch = RunDirectMenuCursorPixel;
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if (panel)
            batch = RunDirectCursorSlideSpan;
#endif
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, batch);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}
#endif

static bool ResumeDirectShopQuantityLimit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x82faf4u || cpu->S != 0x1fefu || cpu->PB != 0x82u ||
        cpu->DB != 0x87u || cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff0u] != 0xd4u || cpu->ram[0x1ff1u] != 0xe3u ||
        cpu->ram[0x1ff2u] != 0xf0u || cpu->ram[0x1ff3u] != 0xdau)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target;
        unsigned frame_size = 2u;
        switch (site) {
        case 0x82e3ccu: target = 0x82fb1fu; frame_size = 3u; break;
        case 0x82e3d2u: target = 0x82faf4u; break;
        case 0x82e42fu: target = 0x828c85u; break;
        case 0x82daf1u: target = 0x82dc69u; break;
        case 0x82daaau: target = 0x828704u; break;
        case 0x82daafu: target = 0x828b08u; break;
        default: target = 0u; break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x82daaau && *pc == 0x868b48u &&
                cpu->S == 0x1fe5u && cpu->ram[0x1fe6u] == 0x6eu && cpu->ram[0x1fe7u] == 0x8bu)
                return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
            if (child != DIRECT_FIELD_CALL_DECLINED || site != 0x82e3d2u)
                return false;
        }
        const bool returning = site == 0x82fb01u || site == 0x82fb03u ||
            site == 0x82e432u || site == 0x82daf4u;
        const bool within_list = (site >= 0x82faf4u && site < 0x82fb04u) ||
            (site >= 0x82e3c5u && site < 0x82e432u) || (site >= 0x82daaau && site < 0x82dab2u);
        if ((!within_list && !returning) || (returning && (cpu->S > 0x1ffdu ||
             interp_owner_crossed(cpu->S + 2u))) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (returning && opcode != 0x60u) || (opcode == 0x60u && !returning) ||
            (opcode == 0x20u && site != 0x82e3d2u) ||
            opcode == 0x22u || opcode == 0xfcu || opcode == 0x6bu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
static bool ResumeDirectNameEntryLayerReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
static bool ResumeDirectSaveLayerReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
static bool ResumeDirectNameEntryFieldReturn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool PaletteCounterCaller(const CpuState *);

static bool PaletteGridCaller(const CpuState *cpu) {
    return cpu->S >= 0x1ff2u && cpu->S <= 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0xa3u && cpu->ram[0x1ff6u] == 0x80u &&
        cpu->ram[0x1ff7u] == 0x8eu && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

static bool EquipmentPaletteWaitCaller(const CpuState *cpu) {
    return cpu->S >= 0x1fe6u && cpu->S <= 0x1fe8u &&
        cpu->ram[0x1fe9u] == 0x67u && cpu->ram[0x1feau] == 0x80u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1febu) == 0x868ff4u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x829af9u &&
        cpu->ram[0x1ff1u] == 0x4fu && cpu->ram[0x1ff2u] == 0xb8u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

static bool PaletteRedrawWaitCaller(const CpuState *cpu) {
    return cpu->S >= 0x1feau && cpu->S <= 0x1fecu &&
        cpu->ram[0x1fedu] == 0x67u && cpu->ram[0x1feeu] == 0x80u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fefu) == 0x868ff4u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff2u) == 0x829af9u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

static bool IsPaletteRedrawSite(uint32_t site) {
    return (site >= 0x8289a4u && site <= 0x8289bbu) ||
        (site >= 0x868cdau && site <= 0x868cf4u) ||
        (site >= 0x868e79u && site <= 0x868eafu) ||
        (site >= 0x82a432u && site <= 0x82a43eu) ||
        (site >= 0x8ee751u && site <= 0x8ee7bfu) ||
        (site >= 0x8293cfu && site <= 0x8293f5u) ||
        (site >= 0x829a8fu && site <= 0x829a96u) ||
        (site >= 0x829ae0u && site <= 0x829af6u);
}
static bool ResumeMapReloadDecompression(CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);

static int RunDirectPaletteCounterSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    long tail_steps;
    int cycles = 0;
    switch (site) {
    case 0x8690ccu: case 0x8690f2u: case 0x869105u: case 0x869150u:
        cycles = Lufia2DecompRunForwardBlockMove(registers, cpu, site, opcode, dynamic_epoch,
            write_epoch, room, &tail_steps);
        break;
    case 0x86911fu: case 0x869121u: case 0x869130u:
        if (room >= (site == 0x86911fu ? 7u : site == 0x869121u ? 6u : 17u))
            cycles = Lufia2DecompRunMenuSlotPaletteSetup(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x869153u: case 0x869162u:
        if (room >= (site == 0x869153u ? 8u : 2u))
            cycles = Lufia2DecompRunMenuSlotPaletteAdvance(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x8280a5u:
        if (room >= 5u)
            cycles = Lufia2DecompRunMenuTileBlockStart(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x8280b0u: case 0x8280bdu: case 0x8280c9u:
        if (room >= (site == 0x8280bdu ? 8u : site == 0x8280b0u ? 2u : 1u))
            cycles = Lufia2DecompRunMenuTileBlockRow(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x8280b3u:
        if (room >= 6u)
            cycles = Lufia2DecompRunMenuTileBlock(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch);
        if (cycles)
            *steps = 5;
        return cycles;
    default:
        if (site >= 0x828069u && site <= 0x8280a4u)
            return Lufia2DecompRunBank82Span(registers, cpu, site, opcode, dynamic_epoch,
                write_epoch, room, steps);
        if (site >= 0x868ff6u && site <= 0x869021u)
            return Lufia2DecompRunMenuImageCopyFrame(registers, cpu, site, opcode, dynamic_epoch,
                write_epoch, room, steps);
        if (site >= 0x868cdau && site <= 0x868cf4u)
            return Lufia2DecompRunSpriteSetTableSpan(registers, cpu, site, opcode, dynamic_epoch,
                write_epoch, room, steps);
        if ((site >= 0x868f6fu && site <= 0x868ff5u) || (site >= 0x828044u && site <= 0x828068u) ||
            IsPaletteRedrawSite(site))
            return Lufia2RunNativeContinuation(registers, cpu, site, dynamic_epoch,
                write_epoch, true, room, steps);
        break;
    }
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static bool RunDirectPaletteCounterChild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        const bool palette = (site >= 0x8690c0u && site <= 0x8690d2u) ||
            (site >= 0x8690e6u && site <= 0x86910bu) ||
            (site >= 0x86911fu && site <= 0x869162u);
        const bool grid = site >= 0x828069u && site <= 0x8280c9u;
        const bool grid_wait = site >= 0x8293c2u && site <= 0x8293ceu;
        const bool medium_setup = (site >= 0x868f45u && site <= 0x868f53u) ||
            (site >= 0x808e9du && site < 0x808eefu);
        if (site >= 0x808eefu && site <= 0x808f92u) {
            if (ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x868f57u)
                return false;
            continue;
        }
        const bool staged_upload = (site >= 0x868f2du && site <= 0x868f44u) ||
            (site >= 0x868f57u && site <= 0x868f6eu);
        const bool images = staged_upload || (site >= 0x868f6fu && site <= 0x869021u) ||
            (site >= 0x828044u && site <= 0x828068u) || site == 0x86057du || site == 0x860580u;
        if (grid_wait) {
            if (cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->ram)
                return false;
            const bool image_caller = cpu->S >= 0x1feeu && cpu->S <= 0x1ff0u &&
                cpu->ram[0x1ff1u] == 0x67u && cpu->ram[0x1ff2u] == 0x80u &&
                PaletteCounterCaller(cpu);
            if (!PaletteGridCaller(cpu) && !image_caller &&
                !PaletteRedrawWaitCaller(cpu) && !EquipmentPaletteWaitCaller(cpu))
                return false;
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            if (site <= 0x8293c4u && RunDirectFieldHook(cpu, pc, steps, write_epoch,
                    dynamic_epoch, Lufia2DecompMenuWaitSaveHookOwned))
                continue;
#endif
            if (site == 0x8293c6u || site == 0x8293c8u || site == 0x8293cau) {
                if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, MenuWorldWaitHookOwned))
                    return false;
                continue;
            }
            if (site >= 0x8293ccu) {
                if (RunDirectFrameWaitReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x8280a4u && cpu->S == 0x1ff6u)
                    continue;
                return false;
            }
        }
        const bool redraw = IsPaletteRedrawSite(site);
        if ((!palette && !grid && !grid_wait && !images && !medium_setup && !redraw) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x22u && site != 0x868ff1u && site != 0x868f40u &&
                site != 0x868f53u && site != 0x868f6au && site != 0x8289b0u &&
                site != 0x829a92u && site != 0x82a43au && site != 0x8293d6u && site != 0x829af6u) ||
            (opcode == 0x20u && site != 0x828080u && site != 0x8280a1u && site != 0x828065u &&
                site != 0x868fa2u && site != 0x868fb5u && site != 0x868fc8u && site != 0x869009u &&
                site != 0x829a8fu && site != 0x829a96u && site != 0x82a43eu && site != 0x829ae9u) ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectPaletteCounterSpan);
    }
    return true;
}

static bool PaletteCounterCaller(const CpuState *cpu) {
    const uint32_t palette_caller = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff3u);
    const uint32_t menu_caller = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
    if (Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    return (palette_caller == 0x868f43u && menu_caller == 0x829a69u) ||
           (palette_caller == 0x868f6du && menu_caller == 0x829a6du) ||
           (palette_caller == 0x868ff4u && menu_caller == 0x829a71u);
}

static bool ResumeDirectPaletteCounterCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x828068u || !cpu->ram || cpu->PB != 0x82u || cpu->DB != 0x83u ||
        cpu->S != 0x1ff2u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !PaletteCounterCaller(cpu))
        return false;
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target = 0u;
        uint8_t call_frame = 3u;
        switch (site) {
        case 0x829a6au: target = 0x868f45u; break;
        case 0x829a6eu: target = 0x868f6fu; break;
        case 0x829a72u: target = 0x8690c0u; break;
        case 0x829a76u: target = 0x8690e6u; break;
        case 0x829a7au: target = 0x8690f9u; break;
        case 0x829a7eu: target = 0x86911fu; break;
        case 0x829a8cu: target = 0x828069u; call_frame = 2u; break;
        case 0x829a8fu: target = 0x8289a4u; call_frame = 2u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, call_frame,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && site >= 0x829a6au && site <= 0x829a8cu) {
                if (RunDirectPaletteCounterChild(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == site + call_frame + 1u && cpu->S == 0x1ff8u)
                    continue;
            }
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = 0x82u;
            continue;
        }
        const bool returning = site == 0x828068u || site == 0x868f44u ||
            site == 0x868f6eu || site == 0x868ff5u;
        const bool row_setup = site >= 0x829a82u && site < 0x829a8cu;
        if ((!returning && !row_setup) ||
            (returning && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (returning && opcode != 0x6bu) ||
            (row_setup && opcode != 0xa9u && opcode != 0xa2u &&
             opcode != 0x85u && opcode != 0x86u && opcode != 0x8eu))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool ResumeDirectPaletteUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || cpu->S != 0x1ff5u || cpu->PB != 0x86u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
    if ((*pc != 0x868f2du || caller != 0x829a69u) &&
        (*pc != 0x868f57u || caller != 0x829a6du))
        return false;
    return RunDirectPaletteCounterChild(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
void Lufia2SoundMenuCorrectTarget(CpuState *, uint32_t);

static bool PalettePanelDispatchHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x82803du && hook == Lufia2SoundMenuCorrectTarget;
}

static int RunDirectPalettePanelSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (site == 0x8690ccu || (site >= 0x86911fu && site <= 0x869164u))
        return RunDirectPaletteCounterSpan(registers, cpu, site, opcode, dynamic_epoch,
            write_epoch, room, steps);
    return Lufia2RunNativeContinuation(registers, cpu, site, dynamic_epoch,
        write_epoch, true, room, steps);
}

static bool MenuWindowCounterCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || cpu->DB != 0x83u ||
        (stack != 0x1ff0u && stack != 0x1ff2u) ||
        cpu->ram[0x1ff5u] != 0xb3u || cpu->ram[0x1ff6u] != 0xa4u ||
        cpu->ram[0x1ff7u] != 0x98u || cpu->ram[0x1ff8u] != 0x9au ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    if (stack == 0x1ff0u)
        return cpu->ram[0x1ff1u] == 0x97u && cpu->ram[0x1ff2u] == 0x99u &&
            cpu->ram[0x1ff3u] == 0xb3u && cpu->ram[0x1ff4u] == 0xb6u;
    return (cpu->ram[0x1ff3u] == 0xc4u && cpu->ram[0x1ff4u] == 0xb6u) ||
        (cpu->ram[0x1ff3u] == 0x06u && cpu->ram[0x1ff4u] == 0xa7u);
}

static bool ResumeDirectPalettePanel(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->ram ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const bool window = *pc == 0x82810bu && MenuWindowCounterCaller(cpu, cpu->S);
    const bool options_entry = *pc == 0x82bf1fu || *pc == 0x82bf23u ||
        *pc == 0x82bf4fu || *pc == 0x82bf66u || *pc == 0x82bf72u;
    const bool options = options_entry && cpu->S == 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u &&
        cpu->ram[0x1ff7u] == 0x98u && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
    if (!window && !options && (*pc != 0x828068u || cpu->S != 0x1feeu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fefu) != 0x868ff4u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff2u) != 0x829af9u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u))
        return false;
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
        if ((window || options) && (site == 0x828b0cu || site == 0x828b1cu))
            return RunDirectMenuInputResume(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if ((window || options) && site == 0x828b36u)
            return RunDirectMenuRedraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
        if (window && site == 0x828b06u)
            return ResumeDirectHorizontalMenuSlide(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
        if (site == 0x868b55u)
            return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (options && site == 0x868b48u)
            return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (options && (site == 0x82bf23u || site == 0x82bf72u)) {
            if (!DirectFieldBoundaryReady(cpu, site, 3u, *steps, cap))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, site);
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x20u, 3u, &offset);
            const uint16_t target = site == 0x82bf23u ? 0xa023u : 0x838fu;
            if (!cart || BoundarySkipsInstruction(&registers) ||
                (cart->rom[offset + 1u] | (uint16_t)cart->rom[offset + 2u] << 8) != target)
                return false;
            RunDirectAccountedSpan(cpu, &registers, pc, 0x20u, steps, cap,
                write_epoch, dynamic_epoch, NULL);
            continue;
        }
        if (options && site >= 0x8293c2u && site <= 0x8293ceu) {
            const unsigned saved_bytes = site == 0x8293c3u || site == 0x8293cdu
                ? 1u : (site >= 0x8293c4u && site <= 0x8293ccu ? 2u : 0u);
            const uint16_t stack = cpu->S + saved_bytes;
            if (cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag ||
                (stack != 0x1feeu && stack != 0x1ff0u) ||
                cpu->ram[stack + 1u] != 0xb3u || cpu->ram[stack + 2u] != 0x83u)
                return false;
            if (site >= 0x8293ccu) {
                if (RunDirectFrameWaitReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == site)
                    return false;
                continue;
            }
            bool (*owns_hook)(uint32_t, InterpPreOpcodeHook) = site <= 0x8293c4u
                ? Lufia2DecompMenuWaitSaveHookOwned : MenuWorldWaitHookOwned;
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook))
                continue;
            if (!DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap, owns_hook))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, site);
            uint8_t opcode;
            if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode))
                return false;
            RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
            continue;
        }
        const bool option_row = options && ((site >= 0x82bf1fu && site <= 0x82bfbeu) ||
            (site >= 0x82a023u && site <= 0x82a0e2u) ||
            (site >= 0x82838fu && site <= 0x82841du) ||
            (site >= 0x868b32u && site <= 0x868b54u) ||
            site == 0x828b08u || site == 0x828b0au);
        const bool option_sound = options && ((site >= 0x80953bu && site <= 0x809553u) ||
            (site >= 0x809623u && site <= 0x809633u) ||
            (site >= 0x8099fdu && site <= 0x809a33u));
        const bool panel =
            (site >= 0x829afau && site <= 0x829b50u) ||
            (site >= 0x8690c0u && site <= 0x8690d2u) ||
            (site >= 0x86911fu && site <= 0x869164u) ||
            (site >= 0x829214u && site <= 0x82922cu) ||
            (site >= 0x82810eu && site <= 0x828258u) ||
            (site >= 0x828000u && site <= 0x828043u) ||
            (site >= 0x8288cbu && site <= 0x82897cu) ||
            (site >= 0x82c5afu && site <= 0x82c5f2u) ||
            (site >= 0x82a318u && site <= 0x82a431u) ||
            (site >= 0x8294c0u && site <= 0x82950du) ||
            (site >= 0x808878u && site <= 0x808e15u) ||
            (site >= 0x8293f6u && site <= 0x82942eu) ||
            (site >= 0x82999bu && site <= 0x8299f2u) ||
            (site >= 0x828704u && site <= 0x82871fu) ||
            (site >= 0x868bcfu && site <= 0x868d46u) ||
            (site >= 0x868b1cu && site <= 0x868b2au) ||
            site == 0x828068u || site == 0x868ff5u;
        const bool window_caller = window && ((site >= 0x82810bu && site <= 0x82810du) ||
            site == 0x828b08u ||
            site == 0x828b0au || (site >= 0x82a707u && site <= 0x82a710u) ||
            (site >= 0x82a4b4u && site <= 0x82a4bdu) ||
            (site >= 0x82a441u && site <= 0x82a443u) ||
            (site >= 0x8ee710u && site <= 0x8ee750u) ||
            (site >= 0x829998u && site <= 0x82999au) ||
            (site >= 0x82b685u && site <= 0x82b6e0u) ||
            (site >= 0x829246u && site <= 0x829282u) ||
            (site >= 0x8289fau && site <= 0x828afcu));
        const uint16_t stack_limit = window ? 0x1ff6u : 0x1ff4u;
        if ((!panel && !window_caller && !option_row && !option_sound) ||
            cpu->S < 0x1f80u || cpu->S > stack_limit ||
            !DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap,
                option_sound ? Lufia2DecompSoundBoundaryHookOwned : PalettePanelDispatchHookOwned))
            return false;
        if (option_sound && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompSoundBoundaryHookOwned))
            continue;
        if (site == 0x82803du && SchedulerWaitHasHook(site, PalettePanelDispatchHookOwned))
            Lufia2SoundMenuCorrectTarget(cpu, site);
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        if (site == 0x808922u && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                MenuWindowNumberHookOwned))
            continue;
#endif
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S + 2u > stack_limit || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > stack_limit || interp_owner_crossed(cpu->S + 3u))))
            return false;
        DirectAccountedSpan span = RunDirectPalettePanelSpan;
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
        if (window && site >= 0x828aa6u && site <= 0x828ad6u)
            span = RunDirectCursorSlideSpan;
#endif
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, span);
    }
    return true;
}
#endif

static bool SaveSelectionUploadCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || !((stack == 0x1ff4u && cpu->DB == 0x83u) ||
                       (stack == 0x1fedu && cpu->DB == 0x87u)))
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    const uint32_t upload_return = Lufia2DecompStackLongReturn(saved);
    const uint32_t menu_return = Lufia2DecompStackLongReturn(saved + 3u);
    const uint16_t title_return = saved[6] | (uint16_t)saved[7] << 8;
    return title_return == (stack == 0x1ff4u ? 0xe75fu : 0xe78fu) &&
        (((upload_return == 0x868ec6u || upload_return == 0x868eefu) &&
          menu_return == 0x82e8f1u) ||
         (upload_return == 0x868f43u && menu_return == 0x82e8f5u) ||
         (upload_return == 0x868f6du && menu_return == 0x82e8f9u));
}

static bool SaveSelectionGridCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || !((stack == 0x1ffau && cpu->DB == 0x83u) ||
                       (stack == 0x1ff3u && cpu->DB == 0x87u)))
        return false;
    const uint16_t caller = cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8;
    return caller == (stack == 0x1ffau ? 0xe76cu : 0xe798u);
}

static bool EquipmentLayerCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || cpu->DB != 0x83u || stack != 0x1ff0u)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    return saved[0] == 0x4cu && saved[1] == 0xb8u &&
        saved[2] == 0xe3u && saved[3] == 0xb7u &&
        saved[4] == 0xb3u && saved[5] == 0xa4u &&
        saved[6] == 0x98u && saved[7] == 0x9au &&
        Lufia2DecompStackLongReturn(saved + 8u) == 0x8eb014u;
}

static bool ResumeDirectEquipmentLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        interp_owner_crossed(cpu->S + 2u) || !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x82b84du || !DirectFieldBoundaryReady(cpu, *pc, 3u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, *pc);
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x20u, 3u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0xe0u || cart->rom[offset + 2u] != 0x9au ||
        BoundarySkipsInstruction(&registers))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x20u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return *pc == 0x829ae0u &&
        RunDirectPaletteCounterChild(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool MenuMapReloadCaller(const CpuState *cpu, uint16_t stack) {
    return cpu->ram && cpu->DB == 0x83u && stack == 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0x6bu && cpu->ram[0x1ff6u] == 0xa4u &&
        cpu->ram[0x1ff7u] == 0x98u && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

static bool ResumeDirectMenuMapReload(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool StatusLayerCaller(const CpuState *cpu, uint16_t stack) {
    return cpu->ram && cpu->DB == 0x83u && stack == 0x1ff2u &&
        cpu->ram[0x1ff3u] == 0xd7u && cpu->ram[0x1ff4u] == 0xb7u &&
        cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u &&
        cpu->ram[0x1ff7u] == 0x98u && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

static bool ResumeDirectStatusLayer(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ResumeDirectMenuCounterCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if (*pc == 0x82810bu || (*pc == 0x828068u && cpu->S == 0x1feeu && cpu->DB == 0x83u))
        return ResumeDirectPalettePanel(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
    if (*pc == 0x8280a4u && cpu->ram && cpu->PB == 0x82u && cpu->DB == 0x83u &&
        cpu->S == 0x1ff6u && cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        cpu->ram[0x1ff7u] == 0x8eu && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u)
        return RunDirectPaletteCounterChild(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x828068u && cpu->DB == 0x83u && cpu->S == 0x1ff2u)
        return ResumeDirectPaletteCounterCaller(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result);
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    if (*pc == 0x8283b4u && StatusLayerCaller(cpu, cpu->S))
        return ResumeDirectStatusLayer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
    if (*pc == 0x8283b4u && MenuMapReloadCaller(cpu, cpu->S))
        return ResumeDirectMenuMapReload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (*pc == 0x8283b4u && EquipmentLayerCaller(cpu, cpu->S))
        return ResumeDirectEquipmentLayerReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (*pc == 0x8283b4u) {
        return ResumeDirectSaveLayerReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
               ResumeDirectNameEntryLayerReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    if (*pc == 0x82e8c6u)
        return ResumeDirectNameEntryFieldReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result);
#endif
    const bool save_selection = *pc == 0x828068u && SaveSelectionUploadCaller(cpu, cpu->S);
    if (!cpu->ram || (cpu->DB != 0x87u && !save_selection) || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D)
        return false;
    const bool nested_menu = *pc == 0x828068u && cpu->S == 0x1fedu &&
        (Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868ec6u ||
         Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868eefu ||
         Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868f43u);
    const bool erase_fade = *pc == 0x82f00cu && cpu->S == 0x1fedu &&
        cpu->ram[0x1feeu] == 0x42u && cpu->ram[0x1fefu] == 0xebu;
    bool select_graphics = false;
    if (*pc == 0x828068u && cpu->S == 0x1fe9u) {
        const uint32_t saved_return = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
        select_graphics = saved_return == 0x868103u || saved_return == 0x86812cu || saved_return == 0x868155u;
    }
    if (!nested_menu && !erase_fade && !select_graphics && !save_selection &&
        ((*pc != 0x828068u && *pc != 0x8280a4u) || cpu->S != 0x1ff1u))
        return false;
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target = 0u;
        uint8_t call_frame = 3u;
        switch (site) {
        case 0x868025u: case 0x868028u: case 0x86802bu:
            if (select_graphics) {
                target = site == 0x868025u ? 0x868157u :
                    site == 0x868028u ? 0x86817au : 0x8681d0u;
                call_frame = 2u;
            }
            break;
        case 0x86802eu:
            if (select_graphics)
                target = 0x868dbbu;
            break;
        case 0x868112u: case 0x86813bu:
            if (select_graphics)
                target = 0x808e9du;
            break;
        case 0x868129u: case 0x868152u:
            if (select_graphics)
                target = 0x828044u;
            break;
        case 0x868ed5u: target = 0x808e9du; break;
        case 0x82f009u:
            if (erase_fade) { target = 0x8293c2u; call_frame = 2u; }
            break;
        case 0x82f011u:
            if (erase_fade) { target = 0x82838fu; call_frame = 2u; }
            break;
        case 0x868eecu: target = 0x828044u; break;
        case 0x82e8f2u: if (save_selection) target = 0x868f1bu; break;
        case 0x82e8f6u: if (save_selection) target = 0x868f45u; break;
        case 0x82e8fau: if (save_selection) target = 0x8690c0u; break;
        case 0x82e8feu: if (save_selection) target = 0x8690e6u; break;
        case 0x82e902u: if (save_selection) target = 0x8690f9u; break;
        case 0x82e90au: if (save_selection) { target = 0x8289a4u; call_frame = 2u; } break;
        case 0x82e90du: if (save_selection) target = 0x868e79u; break;
        case 0x82e760u: if (save_selection) target = 0x8ee6eau; break;
        case 0x82e76au: if (save_selection) { target = 0x828069u; call_frame = 2u; } break;
        case 0x82e796u: if (save_selection) { target = 0x828069u; call_frame = 2u; } break;
        case 0x82d6c2u: target = 0x868f1bu; break;
        case 0x82d6c6u: target = 0x868f45u; break;
        case 0x82d6cau: target = 0x868f6fu; break;
        case 0x82d6ceu: target = 0x8690c0u; break;
        case 0x82d6d2u: target = 0x8690e6u; break;
        case 0x82d6d6u: target = 0x8690f9u; break;
        case 0x82d6dau: target = 0x86911fu; break;
        case 0x82d6ebu: target = 0x8293cfu; call_frame = 2u; break;
        case 0x82d6eeu: target = 0x8289a4u; call_frame = 2u; break;
        case 0x82d6f1u: target = 0x868e79u; break;
        case 0x82d6f5u: target = 0x82da8fu; call_frame = 2u; break;
        case 0x82d71du: target = 0x8299f3u; call_frame = 2u; break;
        case 0x82daa1u: target = 0x82d721u; call_frame = 2u; break;
        case 0x82daa4u: target = 0x82d749u; call_frame = 2u; break;
        case 0x82daa7u: target = 0x82dad8u; call_frame = 2u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, call_frame,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x82daa7u && *pc == 0x82faf4u)
                return ResumeDirectShopQuantityLimit(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            if (child == DIRECT_FIELD_CALL_HANDOFF && select_graphics &&
                (*pc == 0x868b4cu || *pc == 0x868b4eu))
                return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x82f009u) {
                while (*pc >= 0x8293c2u && *pc <= 0x8293c6u) {
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
                    if (*pc <= 0x8293c4u && RunDirectFieldHook(cpu, pc, steps, write_epoch,
                            dynamic_epoch, Lufia2DecompMenuWaitSaveHookOwned)) {
                        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                            return true;
                        continue;
                    }
#endif
                    if (*pc != 0x8293c6u || !RunDirectFieldHook(cpu, pc, steps, write_epoch,
                            dynamic_epoch, MenuWorldWaitHookOwned))
                        return false;
                    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                        return true;
                }
            }
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        const bool short_return = site == 0x8280a4u ||
            (site == 0x82e916u && save_selection) ||
            (site == 0x868156u && select_graphics && cpu->S == 0x1fecu &&
             cpu->ram[0x1fedu] == 0x24u && cpu->ram[0x1feeu] == 0x80u) ||
            (site == 0x868032u && select_graphics && cpu->S == 0x1feeu) ||
            (site == 0x82d720u && cpu->S == 0x1ff3u &&
             cpu->ram[0x1ff4u] == 0xa0u && cpu->ram[0x1ff5u] == 0xdau);
        const bool long_return = site == 0x828068u || site == 0x868ef0u ||
            site == 0x868f44u || site == 0x868f6eu || site == 0x868ff5u;
        const bool setup = (site >= 0x868ec7u && site < 0x868ed5u) ||
            (site >= 0x868ed9u && site < 0x868eecu) ||
            (site >= 0x82d6deu && site < 0x82d6ebu) || site == 0x82d71bu ||
            (select_graphics && ((site >= 0x868104u && site < 0x868112u) ||
             (site >= 0x868116u && site < 0x868129u) ||
             (site >= 0x86812du && site < 0x86813bu) ||
             (site >= 0x86813fu && site < 0x868152u)));
        const bool selection_setup = save_selection &&
            ((site >= 0x82e906u && site < 0x82e90au) || (site >= 0x82e911u && site < 0x82e916u) ||
             (site >= 0x82e764u && site < 0x82e76au) || (site >= 0x82e790u && site < 0x82e796u));
        const unsigned pulls = long_return ? 3u : short_return ? 2u : 0u;
        const uint8_t fade_opcode = !erase_fade ? 0u :
            site == 0x82f00cu ? 0xadu : site == 0x82f00fu ? 0xd0u : 0u;
        if ((!pulls && !setup && !selection_setup && !fade_opcode) || (pulls && (cpu->S > 0x1fffu - pulls ||
             interp_owner_crossed(cpu->S + pulls))) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (pulls && opcode != (long_return ? 0x6bu : 0x60u)) ||
            (fade_opcode && opcode != fade_opcode) ||
            (!pulls && !fade_opcode && opcode != 0xa9u && opcode != 0x85u &&
                opcode != 0xa2u && opcode != 0x86u &&
             !(selection_setup && (opcode == 0x8du || opcode == 0x8eu))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
static bool ResumeDirectShopChoice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x82db35u || cpu->S != 0x1ff3u || cpu->DB != 0x87u ||
        (uint8_t)cpu->A != 1u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff4u) != 0xf7db02u)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target;
        switch (site) {
        case 0x82db32u: target = 0x828b08u; break;
        case 0x82db6fu: target = 0x82dc10u; break;
        case 0x82dbedu: target = 0x828c43u; break;
        default: target = 0u; break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x82db32u && *pc == 0x868b48u &&
                cpu->S == 0x1fe7u && cpu->ram[0x1fe8u] == 0x6eu && cpu->ram[0x1fe9u] == 0x8bu &&
                Lufia2DecompStackLongReturn(cpu->ram + 0x1fefu) == 0x828b3fu)
                return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        if (((site < 0x82db35u || site > 0x82db75u) && (site < 0x82dbf0u || site >= 0x82dc10u)) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x6bu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool ResumeDirectMenuNameEntryChoice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x82ec0du && *pc != 0x82ec53u) || !cpu->ram || cpu->S != 0x1ff6u ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff7u] != 0x5bu ||
        cpu->ram[0x1ff8u] != 0xe9u || cpu->ram[0x1ff9u] != 0xbfu ||
        cpu->ram[0x1ffau] != 0xe8u)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target;
        unsigned frame_size = 2u;
        switch (site) {
        case 0x82ec0au: target = 0x828b08u; break;
        case 0x82ec2bu: target = 0x80953bu; frame_size = 3u; break;
        case 0x82ec37u: target = 0x82f5afu; break;
        case 0x82ec3au: target = 0x82f523u; break;
        case 0x82ec3fu: target = 0x82ecafu; break;
        case 0x82ec4bu: target = 0x80953bu; frame_size = 3u; break;
        case 0x82ec4fu: target = 0x868b32u; frame_size = 3u; break;
        default: target = 0u; break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = 0x82u;
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b48u &&
                (site == 0x82ec0au ||
                 (site == 0x82ec4fu && cpu->S == 0x1fe8u &&
                  cpu->ram[0x1fe9u] == 0x6eu && cpu->ram[0x1feau] == 0x8bu)))
                return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        if (site < 0x82ec08u || site > 0x82ec53u || cpu->S != 0x1ff6u ||
            (site == 0x82ec0du && (uint8_t)cpu->A != 2u && (uint8_t)cpu->A != 8u) ||
            (site == 0x82ec53u && interp_owner_crossed(cpu->S + 2u)) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x40u || (opcode == 0x60u && site != 0x82ec53u) ||
            opcode == 0x6bu || opcode == 0xfcu || opcode == 0x6cu || opcode == 0x7cu || opcode == 0xdcu)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool RunDirectNameEntryCounterWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x8293c8u && *pc != 0x8293cau) || cpu != &g_cpu || !cpu->ram ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->emulation || !g_snes || g_snes->ram != cpu->ram ||
        g_snes->inNmi || g_snes->inIrq || g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 || s_interp_bounce_owner_depth ||
        s_lle_unwind_active || s_pre_opcode_redirect_valid || !s_lle_master_deadline ||
        itrace_enabled() || s_interp_pctrace || g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;
    const uint16_t stack = cpu->S;
    if ((stack != 0x1ff4u && stack != 0x1ff6u) ||
        cpu->ram[stack + 1u] != 0xa5u || cpu->ram[stack + 2u] != 0x88u ||
        (stack == 0x1ff4u ?
            (cpu->ram[0x1ff7u] != 0xb3u || cpu->ram[0x1ff8u] != 0x83u ||
             cpu->ram[0x1ff9u] != 0xc2u || cpu->ram[0x1ffau] != 0xe8u) :
            (cpu->ram[0x1ff9u] != 0xc5u || cpu->ram[0x1ffau] != 0xe8u)) ||
        cpu->ram[0x1ffbu] != 0x75u || cpu->ram[0x1ffcu] != 0xe7u ||
        !Lufia2DecompFrameRangeAllows(0x8293c8u, 0x8293ccu, MenuWorldWaitHookOwned))
        return false;
    while (*pc == 0x8293c8u || *pc == 0x8293cau) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, MenuWorldWaitHookOwned))
            return false;
    }
    if (*pc == 0x8293ccu)
        return RunDirectFrameWaitReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool SaveLayerCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || stack < 0x1febu || stack > 0x1ff6u)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    const uint16_t caller = saved[0] | (uint16_t)saved[1] << 8;
    const uint16_t parent = saved[2] | (uint16_t)saved[3] << 8;
    if (cpu->DB == 0x83u) {
        const uint16_t root = saved[4] | (uint16_t)saved[5] << 8;
        return (stack == 0x1ff6u && caller == 0xe94cu && parent == 0xe8bfu && root == 0xe775u) ||
               (stack == 0x1ff4u && caller == 0xea0eu && parent == 0xe95bu && root == 0xe8bfu);
    }
    if (cpu->DB != 0x87u)
        return false;
    if (stack == 0x1febu)
        return caller == 0xf013u && parent == 0xeb42u;
    if (stack == 0x1fedu)
        return (caller == 0xeb8fu && parent == 0xe994u) ||
               (caller == 0xecf0u && parent == 0xe96au);
    if (stack == 0x1fefu)
        return caller == 0xe98eu && parent == 0xe8bfu;
    return stack == 0x1ff1u && caller == 0xe8c2u && parent == 0xe7a3u;
}

static bool ResumeDirectSaveLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8283b4u || !SaveLayerCaller(cpu, cpu->S) ||
        cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;

    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if (site >= 0x8293c2u && site <= 0x8293cau) {
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    site <= 0x8293c4u ? Lufia2DecompMenuWaitSaveHookOwned : MenuWorldWaitHookOwned))
                continue;
            return false;
        }
#endif
        uint32_t target = 0u;
        uint8_t frame_size = 2u;
        switch (site) {
        case 0x82e8c0u: target = 0x82838fu; break;
        case 0x82e8c3u: target = 0x8293c2u; break;
        case 0x82e94du: target = 0x82f481u; break;
        case 0x82e950u: target = 0x82eef7u; break;
        case 0x82e956u: target = 0x82ef25u; break;
        case 0x82e959u: target = 0x82e9d5u; break;
        case 0x82ea11u: target = 0x829971u; break;
        case 0x82ebf7u: target = 0x82f0a2u; break;
        case 0x82ebfau: target = 0x82f0f6u; break;
        case 0x82ebfdu: target = 0x82f117u; break;
        case 0x82ec02u: target = 0x8293f6u; break;
        case 0x82ec05u: target = 0x828704u; break;
        case 0x82ec0au: target = 0x828b08u; break;
        case 0x82e95fu: case 0x82f024u: target = 0x82e917u; break;
        case 0x82e962u: target = 0x82f139u; break;
        case 0x82e965u: target = 0x828704u; break;
        case 0x82e968u: target = 0x82ecc7u; break;
        case 0x82e98fu: target = 0x82f660u; break;
        case 0x82e992u: target = 0x82eaf4u; break;
        case 0x82eaf4u: target = 0x82f20au; break;
        case 0x82eaf7u: target = 0x82e998u; break;
        case 0x82eafau: target = 0x82f481u; break;
        case 0x82eafdu: target = 0x82eef7u; break;
        case 0x82eb03u: target = 0x82ef25u; break;
        case 0x82eb08u: target = 0x828b08u; break;
        case 0x82f017u: target = 0x829214u; frame_size = 3u; break;
        case 0x82f01eu: target = 0x82922du; frame_size = 3u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
            if (child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            if (*pc == 0x8293c2u || *pc == 0x8293c8u || *pc == 0x8293cau || *pc == 0x82eaf4u)
                continue;
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            if (*pc == 0x868b48u)
                return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
            return false;
        }
        const bool returning = site == 0x8283b4u || site == 0x82e95cu || site == 0x82e997u ||
            site == 0x82eb90u || site == 0x82ecf2u || site == 0x82f026u;
        const bool title_setup = site == 0x82e953u || site == 0x82ea0fu ||
            (site >= 0x82ea14u && site <= 0x82ea1au) ||
            (site >= 0x82ebf2u && site < 0x82ebf7u) ||
            site == 0x82ec00u || site == 0x82ec08u;
        const bool setup = title_setup || site == 0x82e95du || site == 0x82e96bu || site == 0x82e995u ||
            site == 0x82eb00u || site == 0x82eb06u || site == 0x82ecf1u ||
            site == 0x82f014u || site == 0x82f01bu || site == 0x82f022u;
        if ((!returning && !setup) ||
            (returning && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (returning && opcode != 0x60u) ||
            (setup && !(title_setup && (opcode == 0x64u || opcode == 0xadu ||
                opcode == 0x8du || opcode == 0xaeu ||
                (site == 0x82ea1au && (opcode == 0x4cu || opcode == 0x82u)))) && opcode != 0xa2u && opcode != 0xa9u && opcode != 0x38u &&
             opcode != 0x80u && opcode != 0xb0u))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
    }
    return true;
}

static bool ResumeDirectNameEntryLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8283b4u || !cpu->ram || cpu->S != 0x1ff8u ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff9u] != 0xc2u ||
        cpu->ram[0x1ffau] != 0xe8u || cpu->ram[0x1ffbu] != 0x75u ||
        cpu->ram[0x1ffcu] != 0xe7u || interp_owner_crossed(cpu->S + 2u) ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x82e8c3u || cpu->S != 0x1ffau)
        return false;
    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x8293c2u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return frame == DIRECT_FIELD_CALL_HANDOFF &&
        RunDirectNameEntryCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
static bool ResumeDirectNameFieldActorReset(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83ab4fu || !cpu->ram || cpu->S != 0x1ff7u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff8u) != 0x83a691u ||
        cpu->ram[0x1ffeu] != 0x7fu || cpu->ram[0x1fffu] != 0xadu)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        if (FinishDirectWait(cpu, site, *steps, cap, result))
            return true;
        if (cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->D || cpu->_flag_D)
            return false;
        if (site == 0x83ab4fu || site == 0x83ab60u) {
            if (!ResumeDirectActorRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    0x1ffau, 0x83a692u))
                return false;
            continue;
        }
        if ((site == 0x83a692u || site == 0x83a6a6u) &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompSceneSlotResetHookOwned))
            continue;
        if ((site == 0x83a6c7u || site == 0x83a6d5u) &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompSceneClaimStepHookOwned))
            continue;
        if (site == 0x83a68eu || site == 0x83a6c1u) {
            const bool record = site == 0x83a68eu;
            const uint32_t target = record ? 0x83ab4fu : 0x83a6dfu;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, record ? 3u : 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT ||
                (child == DIRECT_FIELD_CALL_HANDOFF && record && (*pc == target || *pc == 0x83ab60u)))
                continue;
            return false;
        }
        if (site < 0x83a68cu || site > 0x83a6deu ||
            (site < 0x83a6dcu && (cpu->S != 0x1ffau || !cpu->m_flag || !cpu->x_flag)) ||
            (site == 0x83a6deu && (cpu->S != 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x6bu || opcode == 0x40u ||
            opcode == 0xfcu || (opcode == 0x60u && site != 0x83a6deu))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
    }
}
#endif

static bool ResumeDirectNameEntryFieldReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x82e8c6u || !cpu->ram || cpu->S != 0x1ffau ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ffbu] != 0x75u ||
        cpu->ram[0x1ffcu] != 0xe7u || cpu->ram[0x1ffdu] != 0x1bu ||
        cpu->ram[0x1ffeu] != 0xadu || cpu->ram[0x1fffu] != 0x83u)
        return false;
    for (;;) {
        const uint32_t site = *pc;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        if (site == 0x83b1a4u && cpu->PB == 0x83u && cpu->S == 0x1fffu)
            return RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
        uint32_t target = 0u;
        uint8_t frame_size = 2u;
        switch (site) {
        case 0x82e8c6u: target = 0x868dbbu; frame_size = 3u; break;
        case 0x83ad7au: target = 0x83addfu; break;
        case 0x83ad7du: target = 0x83a686u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
#if defined(LUFIA2_HAVE_DIRECT_SCENE_ACTOR_RESET)
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x83ad7du) {
                if (ResumeDirectNameFieldActorReset(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x83ad80u && cpu->S == 0x1fffu)
                    continue;
            }
#endif
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = (uint8_t)(site >> 16);
            continue;
        }
        const unsigned pulls = site == 0x82e8cau ? 2u : site == 0x82e77bu ? 3u : 0u;
        const bool menu_return = site >= 0x82e776u && site < 0x82e77bu;
        const bool field_entry = site >= 0x83ad1cu && site < 0x83ad23u;
        const bool field_tail = (site >= 0x83ad80u && site <= 0x83ad85u) ||
            (site >= 0x83adabu && site <= 0x83adc7u) ||
            (site >= 0x83b18eu && site < 0x83b1a4u);
        if ((!pulls && !menu_return && !field_entry && !field_tail) ||
            (pulls && (cpu->S > 0x1fffu - pulls || interp_owner_crossed(cpu->S + pulls))) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (pulls && opcode != (pulls == 2u ? 0x60u : 0x6bu)) ||
            (!pulls && (opcode == 0x20u || opcode == 0x22u || opcode == 0x40u ||
                       opcode == 0x60u || opcode == 0x6bu || opcode == 0xfcu)))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool ResumeDirectMenuNameEntryParent(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x82e95cu || !cpu->ram || cpu->S != 0x1ff8u ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff9u] != 0xbfu ||
        cpu->ram[0x1ffau] != 0xe8u || cpu->ram[0x1ffbu] != 0x75u ||
        cpu->ram[0x1ffcu] != 0xe7u || interp_owner_crossed(cpu->S + 2u) ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x82e8c0u || cpu->S != 0x1ffau)
        return false;
    const DirectFieldCallFlow layers = RunDirectFieldCall(cpu, pc, 0x82838fu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (layers == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (layers == DIRECT_FIELD_CALL_HANDOFF)
        return RunDirectNameEntryCounterWait(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result);
    if (layers != DIRECT_FIELD_CALL_NEXT || *pc != 0x82e8c3u)
        return false;
    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x8293c2u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return frame == DIRECT_FIELD_CALL_HANDOFF &&
        RunDirectNameEntryCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectMenuClearCarry(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const DirectFieldCallFlow cursor = RunDirectFieldCall(cpu, pc, 0x828720u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunMenuInputBoundary);
    if (cursor == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (cursor != DIRECT_FIELD_CALL_NEXT || *pc != 0x828b25u)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const bool returning = site == 0x828b44u || site == 0x828b47u || site == 0x828b4au;
        const bool selecting = (site >= 0x828b25u && site <= 0x828b34u) ||
            site == 0x828b42u || site == 0x828b45u || site == 0x828b48u;
        if ((!selecting && !returning) || (returning && (cpu->S > 0x1ffdu ||
             interp_owner_crossed(cpu->S + 2u))) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (returning && opcode != 0x60u) || (!returning && opcode != 0xb0u && opcode != 0xc9u &&
             opcode != 0xd0u && opcode != 0xbdu && opcode != 0x0au && opcode != 0x80u && opcode != 0xa9u))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (returning) {
            if (*pc == 0x82ec0du)
                return ResumeDirectMenuNameEntryChoice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            return ResumeDirectShopChoice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        }
    }
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
static int RunDirectMenuFrameCountdownPoll(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    const int cycles = Lufia2DecompRunMenuWaitPoll(registers, cpu, site, opcode);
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
    if (*pc != 0x82934cu || cpu->PB != 0x82u || !cpu->ram || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag || cpu->S < 0x1f20u || cpu->S > 0x1ffbu)
        return false;
    const uint16_t stack = cpu->S;
    for (;;) {
        const uint32_t site = *pc;
        if (site == 0x829336u || site == 0x829348u) {
            const uint32_t target = site == 0x829336u ? 0x828b4bu : 0x868b55u;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x829348u) {
                if (*pc == 0x868b55u)
                    return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap,
                        write_epoch, dynamic_epoch, result);
                if (*pc == 0x868b48u && cpu->S == stack - 10u &&
                    cpu->ram[cpu->S + 1u] == 0x6eu && cpu->ram[cpu->S + 2u] == 0x8bu &&
                    Lufia2DecompStackLongReturn(cpu->ram + stack - 2u) == 0x82934bu)
                    return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            }
#endif
            return false;
        }
        const bool countdown = site == 0x82934cu && cpu->S == stack;
        const bool buttons = site == 0x82933au && cpu->S == stack;
        const bool scalar = ((site >= 0x82933du && site < 0x829348u) ||
            (site > 0x82934cu && site < 0x829350u) || site == 0x829335u);
        if ((!countdown && !buttons && !scalar) ||
            !DirectFieldBoundaryReady(cpu, site, buttons ? 14u : countdown ? 4u : 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x6bu || opcode == 0x60u || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, countdown || buttons ? RunDirectMenuFrameCountdownPoll : NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}
#endif

#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
static bool RunDirectBattleMovingSlotStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    while (*pc >= 0x818acfu && *pc <= 0x818b05u) {
        const uint32_t site = *pc;
        if (cpu->S > stack || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x60u ||
            opcode == 0x6bu || opcode == 0xfcu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
static int RunDirectActorSlotFinishSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)opcode;
    return Lufia2RunNativeContinuation(registers, cpu, pc, dynamic_epoch, write_epoch, true, budget, steps);
}

static bool RunDirectActorSlotFinish(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (!cpu->m_flag || !cpu->x_flag || cpu->DB != 0x83u || cpu->D || cpu->_flag_D)
        return false;
    while (*pc == 0x83bbdau || *pc == 0x83bbe0u || *pc == 0x83bbe6u) {
        uint8_t opcode;
        if (!DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap) ||
            !Lufia2FindNativeOpcode(cpu, *pc, &opcode))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, *pc);
        if (BoundarySkipsInstruction(&registers))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectActorSlotFinishSpan);
    }
    return *pc == 0x83bbf2u;
}

static bool ResumeDirectReloadCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif

static bool IsDirectReloadTilemapSite(uint32_t pc);
static bool ResumeDirectReloadTilemap(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool IsDirectReloadRedrawSite(uint32_t pc);
static bool ResumeDirectReloadRedraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool IsDirectReloadActorSite(uint32_t pc);
static bool ResumeDirectReloadActors(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool ResumeDirectScenePalette(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool ResumeDirectMapObjectPass(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool ResumeDirectMapTilesetUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static uint16_t MapDecompressEpilogueStack(uint32_t pc, uint16_t stack) {
    /* Reference copies save an index above the decompression frame. */
    if ((pc >= 0x808f5fu && pc <= 0x808f6au) ||
        (pc >= 0x808f72u && pc <= 0x808f90u) ||
        (pc >= 0x808f39u && pc <= 0x808f3eu))
        return stack + 2u;
    if (pc == 0x808f22u || pc == 0x808f23u)
        return stack - (pc - 0x808f21u);
    return stack;
}

static bool ResumeMapReloadDecompression(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool restoring = *pc >= 0x808f21u && *pc <= 0x808f23u;
    if (cpu->PB != 0x80u || cpu->D || cpu->_flag_D ||
        (!restoring && (cpu->DB != 0x7eu || cpu->x_flag)) ||
        !cpu->ram || cpu->S < 0x1f03u || cpu->S > 0x1ff8u ||
        !g_snes || s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        itrace_enabled() || s_interp_pctrace || g_interp_bridge_pc_hook ||
        Lufia2NativeObserversActive() || getenv("SNESRECOMP_INTERP_DTRACE") ||
        getenv("SNESRECOMP_WLOG_STATE") || getenv("SNESRECOMP_NO_POLLGATE"))
        return false;

    const bool reload = Lufia2DecompStackLongReturn(cpu->ram + 0x1fecu) == 0x80f05bu &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) == 0x838599u;
    const uint16_t epilogue_stack = reload ? 0x1fe9u : MapDecompressEpilogueStack(*pc, cpu->S);
    if (!reload) {
        if (epilogue_stack > 0x1ffau)
            return false;
        const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + epilogue_stack + 3u);
        const bool scene_palette = caller == 0x80f24eu;
        const uint32_t menu_caller = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
        const bool menu_palette = epilogue_stack == 0x1ff0u &&
            ((caller == 0x868f2cu && menu_caller == 0x829a69u) ||
             (caller == 0x868f56u && menu_caller == 0x829a6du)) &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
        if (caller != 0x80f05bu && caller != 0x8195e9u && caller != 0x819627u &&
            caller != 0x81ba0bu && caller != 0x81ba26u &&
            !scene_palette && !menu_palette)
            return false;
    }

    const long cap = interp_step_cap();
    while (*pc >= 0x808eefu && *pc <= 0x808f92u) {
        const uint32_t site = *pc;
        if (FinishDirectWait(cpu, site, *steps, cap, result))
            return true;
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap) ||
            (site >= 0x808f21u && site <= 0x808f23u && cpu->S != epilogue_stack + (site - 0x808f21u)))
            return false;
        if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompDecompressHookOwned))
            continue;

        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x40u ||
            (opcode == 0x6bu && (site != 0x808f23u || (!reload && interp_owner_crossed(cpu->S + 3u)))))
            return false;

        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunDecompressSpan);
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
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

static bool RunDirectActorEffectsToFrameWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x818b2au || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;
    const long cap = interp_step_cap();
    const DirectFieldCallFlow sprites = RunDirectFieldCall(cpu, pc, 0x818e92u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunEffectDirectCall);
    if (sprites == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (RunDirectBattleUploadRequests(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (RunDirectBattleBackgroundFlags(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x818b95u &&
        RunDirectBattleBackgroundFlags(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x818bbdu)
        return false;
    const DirectFieldCallFlow rebuilt = RunDirectFieldCall(cpu, pc, 0x858a2fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunEffectDirectCall);
    if (rebuilt == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (rebuilt == DIRECT_FIELD_CALL_NEXT &&
        RunDirectBattleSpriteRefreshRequest(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x818bc7u || !lle_yield_bounce_enabled())
        return false;
    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunEffectDirectCall);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
    if (frame == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ec81u &&
        RunDirectResultBattleUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (frame == DIRECT_FIELD_CALL_HANDOFF && cpu->ram && cpu->S <= 0x1ffcu &&
        ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, cpu->S, 0x818bcau, 0x7eu))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (frame == DIRECT_FIELD_CALL_HANDOFF && (*pc == 0x85ec94u || *pc == 0x85ec96u) &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2NativeCounterWaitHookOwned)) {
        return FinishDirectWait(cpu, *pc, *steps, cap, result);
    }
#endif
    return false;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
typedef struct BattleMotionCommand {
    uint32_t entry;
    uint32_t vector_call;
    uint32_t return_site;
} BattleMotionCommand;

static const BattleMotionCommand battle_motion_commands[] = {
    {0x81a598u, 0x81a5aau, 0x81a5bcu},
    {0x81a69au, 0x81a6a9u, 0x81a6c5u},
    {0x81a6c6u, 0x81a6d5u, 0x81a6f1u},
    {0x81a6f2u, 0x81a701u, 0x81a71bu},
    {0x81a71cu, 0x81a72bu, 0x81a745u},
    {0x81a746u, 0x81a755u, 0x81a76fu},
    {0x81a770u, 0x81a77fu, 0x81a799u},
};

static bool ResumeDirectBattleDecelerationVector(CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);

#endif

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
static int RunDirectBattleMotionSetup(Interp816 *registers, CpuState *cpu, uint32_t site, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    if ((site != 0x81a69au && site != 0x81a6c6u) || budget < 8u)
        return 0;
    long tail_steps;
    const int cycles = Lufia2DecompRunBattleEffectDisplacementSetup(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, &tail_steps);
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static bool RunDirectBattleActorMotion(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const BattleMotionCommand *motion = NULL;
    for (unsigned index = 0u; index < sizeof battle_motion_commands / sizeof battle_motion_commands[0]; ++index) {
        if (*pc == battle_motion_commands[index].entry) {
            motion = &battle_motion_commands[index];
            break;
        }
    }
    const uint16_t stack = cpu->S;
    if (!motion || !cpu->ram || stack < 0x1f0bu || stack > 0x1ffbu ||
        cpu->ram[stack + 1u] != 0x17u || cpu->ram[stack + 2u] != 0x8bu ||
        cpu->ram[stack + 3u] != 0x19u || cpu->ram[stack + 4u] != 0x8bu ||
        cpu->PB != 0x81u || cpu->D || cpu->_flag_D || !cpu->m_flag || cpu->x_flag)
        return false;
    const long cap = interp_step_cap();
    while (*pc >= motion->entry && *pc < motion->vector_call) {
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
            write_epoch, dynamic_epoch, RunDirectBattleMotionSetup);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != motion->vector_call || cpu->S != stack ||
        !DirectFieldBoundaryReady(cpu, *pc, 4u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x22u, 4u, &offset);
    if (!cart || memcmp(cart->rom + offset + 1u, "\x63\xdd\x85", 3u))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x22u, 8u, steps, write_epoch, dynamic_epoch,
        RunDirectBattleDecelerationVectorCall);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return ResumeDirectBattleDecelerationVector(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectBattleActorLeaf(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint32_t return_site) {
    const uint32_t entry = *pc;
    const uint16_t stack = cpu->S;
    if (stack < 0x1f03u || stack > 0x1ffbu || interp_owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0x17u || cpu->ram[stack + 2u] != 0x8bu ||
        cpu->ram[stack + 3u] != 0x19u || cpu->ram[stack + 4u] != 0x8bu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, entry, return_site))
        return true;
    if (*pc != return_site || cpu->S != stack ||
        !DirectFieldBoundaryReady(cpu, return_site, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, return_site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, return_site, 0x60u, 1u, &offset))
        return false;
    registers.write_word = bridge_bus_write_word;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap, write_epoch, dynamic_epoch, NULL);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static int RunDirectBattleActorPackedSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    long tail_steps;
    int cycles = 0;
    if (site == 0x81a12au && budget >= 9u)
        cycles = Lufia2DecompRunBattleEffectStreamWord(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, &tail_steps);
    if (site == 0x81a13au && budget >= 19u)
        cycles = Lufia2DecompRunBattleEffectPackedFields(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, &tail_steps);
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static bool ResumeDirectBattleActorPackedDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x81a12au || !cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || interp_owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0x17u || cpu->ram[stack + 2u] != 0x8bu ||
        cpu->ram[stack + 3u] != 0x19u || cpu->ram[stack + 4u] != 0x8bu)
        return false;
    while (*pc >= 0x81a12au && *pc <= 0x81a161u) {
        const uint32_t site = *pc;
        if (cpu->S > stack || (site == 0x81a161u && cpu->S != stack) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            (opcode == 0x60u && site != 0x81a161u) || opcode == 0x6bu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectBattleActorPackedSpan);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectBattleActorSpawn(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

static bool ResumeDirectBattleActorCommands(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    Interp816 registers;
    unsigned offset;
    for (;;) {
        if ((*pc != 0x818b18u && *pc != 0x818b08u) || cpu->PB != 0x81u ||
            (cpu->DB != 0x7eu && cpu->DB != 0x81u) ||
            !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
            cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
            cpu->ram[cpu->S + 1u] != 0x19u || cpu->ram[cpu->S + 2u] != 0x8bu)
            return false;
        if (*pc == 0x818b18u) {
            if (!DirectFieldBoundaryReady(cpu, *pc, 2u, *steps, cap))
                return false;
            registers = DirectFieldRegisters(cpu, *pc);
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x80u, 2u, &offset);
            if (!cart || cart->rom[offset + 1u] != 0xeeu)
                return false;
            RunDirectFieldBoundary(cpu, &registers, *pc, 0x80u, 3u,
                steps, write_epoch, dynamic_epoch, Lufia2DecompRunEffectCommandStep);
            *pc = (uint32_t)registers.k << 16 | registers.pc;
            ++*steps;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x818b08u)
                return false;
        }
        if (ResumeDirectBattleSlotCommand(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81a1ccu || *pc == 0x81a4f7u || *pc == 0x81a512u || *pc == 0x81a54au) {
            if (ResumeDirectBattleActorSpawn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (*pc == 0x81a12au) {
            if (ResumeDirectBattleActorPackedDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (*pc == 0x81a598u || (*pc >= 0x81a69au && *pc <= 0x81a770u)) {
            if (RunDirectBattleActorMotion(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (*pc == 0x81a567u || *pc == 0x81918fu) {
            const uint32_t return_site = *pc == 0x81a567u ? 0x81a587u : 0x819197u;
            if (ResumeDirectBattleActorLeaf(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, return_site))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (*pc >= 0x81a605u && *pc <= 0x81a655u && (*pc - 0x81a605u) % 10u == 0u) {
            if (ResumeDirectBattleActorLeaf(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, *pc + 9u))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        uint32_t leaf_return = 0u;
        switch (*pc) {
            case 0x8191adu: leaf_return = 0x8191b6u; break;
            case 0x8194ebu: leaf_return = 0x8194ffu; break;
            case 0x819500u: leaf_return = 0x819514u; break;
            case 0x819515u: leaf_return = 0x819529u; break;
            case 0x81952au: leaf_return = 0x81953eu; break;
            case 0x81a3e9u: leaf_return = 0x81a40au; break;
            case 0x81a40bu: leaf_return = 0x81a430u; break;
            case 0x81a588u: leaf_return = 0x81a597u; break;
        }
        if (leaf_return) {
            if (ResumeDirectBattleActorLeaf(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, leaf_return))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
        if (*pc == 0x81953fu || *pc == 0x819553u || *pc == 0x819567u || *pc == 0x81957bu) {
            if (RunDirectBattleEffectCommandTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
#endif
        if (*pc == 0x81917fu) {
            const uint16_t command_stack = cpu->S;
            if (command_stack < 0x1f01u || command_stack > 0x1ffdu ||
                cpu->ram[command_stack + 1u] != 0x17u || cpu->ram[command_stack + 2u] != 0x8bu ||
                interp_owner_crossed(command_stack + 2u))
                return false;
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, 0x81917fu, 0x81918eu))
                return true;
            if (*pc != 0x81918eu || cpu->S != command_stack ||
                !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
                return false;
            registers = DirectFieldRegisters(cpu, *pc);
            if (BoundarySkipsInstruction(&registers) ||
                !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
                return false;
            registers.write_word = bridge_bus_write_word;
            RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap, write_epoch, dynamic_epoch, NULL);
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }

        const bool effect_done = *pc == 0x81915bu;
        if ((!effect_done && *pc != 0x819169u) || cap - *steps < (effect_done ? 7 : 10) ||
            !DirectFieldBoundaryReady(cpu, *pc, effect_done ? 14u : 22u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xa9u, steps, write_epoch, dynamic_epoch, RunBattleEffectYield))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x818c58u || cpu->S > 0x1ffbu || interp_owner_crossed(cpu->S + 4u) ||
            cpu->ram[cpu->S + 1u] != 0x17u || cpu->ram[cpu->S + 2u] != 0x8bu ||
            cpu->ram[cpu->S + 3u] != 0x19u || cpu->ram[cpu->S + 4u] != 0x8bu)
            return false;
        const uint8_t return_opcodes[] = {0xfau, 0x60u};
        for (unsigned index = 0u; index < sizeof return_opcodes; ++index) {
            if (*pc != 0x818c58u + index ||
                !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap) ||
                !RunDirectSpan(cpu, pc, return_opcodes[index], steps, write_epoch,
                    dynamic_epoch, RunBattleEffectDispatchReturn))
                return false;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
        if (*pc != 0x818b1au || cpu->S > 0x1ffeu || interp_owner_crossed(cpu->S + 1u) ||
            !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, *pc);
        if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0xabu, 1u, &offset))
            return false;
        RunDirectFieldBoundary(cpu, &registers, *pc, 0xabu, 4u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunEffectCommandStep);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x818b1bu)
            return false;
        if (RunDirectBattleEffectSlots(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818b08u)
            continue;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        return RunDirectActorEffectsToFrameWait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#else
        return false;
#endif
    }
}
#endif
#endif

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static int RunDirectBattleScriptMode(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    if (budget < 6u)
        return 0;
    long tail_steps;
    const int cycles = Lufia2DecompRunBattleEffectSetMode(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, &tail_steps);
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static int RunDirectBattleScriptPortraitCopy(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    long tail_steps;
    const int cycles = Lufia2DecompRunBattleWramPort(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, budget, &tail_steps);
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static int RunDirectBattleBrightnessSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    int (*run)(Interp816 *, CpuState *, uint32_t, uint8_t, uint64_t, uint64_t, long *);
    unsigned required;
    switch (site) {
    case 0x819935u: run = Lufia2DecompRunBrightnessCommandRead; required = 10u; break;
    case 0x819947u: run = Lufia2DecompRunBrightnessCommandClamp; required = 11u; break;
    case 0x81995fu: run = Lufia2DecompRunBrightnessCommandApply; required = 3u; break;
    case 0x81b396u: run = Lufia2DecompRunPaletteBrightnessFrame; required = 11u; break;
    case 0x81b3f3u: run = Lufia2DecompRunPaletteBrightnessFrame; required = 2u; break;
    case 0x81b3c9u: case 0x81b3d3u: case 0x81b3f1u:
        run = Lufia2DecompRunPaletteBrightnessFrame; required = 1u; break;
    case 0x81b3a7u: case 0x81b3abu: case 0x81b3cbu:
        run = Lufia2DecompRunPaletteBrightnessLevel; required = 5u; break;
    case 0x81b3b1u: case 0x81b3beu: case 0x81b3d5u: case 0x81b3e4u:
    case 0x81b3f8u: case 0x81b414u: case 0x81b42du:
        run = NULL; required = 0u; break;
    case 0x819966u: case 0x819967u: case 0x81b3f7u:
        run = Lufia2DecompRunBattleEffectDispatchReturn; required = 1u; break;
    default: return 0;
    }
    if (budget < required)
        return 0;
    long tail_steps;
    const int cycles = run ? run(registers, cpu, site, opcode, dynamic_epoch, write_epoch, &tail_steps)
        : Lufia2DecompRunBattleColorScale(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, &tail_steps);
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static bool ResumeDirectBattleActorSpawn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const uint32_t entry = *pc;
    const bool moving = entry == 0x81a1ccu || entry == 0x81a4f7u ||
        entry == 0x81a512u || entry == 0x81a54au;
    uint32_t arguments_end;
    switch (entry) {
    case 0x81929eu: arguments_end = 0x8192bbu; break;
    case 0x81a455u: arguments_end = 0x81a46du; break;
    case 0x81a1ccu: arguments_end = 0x81a1feu; break;
    case 0x81a4f7u: arguments_end = 0x81a511u; break;
    case 0x81a512u: arguments_end = 0x81a52cu; break;
    case 0x81a54au: arguments_end = 0x81a566u; break;
    default: return false;
    }
    const uint32_t spawn_entry = moving ? 0x81905bu : 0x818fc5u;
    const uint32_t find_slot = moving ? 0x81905fu : 0x818fc9u;
    const uint32_t spawn_return = moving ? 0x8190deu : 0x81905au;
    const uint16_t slot_return = moving ? 0x9061u : 0x8fcbu;
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || interp_owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != (moving ? 0x17u : 0xa6u) ||
        cpu->ram[stack + 2u] != (moving ? 0x8bu : 0x8au) ||
        cpu->ram[stack + 3u] != (moving ? 0x19u : 0xa8u) ||
        cpu->ram[stack + 4u] != (moving ? 0x8bu : 0x8au))
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const bool arguments = site >= entry && site <= arguments_end;
        const bool spawn = site >= spawn_entry && site <= spawn_return;
        const bool search = site >= 0x818f91u && site <= 0x818faau;
        if ((!arguments && !spawn && !search) || cpu->S > stack ||
            (search && (cpu->S != stack - 2u || cpu->DB != 0x7eu ||
                (cpu->ram[stack - 1u] | (uint16_t)cpu->ram[stack] << 8) != slot_return)) ||
            ((site == find_slot || site == spawn_return) && (cpu->S != stack || cpu->DB != 0x7eu)) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (opcode == 0x20u && site != find_slot) ||
            (opcode == 0x60u && site != 0x818faau && site != spawn_return) ||
            opcode == 0x22u || opcode == 0xfcu || opcode == 0x6bu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool ResumeDirectBattleConditionalSound(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    const uint32_t entry = *pc;
    const bool immediate = entry == 0x819e13u;
    const uint32_t call = immediate ? 0x819e16u : 0x819f9fu;
    const uint32_t command_return = immediate ? 0x819e21u : 0x819faau;
    if ((!immediate && entry != 0x819f8bu) || !cpu->ram || stack < 0x1f10u || stack > 0x1ffbu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0xa6u ||
        cpu->ram[stack + 2u] != 0x8au || cpu->ram[stack + 3u] != 0xa8u ||
        cpu->ram[stack + 4u] != 0x8au)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        const bool script = site >= entry && site <= command_return;
        const bool slot = !immediate && site >= 0x818fabu && site <= 0x818fc4u;
        const bool sender = site >= 0x80953bu && site <= 0x809553u;
        const bool handshake = site >= 0x8099fdu && site <= 0x809a33u;
        if (!script && !slot && !sender && !handshake)
            return false;
        if ((script && (cpu->PB != 0x81u || cpu->S > stack)) ||
            (slot && (cpu->PB != 0x81u || cpu->S + 2u != stack ||
             cpu->ram[stack - 1u] != 0x91u || cpu->ram[stack] != 0x9fu)) ||
            ((sender || handshake) && (cpu->PB != 0x80u || cpu->S + 5u > stack ||
             Lufia2DecompStackLongReturn(cpu->ram + stack - 4u) != call + 3u)))
            return false;
        if ((sender || handshake) && RunDirectFieldHook(cpu, pc, steps, write_epoch,
                dynamic_epoch, Lufia2DecompSoundBoundaryHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (opcode == 0x20u && site != 0x819f8fu && site != 0x80954bu && site != 0x80954eu) ||
            (opcode == 0x22u && (site != call || cpu->S + 2u != stack)) ||
            (opcode == 0x60u && (interp_owner_crossed(cpu->S + 2u) ||
             (site != 0x818fc4u && site != 0x809a09u && site != 0x809a33u &&
              (site != command_return || cpu->S != stack)))) ||
            (opcode == 0x6bu && (site != 0x809553u || cpu->S + 5u != stack ||
             interp_owner_crossed(cpu->S + 3u))) ||
            opcode == 0xfcu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool DirectBattleRefreshTurnSite(uint32_t site) {
    return (site >= 0x819968u && site <= 0x819975u) ||
        (site >= 0x81dee9u && site <= 0x81def3u) ||
        (site >= 0x81e2afu && site <= 0x81e2c6u) ||
        (site >= 0x81e308u && site <= 0x81e38eu) ||
        (site >= 0x81e593u && site <= 0x81e807u) ||
        (site >= 0x81e835u && site <= 0x81e847u) ||
        (site >= 0x80834cu && site <= 0x80844fu) ||
        (site >= 0x8591a1u && site <= 0x8591dfu) ||
        (site >= 0x859dd4u && site <= 0x859e04u) ||
        (site >= 0x85ecdbu && site <= 0x85ecefu);
}

static bool DirectBattleRefreshTurnCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    static const struct {
        uint32_t site;
        uint32_t target;
    } calls[] = {
        {0x819969u, 0x81dee9u}, {0x81996cu, 0x859dd4u}, {0x819970u, 0x8591a1u},
        {0x81deecu, 0x81e593u}, {0x81deefu, 0x81e63au},
        {0x81e318u, 0x80834cu}, {0x81e32au, 0x808378u},
        {0x81e5a1u, 0x81e5c1u}, {0x81e5aau, 0x81e604u}, {0x81e5bbu, 0x81e5c1u},
        {0x81e63du, 0x81e645u}, {0x81e674u, 0x81e7d2u}, {0x81e687u, 0x81e835u},
        {0x81e6eeu, 0x81e2afu}, {0x81e711u, 0x81e2afu}, {0x81e735u, 0x81e2afu},
        {0x859dd6u, 0x85ecdbu}, {0x859decu, 0x85ecdbu},
    };
    unsigned offset;
    const unsigned length = opcode == 0x20u ? 3u : 4u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, site, opcode, length, &offset);
    if (!cart)
        return false;
    const uint32_t target = cart->rom[offset + 1u] | (uint32_t)cart->rom[offset + 2u] << 8 |
        (length == 3u ? site & 0xff0000u : (uint32_t)cart->rom[offset + 3u] << 16);
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index)
        if (calls[index].site == site)
            return calls[index].target == target;
    return false;
}

static bool RunDirectBattleRefreshTurnSpan(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t exit_site, uint32_t return_site) {
    while (DirectBattleRefreshTurnSite(*pc)) {
        const uint32_t site = *pc;
        if (cpu->PB != site >> 16 || cpu->S > stack || cpu->S + 32u < stack)
            return false;
        bool (*owns_hook)(uint32_t, InterpPreOpcodeHook) = Lufia2DecompBattleTurnSupportHookOwned;
        switch (site) {
        case 0x80834cu: owns_hook = Lufia2DecompBattleMultiplyHookOwned; break;
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
        case 0x859ddau: case 0x859df0u: owns_hook = Lufia2DecompTurnDisplayRegionHookOwned; break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
        case 0x85ecdbu: case 0x85ecdeu: case 0x85ece3u: owns_hook = Lufia2DecompBattleQueueHookOwned; break;
#endif
        default: break;
        }
        if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        uint32_t paired_target = 0u;
        uint8_t call_frame = 3u;
        switch (site) {
        case 0x81e674u:
            if (exit_site == 0x81def3u) {
                paired_target = 0x81e7d2u;
                call_frame = 2u;
            }
            break;
        case 0x81e6eeu: case 0x81e711u: case 0x81e735u:
            paired_target = 0x81e2afu;
            call_frame = 2u;
            break;
        case 0x81e318u: paired_target = 0x80834cu; break;
        case 0x81e32au: paired_target = 0x808378u; break;
        default: break;
        }
        if (paired_target) {
            const DirectFieldCallFlow call = RunDirectFieldCall(cpu, pc, paired_target, call_frame,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (call == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (call != DIRECT_FIELD_CALL_DECLINED) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
        }
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            ((opcode == 0x20u || opcode == 0x22u) &&
             !DirectBattleRefreshTurnCall(&registers, site, opcode)))
            return false;
        if (opcode == 0x60u || opcode == 0x6bu) {
            const unsigned size = opcode == 0x60u ? 2u : 3u;
            if (cpu->S + size > 0x1fffu || interp_owner_crossed(cpu->S + size))
                return false;
            const uint8_t *frame = cpu->ram + cpu->S + 1u;
            const uint32_t bank = opcode == 0x60u ? site & 0xff0000u : (uint32_t)frame[2] << 16;
            const uint32_t landing = bank | (uint16_t)((frame[0] | (uint16_t)frame[1] << 8) + 1u);
            if (!DirectBattleRefreshTurnSite(landing) &&
                !(site == exit_site && cpu->S == stack && landing == return_site))
                return false;
        }
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectBattleRefreshTurn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x819968u || !cpu->ram || stack < 0x1f20u || stack > 0x1ffbu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0xa6u ||
        cpu->ram[stack + 2u] != 0x8au || cpu->ram[stack + 3u] != 0xa8u ||
        cpu->ram[stack + 4u] != 0x8au)
        return false;
    return RunDirectBattleRefreshTurnSpan(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, stack, 0x819975u, 0x818aa7u);
}

static bool ResumeDirectBattleScriptLeaf(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const uint16_t stack = cpu->S + (entry == 0x819ba1u ? 2u : 0u);
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || interp_owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0xa6u || cpu->ram[stack + 2u] != 0x8au ||
        cpu->ram[stack + 3u] != 0xa8u || cpu->ram[stack + 4u] != 0x8au)
        return false;
    DirectAccountedSpan span = Lufia2DecompRunInventorySpriteSpan;
    uint32_t return_site;
    if (entry == 0x819935u) {
        return_site = 0x819967u;
        span = RunDirectBattleBrightnessSpan;
    } else if (entry == 0x819976u) {
        return_site = 0x819997u;
        span = NULL;
    } else if (entry == 0x81918fu)
        return_site = 0x819197u;
    else if (entry == 0x81917fu)
        return_site = 0x81918eu;
    else if (entry == 0x819198u)
        return_site = 0x8191acu;
    else if (entry == 0x8191adu)
        return_site = 0x8191b6u;
    else if (entry == 0x81a5d5u || entry == 0x81a5edu)
        return_site = 0x81915au;
    else if (entry == 0x8192e9u)
        return_site = 0x819392u;
    else if (entry == 0x819e22u) {
        return_site = 0x819f38u;
        span = Lufia2DecompRunBattleEffectPopupSpan;
    } else if (entry == 0x8194ebu)
        return_site = 0x8194ffu;
    else if (entry == 0x819af7u)
        return_site = 0x819b55u;
    else if (entry == 0x819b56u)
        return_site = 0x819b7du;
    else if (entry == 0x819ba1u)
        return_site = 0x819ba2u;
    else if (entry == 0x819bacu)
        return_site = 0x819bbdu;
    else if (entry == 0x819cccu)
        return_site = 0x819d0au;
    else if (entry == 0x819393u)
        return_site = 0x81940du;
    else if (entry == 0x81940eu)
        return_site = 0x8194c9u;
    else if (entry == 0x8194cau)
        return_site = 0x8194eau;
    else if (entry == 0x81920fu)
        return_site = 0x81929du;
    else if (entry == 0x819dc9u)
        return_site = 0x819df5u;
    else if (entry >= 0x81a605u && entry <= 0x81a655u && (entry - 0x81a605u) % 10u == 0u) {
        return_site = entry + 9u;
        span = entry <= 0x81a62du ? RunDirectBattleScriptMode : NULL;
    } else
        return false;

    const bool portrait = entry == 0x819b56u || entry == 0x819cccu || entry == 0x819dc9u;
    const bool brightness = entry == 0x819935u;
    for (;;) {
        const uint32_t site = *pc;
        const bool copy = portrait && site >= 0x81bb75u && site <= 0x81bbdfu;
        const bool palette = brightness && site >= 0x81b396u && site <= 0x81b443u;
        const bool battler = entry == 0x819cccu && site >= 0x81b2b5u && site <= 0x81b2dau;
        const bool preset = (entry == 0x81a5d5u || entry == 0x81a5edu) &&
            ((site >= entry && site <= entry + 21u) || (site >= 0x81912cu && site <= return_site));
        const bool popup = entry == 0x819e22u;
        const bool popup_child = popup && site >= 0x819f39u && site <= 0x819f8au;
        const bool popup_search = popup && site >= 0x818f91u && site <= 0x818faau;
        const bool saved_actor = entry == 0x8192e9u;
        const bool current_target = entry == 0x819393u;
        const bool target_coordinates = current_target && site >= 0x81b80au && site <= 0x81b841u;
        const bool target_slot = current_target && site >= 0x818fabu && site <= 0x818fc4u;
        const bool enemy_script = entry == 0x81940eu;
        const bool target_spawn = entry == 0x81920fu;
        const bool portrait_return = entry == 0x8194cau && site == 0x8194e9u;
        const bool enemy_target = enemy_script && site >= 0x81b2b5u && site <= 0x81b2dau;
        const bool enemy_slot = (enemy_script || target_spawn) && site >= 0x818fabu && site <= 0x818fc4u;
        const bool saved_child = saved_actor && ((site >= 0x818fabu && site <= 0x818fc4u) ||
            (site >= 0x81b7d9u && site <= 0x81b841u));
        if ((!copy && !palette && !battler && !preset && !popup_child && !popup_search && !saved_child &&
             !enemy_target && !enemy_slot && !target_coordinates && !target_slot &&
             (site < entry || site > return_site)) || cpu->S > stack ||
            ((site == return_site || portrait_return) && cpu->S != stack) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        if (battler && (site == 0x81b2b5u || site == 0x81b2dau) &&
            (cpu->S != stack - 5u ||
             Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x819cf3u ||
             interp_owner_crossed(cpu->S + 3u)))
            return false;
        if (site == 0x81bb75u) {
            const uint16_t caller = cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8;
            if (cpu->S != stack - 5u ||
                (caller != 0x9b75u && caller != 0x9d02u && caller != 0x9dedu))
                return false;
        }
        if (site == 0x81b396u && (cpu->S != stack - 4u ||
            cpu->ram[cpu->S + 1u] != 0x65u || cpu->ram[cpu->S + 2u] != 0x99u))
            return false;
        if (site == 0x81b3f8u && (cpu->S != stack - 6u || cpu->ram[cpu->S + 2u] != 0xb3u ||
            (cpu->ram[cpu->S + 1u] != 0xbdu && cpu->ram[cpu->S + 1u] != 0xe3u)))
            return false;
        const bool enemy_lookup = enemy_script && (site == 0x81943fu || site == 0x819456u);
        const bool enemy_allocate = (enemy_script && site == 0x819466u) ||
            (target_spawn && site == 0x819241u);
        if (enemy_target && (cpu->S != stack - 7u ||
            (Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x819442u &&
             Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x819459u)))
            return false;
        if (enemy_slot) {
            const uint16_t slot_return = target_spawn ? 0x9243u : 0x9468u;
            if (cpu->S != stack - 4u ||
                (cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8) != slot_return)
                return false;
        }
        if ((site == 0x81b2dau || site == 0x818fc4u) &&
            (enemy_target || enemy_slot) && interp_owner_crossed(cpu->S + (enemy_target ? 3u : 2u)))
            return false;
        const bool target_call = current_target && (site == 0x8193a8u || site == 0x8193abu);
        if ((target_coordinates && (site == 0x81b80au || site == 0x81b841u)) ||
            (target_slot && (site == 0x818fabu || site == 0x818fc4u))) {
            const uint16_t expected = target_coordinates ? 0x93aau : 0x93adu;
            if (cpu->S != stack - 4u ||
                (cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8) != expected)
                return false;
        }
        const bool saved_call = saved_actor &&
            (site == 0x8192fbu || site == 0x81932fu || site == 0x819373u);
        bool child_return = ((enemy_slot || target_slot) && site == 0x818fc4u) ||
            (target_coordinates && site == 0x81b841u);
        uint16_t caller = 0u;
        if (popup_child && site == 0x819f8au) {
            child_return = true;
        } else if (popup_search && site == 0x818faau) {
            child_return = true;
            caller = 0x9f3cu;
        } else if (saved_child) {
            switch (site) {
            case 0x818fc4u: caller = 0x92fdu; break;
            case 0x81b7e7u: case 0x81b7eeu: case 0x81b809u: caller = 0x9375u; break;
            case 0x81b841u: caller = 0x9331u; break;
            }
            child_return = caller != 0u;
        }
        if (caller && (cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8) != caller)
            return false;
        const bool portrait_call = portrait && (site == 0x819b73u ||
            site == 0x819d00u || site == 0x819debu);
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (opcode == 0x20u && !portrait_call && !popup && !saved_call && !target_call && !enemy_allocate && !(brightness &&
                (site == 0x819963u || site == 0x81b3bbu || site == 0x81b3e1u))) ||
            (opcode == 0x22u && !enemy_lookup &&
                (entry != 0x819cccu || site != 0x819cf0u)) || opcode == 0xfcu ||
            (opcode == 0x60u && !child_return &&
                site != return_site && !portrait_return && site != 0x81bbdfu &&
                site != 0x81b3f7u && site != 0x81b443u) ||
            (opcode == 0x6bu && ((!enemy_target && !battler) || site != 0x81b2dau)) || opcode == 0x40u ||
            (opcode == 0x60u && interp_owner_crossed(cpu->S + 2u)))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, copy ? RunDirectBattleScriptPortraitCopy : span);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool ResumeDirectBattlePartyTargetToggle(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x85920eu || !cpu->ram || stack < 0x1f08u || stack > 0x1ff5u ||
        cpu->PB != 0x85u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 4u] != 0x81u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x819bbau ||
        cpu->ram[stack + 7u] != 0xa6u || cpu->ram[stack + 8u] != 0x8au ||
        cpu->ram[stack + 9u] != 0xa8u || cpu->ram[stack + 10u] != 0x8au)
        return false;

    while (*pc != 0x818aa7u) {
        const uint32_t site = *pc;
        const bool toggle = site >= 0x85920eu && site <= 0x85922cu && cpu->S == stack;
        const bool restore = (site == 0x819bbbu && cpu->S == stack + 3u) ||
            (site == 0x819bbcu && cpu->S == stack + 4u) ||
            (site == 0x819bbdu && cpu->S == stack + 6u);
        if ((!toggle && !restore) ||
            (site == 0x85922cu && interp_owner_crossed(stack + 3u)) ||
            (site == 0x819bbdu && interp_owner_crossed(stack + 8u)) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x6bu && site != 0x85922cu) || (opcode == 0x60u && site != 0x819bbdu))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, restore ? Lufia2DecompRunBattlePartyTargetToggleSpan : NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectBattleTargetRender(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if ((*pc != 0x819b7eu && *pc != 0x819bbeu) || !cpu->ram || stack != 0x1fc4u ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0xa6u ||
        cpu->ram[stack + 2u] != 0x8au || cpu->ram[stack + 3u] != 0xa8u ||
        cpu->ram[stack + 4u] != 0x8au)
        return false;

    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x818aa7u && cpu->S == stack + 2u) {
            if (ResumeDirectBattleEffectCommand(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x819b7eu && cpu->S == stack)
                continue;
            return false;
        }
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
        if (site == 0x85ec81u && cpu->S == stack - 5u) {
            if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 5u, 0x819ba0u, cpu->DB))
                return true;
            if (*pc != site)
                continue;
            return false;
        }
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        if (site == 0x85ec94u || site == 0x85ec96u || site == 0x85ec98u) {
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2NativeCounterWaitHookOwned))
                continue;
            return false;
        }
#endif
        const bool command = (site >= 0x819b7eu && site <= 0x819b9du) ||
            (site >= 0x819bbeu && site <= 0x819c75u);
        const bool renderer = site >= 0x858a39u && site <= 0x858d2fu;
        const bool tile_draw = site >= 0x81bd47u && site <= 0x81be54u;
        const bool publish = site >= 0x81b9afu && site <= 0x81b9c6u;
        if ((!command && !renderer && !tile_draw && !publish) ||
            cpu->S > stack || cpu->S < stack - 32u ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S + 2u > (site == 0x819c75u ? stack + 2u : stack) ||
                interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > stack || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunInventorySpriteSpan);
    }
    return true;
}

static bool ResumeDirectScriptTargetStatus(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x819c76u || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || interp_owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0xa6u || cpu->ram[stack + 2u] != 0x8au ||
        cpu->ram[stack + 3u] != 0xa8u || cpu->ram[stack + 4u] != 0x8au)
        return false;
    while (*pc >= 0x819c76u && *pc <= 0x819ccbu) {
        const uint32_t site = *pc;
        if (cpu->S > stack || (site == 0x819ccbu && cpu->S != stack) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            (opcode == 0x60u && site != 0x819ccbu) || opcode == 0x6bu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunBattleTargetStateSpan);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_PREPARATION) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RecoveryFrameWaitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x80bf0bu || pc == 0x80bf0du || pc == 0x80bf0fu) &&
        Lufia2DecompFramePollHookIsNative(hook);
}

static bool ResumeDirectTextRecoveryWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x80bf0du && *pc != 0x80bf0fu) || !cpu->ram ||
        cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S != 0x1ff6u || cpu->ram[0x1ff7u] != 0xfeu || cpu->ram[0x1ff8u] != 0xa2u ||
        g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;

    const long cap = interp_step_cap();
    const uint32_t exit = 0x80bf11u;
    for (;;) {
        while (*pc == 0x80bf0bu || *pc == 0x80bf0du || *pc == 0x80bf0fu) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, RecoveryFrameWaitHookOwned))
                return false;
        }
        if (*pc != exit || cpu->S != 0x1ff6u ||
            !DirectFieldBoundaryReady(cpu, exit, 1u, *steps, cap))
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        Interp816 registers = DirectFieldRegisters(cpu, exit);
        unsigned offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, exit, 0x60u, 1u, &offset))
            return false;
        RunDirectFieldBoundary(cpu, &registers, exit, 0x60u, 6u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameWaitBoundary);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x80a2ffu)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x80a2ffu, 0x80a302u))
            return true;
        if (*pc == 0x80a302u)
            return RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x80a302u, 0x80a30au);
        if (*pc != 0x80a2fcu)
            return false;
        const DirectFieldCallFlow wait = RunDirectFieldCall(cpu, pc, 0x80bf0bu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (wait == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (wait != DIRECT_FIELD_CALL_HANDOFF ||
            (*pc != 0x80bf0bu && *pc != 0x80bf0du && *pc != 0x80bf0fu))
            return false;
    }
}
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
    if (*pc >= 0x808eefu && *pc <= 0x808f92u) {
        if (ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (ResumeDirectPaletteUpload(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x80f24fu && (*pc < 0x80f05cu || *pc >= 0x80f081u))
            return false;
    }
    if (*pc >= 0x80f05cu && *pc < 0x80f081u) {
        if (ResumeDirectMapTilesetUpload(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x80f081u)
            return false;
    }
    if ((*pc >= 0x80f081u && *pc <= 0x80f1eeu) || (*pc >= 0x83abe9u && *pc <= 0x83abf3u)) {
        if (ResumeDirectMapObjectPass(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
        if (*pc < 0x80f1f0u || *pc > 0x80f2f2u)
            return false;
    }
    if ((*pc >= 0x80f1f0u && *pc <= 0x80f2f2u) || (*pc >= 0x80f338u && *pc <= 0x80f35au)) {
        if (ResumeDirectScenePalette(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
    }
    if (IsDirectReloadActorSite(*pc)) {
        if (ResumeDirectReloadActors(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
    }
    if (IsDirectReloadRedrawSite(*pc)) {
        if (ResumeDirectReloadRedraw(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
    }
    if (IsDirectReloadTilemapSite(*pc)) {
        if (ResumeDirectReloadTilemap(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
    }
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    if (*pc >= 0x83859au && *pc <= 0x8385cdu)
        return ResumeDirectReloadCaller(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
    if (*pc == 0x85ec9au) {
        const bool finished = RunDirectBattleInput(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (!finished && *pc == 0x81cbf1u) {
            const long cap = interp_step_cap();
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleCommandInputHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
            } else if (RunDirectBattleCommandPreview(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)) {
                return true;
            }
            if (*pc != 0x81cc07u)
                return false;
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleCommandInputHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
            } else if (RunDirectBattleCommandChoice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)) {
                return true;
            }
            if (RunDirectBattleCommandRepeatIndex(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            return ResumeDirectBattleCommandDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        }
        if (!finished && *pc == 0x81d64eu) {
            if (RunDirectBattleTargetInput(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP)
            if (*pc == 0x81d589u)
                return RunDirectBattleTargetName(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
            return false;
        }
        if (!finished && *pc == 0x81ccecu) {
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompBattlePartyInputHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, interp_step_cap(), result))
                    return true;
            } else if (RunDirectBattlePartyInputScalar(cpu, pc, steps, write_epoch, dynamic_epoch, result)) {
                return true;
            }
            if (*pc != 0x81cc93u)
                return false;
        }
        if (!finished && *pc == 0x81cc93u) {
            const long cap = interp_step_cap();
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompCommandTileHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
            } else if (RunDirectPartyCommandTileStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)) {
                return true;
            }
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
            if (*pc == 0x81ccacu && cpu->PB == 0x81u && cpu->DB == 0x97u &&
                cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
                const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81be58u, 2u,
                    steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
                if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (*pc == 0x81ccafu &&
                    RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompCommandTileHookOwned)) {
                    return FinishDirectWait(cpu, *pc, *steps, cap, result);
                }
                return RunDirectPartyCommandTileLoop(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
            }
#endif
            return false;
        }
        if (!finished && *pc == 0x81dea2u) {
            if (RunDirectBattleResultInput(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
            if (*pc == 0x81de9eu && cpu->PB == 0x81u && cpu->m_flag && !cpu->x_flag &&
                !cpu->D && !cpu->_flag_D && (cpu->DB == 0x81u || cpu->DB == 0x7eu)) {
                const long cap = interp_step_cap();
                const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
                    steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
                if (flow == DIRECT_FIELD_CALL_FINISHED ||
                    FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (flow != DIRECT_FIELD_CALL_HANDOFF)
                    return false;
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
                if (cpu->ram && cpu->S <= 0x1ffcu &&
                    ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                        result, cpu->S, 0x81dea1u, cpu->DB))
                    return true;
#elif defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
                if (*pc == 0x85ec81u &&
                    RunDirectResultBattleUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
                while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
                    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                            Lufia2NativeCounterWaitHookOwned))
                        break;
                    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                        return true;
                }
#endif
            }
#endif
            return false;
        }

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        if (!finished && *pc == 0x818a76u) {
            const long cap = interp_step_cap();
            if ((RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, BattleEffectReturnHookOwned) ||
                 RunDirectBattleScriptSlotSetup(cpu, pc, steps, cap, write_epoch, dynamic_epoch)) &&
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
        if (!finished && (*pc == 0x818aaau || *pc == 0x818a7eu || *pc == 0x818a83u || *pc == 0x818ab4u || *pc == 0x818ab9u || *pc == 0x818ac1u || *pc == 0x818ac6u || *pc == 0x818acfu || *pc == 0x818b1bu || *pc == 0x818b25u) &&
            RunDirectBattleEffectSlots(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
        if (!finished && *pc == 0x818a8cu &&
            RunDirectBattleSlotStart(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
        if (!finished && *pc == 0x818b2au && cpu->PB == 0x81u && cpu->DB == 0x7eu &&
            cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
            !g_interp_bridge_pc_hook && !Lufia2NativeObserversActive())
            return RunDirectActorEffectsToFrameWait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN)
        if (!finished) {
            const long cap = interp_step_cap();
            if (RunDirectBattleEffectCommandTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
            if (BattleSlotCommandCallerMatches(cpu, *pc)) {
                if (ResumeDirectBattleSlotCommand(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (RunDirectBattleEffectCommandTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            }
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
            for (;;) {
                const uint64_t before = cpu->master_cycles;
                if (*pc == 0x818aa7u &&
                    (ResumeDirectBattleEffectCommand(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
                     RunDirectBattleEffectCommandTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)))
                    return true;
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
                if ((*pc == 0x81915bu || *pc == 0x819169u) && cpu->ram &&
                    cpu->PB == 0x81u && cpu->DB == 0x81u && cpu->S >= 0x1f00u && cpu->S <= 0x1ffbu &&
                    ((cpu->ram[cpu->S + 1u] == 0xa6u && cpu->ram[cpu->S + 2u] == 0x8au &&
                      cpu->ram[cpu->S + 3u] == 0xa8u && cpu->ram[cpu->S + 4u] == 0x8au) ||
                     (cpu->ram[cpu->S + 1u] == 0x17u && cpu->ram[cpu->S + 2u] == 0x8bu &&
                      cpu->ram[cpu->S + 3u] == 0x19u && cpu->ram[cpu->S + 4u] == 0x8bu)) &&
                    !interp_owner_crossed(cpu->S + 4u)) {
                    if (ResumeDirectBattleScriptYield(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                        return true;
                    if (cpu->master_cycles != before && (*pc == 0x81915bu || *pc == 0x819169u))
                        continue;
                }
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
                if (*pc == 0x818b08u && BattleSlotCommandCallerMatches(cpu, *pc) &&
                    ResumeDirectBattleActorCommands(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                    return true;
#endif
#endif
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
                if (*pc == 0x819c76u &&
                    ResumeDirectScriptTargetStatus(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x81929eu) {
                    if (ResumeDirectBattleActorSpawn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                        return true;
                    if (*pc == 0x818aa7u)
                        continue;
                }
                if (ResumeDirectBattleScriptLeaf(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
                if (*pc == 0x818b2au)
                    return RunDirectActorEffectsToFrameWait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
                if (*pc != 0x818aa7u || cpu->master_cycles == before)
                    break;
            }
#endif
        }
#endif
#endif
        return finished;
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
        return RunDirectCaveFrameTail(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x839012u)
        return RunDirectFrameWaitReturn(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
    uint32_t poll;
    bool (*owns)(uint32_t, InterpPreOpcodeHook) = MenuWorldWaitHookOwned;
    const bool save_upload_wait = (*pc == 0x8293c8u || *pc == 0x8293cau) &&
        SaveSelectionUploadCaller(cpu, cpu->S + 4u) && cpu->m_flag &&
        (cpu->ram[cpu->S + 1u] & 0x20u) && !interp_owner_crossed(cpu->S + 4u);
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    const bool save_layer_wait = (*pc == 0x8293c8u || *pc == 0x8293cau) &&
        SaveLayerCaller(cpu, cpu->S + 4u) && cpu->ram[cpu->S + 3u] == 0xb3u &&
        cpu->ram[cpu->S + 4u] == 0x83u && cpu->m_flag &&
        (cpu->ram[cpu->S + 1u] & 0x20u) && !interp_owner_crossed(cpu->S + 4u);
#else
    const bool save_layer_wait = false;
#endif
    const bool equipment_layer_wait = (*pc == 0x8293c8u || *pc == 0x8293cau) &&
        EquipmentLayerCaller(cpu, cpu->S + 4u) && cpu->m_flag &&
        (cpu->ram[cpu->S + 1u] & 0x20u) &&
        cpu->ram[cpu->S + 3u] == 0xb3u && cpu->ram[cpu->S + 4u] == 0x83u &&
        !interp_owner_crossed(cpu->S + 4u);
    const bool menu_map_reload_wait = (*pc == 0x8293c8u || *pc == 0x8293cau) &&
        MenuMapReloadCaller(cpu, cpu->S + 4u) && cpu->m_flag &&
        (cpu->ram[cpu->S + 1u] & 0x20u) &&
        cpu->ram[cpu->S + 3u] == 0xb3u && cpu->ram[cpu->S + 4u] == 0x83u &&
        !interp_owner_crossed(cpu->S + 4u);
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    const bool status_layer_wait = (*pc == 0x8293c8u || *pc == 0x8293cau) &&
        StatusLayerCaller(cpu, cpu->S + 4u) && cpu->m_flag &&
        (cpu->ram[cpu->S + 1u] & 0x20u) &&
        cpu->ram[cpu->S + 3u] == 0xb3u && cpu->ram[cpu->S + 4u] == 0x83u &&
        !interp_owner_crossed(cpu->S + 4u);
#else
    const bool status_layer_wait = false;
#endif
    const bool select_graphics_wait = (*pc == 0x8293c8u || *pc == 0x8293cau) &&
        cpu->ram && cpu->S == 0x1fe5u && cpu->DB == 0x87u && cpu->m_flag &&
        (cpu->ram[0x1fe6u] & 0x20u) && cpu->ram[0x1fe8u] == 0x67u &&
        cpu->ram[0x1fe9u] == 0x80u;
    const bool nested_menu_counter = cpu->ram && cpu->S == 0x1fe9u &&
        cpu->DB == 0x87u && cpu->m_flag && (cpu->ram[0x1feau] & 0x20u) &&
        ((cpu->ram[0x1fecu] == 0x67u && cpu->ram[0x1fedu] == 0x80u &&
          (Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868ec6u ||
           Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868eefu ||
           Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868f43u)) ||
         (cpu->ram[0x1fecu] == 0x0bu && cpu->ram[0x1fedu] == 0xf0u &&
          cpu->ram[0x1feeu] == 0x42u && cpu->ram[0x1fefu] == 0xebu));
    switch (*pc) {
#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT) && defined(LUFIA2_HAVE_LOGO_WAIT_BATCH)
    case 0x808084u: case 0x808086u:
        poll = 0x808084u;
        owns = Lufia2DecompBootNmiWaitHookOwned;
        break;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
    case 0x868b6fu: case 0x868b72u:
#endif
    case 0x8293c8u: case 0x8293cau: case 0x8293ccu: case 0x8293cdu: case 0x8293ceu:
        if (!cpu->ram || cpu->D || cpu->x_flag)
            return false;
        if (!nested_menu_counter && !select_graphics_wait && !status_layer_wait && !menu_map_reload_wait && !equipment_layer_wait && !save_layer_wait && !save_upload_wait && !(cpu->DB == 0x87u && cpu->S >= 0x1fedu && cpu->S <= 0x1fefu &&
              (cpu->ram[0x1ff0u] == 0x67u || cpu->ram[0x1ff0u] == 0xa3u) &&
              cpu->ram[0x1ff1u] == 0x80u) &&
            !(cpu->DB == 0x83u && cpu->S == 0x1feeu && cpu->ram[0x1ff1u] == 0x67u &&
              cpu->ram[0x1ff2u] == 0x80u && PaletteCounterCaller(cpu)) &&
            !(cpu->DB == 0x83u && (PaletteGridCaller(cpu) || PaletteRedrawWaitCaller(cpu)))
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
            && !(*pc <= 0x8293cau && (cpu->S == 0x1fecu || cpu->S == 0x1feeu) &&
                cpu->ram[cpu->S + 3u] == 0x0au && cpu->ram[cpu->S + 4u] == 0x81u &&
                MenuWindowCounterCaller(cpu, cpu->S + 4u))
#endif
            )
            return false;
        poll = 0x8293c8u;
        break;
    case 0x868b4eu: case 0x868b50u: case 0x868b52u: case 0x868b54u:
        poll = 0x868b4eu;
        break;
    case 0x869752u: case 0x869754u: case 0x869756u: case 0x869757u:
        poll = 0x869752u;
        break;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    case 0x848d53u:
        poll = 0x848d4fu;
        owns = Lufia2NativeCounterWaitHookOwned;
        break;
#endif
    default: return false;
    }
    if (cpu != &g_cpu || !g_snes || !cpu->ram || g_snes->ram != cpu->ram ||
        cpu->PB != poll >> 16 || cpu->emulation || g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 ||
        s_interp_bounce_owner_depth || s_lle_unwind_active || s_pre_opcode_redirect_valid ||
        !s_lle_master_deadline || itrace_enabled() || s_interp_pctrace ||
        !SchedulerWaitHasHook(poll, owns) || !SchedulerWaitHasHook(poll + 2u, owns) ||
        !Lufia2DecompFrameRangeAllows(poll, poll + 4u, owns))
        return false;

    const long step_cap = interp_step_cap();
    while (!FinishDirectWait(cpu, *pc, *steps, step_cap, result)) {
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
        if (*pc == 0x868b6fu || *pc == 0x868b72u)
            return RunDirectSpriteWaitReturn(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
#endif
        if (*pc != poll && *pc != poll + 2u) {
            if (RunDirectFrameWaitReturn(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (poll != 0x8293c8u || (*pc != poll && *pc != poll + 2u) ||
                ((cpu->S != (nested_menu_counter ? 0x1fe9u : select_graphics_wait ? 0x1fe5u : 0x1fedu) || cpu->DB != 0x87u) &&
                 !(save_upload_wait &&
                   (SaveSelectionUploadCaller(cpu, cpu->S + 4u) ||
                    SaveSelectionGridCaller(cpu, cpu->S + 4u)))) ||
                cpu->PB != 0x82u || !cpu->m_flag ||
                cpu->x_flag || cpu->D || g_snes->inNmi || g_snes->inIrq ||
                g_snes->hIrqEnabled || g_snes->vIrqEnabled)
                return false;
            continue;
        }
#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT) && defined(LUFIA2_HAVE_LOGO_WAIT_BATCH)
        if (*pc == 0x808084u) {
            Interp816 registers = DirectFieldRegisters(cpu, *pc);
            if (Lufia2RunLogoWaitBatch(cpu, &registers, steps, step_cap)) {
                sync_interp_to_cpu(&registers, cpu);
                continue;
            }
        }
#endif
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, owns))
            return false;
    }
    return true;
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_text_entry.inc"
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

static bool ResumeDirectBattleSwirlRows(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool ResumeDirectBattleFrameSprites(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
static bool ResumeDirectBattleDecelerationVector(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL) && \
    defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static int RunDirectWorldMenuIdle(Interp816 *registers, CpuState *cpu, uint32_t site, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    if (budget < 8u)
        return 0;
    long tail_steps;
    const int cycles = Lufia2DecompRunWorldMenuIdle(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, &tail_steps);
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static bool ResumeDirectWorldDisplayDelay(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x86d3a2u || !cpu->ram || stack < 0x1f08u || stack > 0x1ffdu ||
        cpu->PB != 0x86u || cpu->DB != 0x86u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || interp_owner_crossed(stack + 2u))
        return false;
    const uint16_t saved = cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8;
    if (saved < 0x8002u || saved == 0xffffu)
        return false;
    const uint32_t caller = 0x860000u | (saved - 2u);
    Interp816 registers = DirectFieldRegisters(cpu, caller);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, caller, 0x20u, 3u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x97u || cart->rom[offset + 2u] != 0xd3u)
        return false;

    while (*pc >= 0x86d397u && *pc < 0x86d3a4u && cpu->S == stack) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x86d397u, 0x86d3a4u))
            return true;
        const uint32_t site = *pc;
        if (site != 0x86d39cu && site != 0x86d39fu)
            break;
        const uint32_t target = site == 0x86d39cu ? 0x86973eu : 0x86974fu;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (child != DIRECT_FIELD_CALL_HANDOFF || site != 0x86d39fu ||
            (*pc != 0x869752u && *pc != 0x869754u) || cpu->S + 3u != stack ||
            cpu->ram[stack - 1u] != 0xa1u || cpu->ram[stack] != 0xd3u)
            return false;
        if (RunDirectSchedulerWait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x86d3a2u || cpu->S != stack)
            return false;
    }
    if (*pc != 0x86d3a4u || cpu->S != stack ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, *pc);
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectWorldSceneGate(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x869e38u || !cpu->ram || stack < 0x1f08u || stack > 0x1ffbu ||
        cpu->PB != 0x86u || cpu->DB != 0x86u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || interp_owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0x8au || cpu->ram[stack + 2u] != 0x9du)
        return false;

    while (cpu->S == stack) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t site = *pc;
        uint8_t opcode;
        unsigned length = 2u;
        uint32_t target = 0u;
        switch (site) {
        case 0x869e38u: opcode = 0x80u; break;
        case 0x869e17u: opcode = 0xa6u; break;
        case 0x869e19u: opcode = 0xe0u; length = 3u; break;
        case 0x869e1cu: opcode = 0xd0u; break;
        case 0x869e21u: opcode = 0xadu; length = 3u; break;
        case 0x869e24u: opcode = 0x30u; break;
        case 0x869e1eu: target = 0x86d37du; break;
        case 0x869e26u: target = 0x8694d4u; break;
        case 0x869e29u: target = 0x86995bu; break;
        case 0x869e2cu: target = 0x86a7ceu; break;
        case 0x869e2fu: target = 0x86a791u; break;
        case 0x869e32u: target = 0x86973eu; break;
        case 0x869e35u: target = 0x86974fu; break;
        case 0x869e3au: opcode = 0x60u; length = 1u; break;
        default: return false;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT && *pc == site + 3u)
                continue;
            if (child != DIRECT_FIELD_CALL_HANDOFF || target != 0x86974fu ||
                (*pc != 0x869752u && *pc != 0x869754u) || cpu->S + 3u != stack ||
                cpu->ram[stack - 1u] != 0x37u || cpu->ram[stack] != 0x9eu)
                return false;
            if (RunDirectSchedulerWait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x869e38u)
                return false;
            continue;
        }

        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset))
            return false;
        if (opcode == 0x60u) {
            RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, NULL);
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        }
        RunDirectFieldBoundary(cpu, &registers, site, opcode, 0u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunWorldSceneGateOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
    return false;
}

static bool ResumeDirectWorldRegionDisplayReturn(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x869ecfu || !cpu->ram || stack < 0x1f08u || stack > 0x1ffbu ||
        cpu->PB != 0x86u || cpu->DB != 0x86u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D)
        return false;
    const uint16_t saved_stack = cpu->ram[0x09e8u] | (uint16_t)cpu->ram[0x09e9u] << 8;
    if (saved_stack < 0x1f08u || saved_stack > 0x1ffau ||
        interp_owner_crossed(saved_stack + 5u) ||
        Lufia2DecompStackLongReturn(cpu->ram + saved_stack + 3u) != 0x83b21fu)
        return false;
    const DirectFieldCallFlow reset = RunDirectFieldCall(cpu, pc, 0x86d32du, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (reset == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (reset != DIRECT_FIELD_CALL_NEXT || *pc != 0x869ed2u || cpu->S != stack)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x869ed2u, 0x869ed8u))
        return true;
    if (*pc != 0x869ed8u || cpu->S != saved_stack + 2u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x83b21fu ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x6bu, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83b220u || cpu->PB != 0x83u || cpu->S != saved_stack + 5u)
        return false;
    const DirectFieldCallFlow restore = RunDirectFieldCall(cpu, pc, 0x83b062u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (restore == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (restore != DIRECT_FIELD_CALL_NEXT || *pc != 0x83b223u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x83b223u, 0x83b254u))
        return true;
    if (*pc != 0x83b18eu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x83b18eu, 0x83b1a4u))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (*pc == 0x83b1a4u) {
        const DirectFieldCallFlow wait = RunDirectFieldCall(cpu, pc, 0x83900cu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (wait == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        while (*pc == 0x83900cu || *pc == 0x83900eu || *pc == 0x839010u) {
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
                break;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
    }
#endif
    return false;
}

static bool ResumeDirectWorldFrameTransitions(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    if (!cpu->ram || cpu->PB != 0x86u || cpu->DB != 0x86u || cpu->D || cpu->_flag_D ||
        s_interp_bridge_depth != 1 || s_lle_sched_depth != 1 || s_interp_bounce_owner_depth ||
        s_lle_unwind_active || s_interp_bus_timing_active ||
        !cpu->m_flag || cpu->x_flag)
        return false;
    const uint16_t frame_stack = cpu->ram[0x09e8u] | (uint16_t)cpu->ram[0x09e9u] << 8;
    if (frame_stack < 0x1f20u || frame_stack > 0x1ffcu)
        return false;
    while (cap - *steps >= 32) {
        const uint32_t site = *pc;
        if (site == 0x869adbu) {
            if (cpu->S != frame_stack - 2u || interp_owner_crossed(frame_stack) ||
                cpu->ram[frame_stack - 1u] != 0x7eu || cpu->ram[frame_stack] != 0x92u ||
                !DirectFieldBoundaryReady(cpu, site, 2u, *steps, cap))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, site);
            unsigned offset;
            if (BoundarySkipsInstruction(&registers) ||
                !Lufia2DecompPlainRomOpcode(&registers, site, 0xa5u, 2u, &offset))
                return false;
            RunDirectAccountedSpan(cpu, &registers, pc, 0xa5u, steps, cap,
                write_epoch, dynamic_epoch, RunDirectWorldMenuIdle);
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x86927fu)
                return false;
            continue;
        }
        if (cpu->S != frame_stack)
            return false;
        if (site == 0x869288u) {
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompFrameDecisionHookOwned) &&
                RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, site, 0x869290u))
                return true;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (!Lufia2DecompWorldFrameEntry(site))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        const WorldFrameOwnerFlow owner = RunNativeWorldFrameOwner(cpu, &registers,
            pc, steps, false, true, result);
        if (owner == WORLD_FRAME_OWNER_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (owner == WORLD_FRAME_OWNER_CONTINUE) {
            if (*pc == site)
                return false;
            continue;
        }
        uint32_t target;
        switch (site) {
        case 0x869279u: target = 0x869c71u; break;
        case 0x86927cu: target = 0x869adbu; break;
        case 0x86927fu: target = 0x869758u; break;
        case 0x869282u: target = 0x86e11fu; break;
        case 0x869285u: target = 0x8699bfu; break;
        case 0x869290u: target = 0x86a7ceu; break;
        case 0x869293u: target = 0x86a791u; break;
        case 0x869296u: target = 0x86e1b9u; break;
        case 0x869299u: target = 0x86973eu; break;
        default: return false;
        }
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x869adbu)
            continue;
        if (child != DIRECT_FIELD_CALL_NEXT || *pc != site + 3u)
            return false;
    }
    return false;
}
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
static bool RunDirectBattleDisplayCommandBoundary(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint32_t site, uint8_t opcode) {
    const unsigned length = opcode == 0x22u ? 4u : 1u;
    if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return true;
}

static bool ResumeDirectBattleEffectDisplayCommand(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D || stack < 0x1f08u || stack > 0x1ff9u ||
        cpu->ram[stack + 3u] != 0xa6u || cpu->ram[stack + 4u] != 0x8au ||
        cpu->ram[stack + 5u] != 0xa8u || cpu->ram[stack + 6u] != 0x8au ||
        interp_owner_crossed(stack + 4u))
        return false;
    if (*pc == 0x819634u) {
        const uint32_t end = 0x819639u;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, *pc, end))
            return true;
        if (*pc != end || cpu->S != stack + 2u ||
            !DirectFieldBoundaryReady(cpu, end, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, end);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, end, 0x60u, 1u, &offset))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        return *pc == 0x818aa7u && (ResumeDirectBattleEffectCommand(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result) ||
            RunDirectBattleEffectCommandTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result));
    }

    if (*pc != 0x8195f6u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, *pc, 0x8195f8u))
        return true;
    if (*pc != 0x8195f8u || cpu->S != stack)
        return false;
    if (!RunDirectBattleDisplayCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x8195f8u, 0x22u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (cpu->S != stack - 3u ||
        !RunDirectBattleDisplayCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x859c36u, 0x22u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85ecdbu || cpu->S != stack - 6u)
        return false;
    if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (interp_owner_crossed(cpu->S + 3u) ||
        !RunDirectBattleDisplayCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x85ecefu, 0x6bu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x859c3au || cpu->S != stack - 3u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x859c3au, 0x859c4cu))
        return true;
    if (interp_owner_crossed(cpu->S + 3u) ||
        !RunDirectBattleDisplayCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x859c4cu, 0x6bu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x8195fcu || cpu->S != stack)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, *pc, 0x8195feu))
        return true;
    if (cpu->S != stack || !RunDirectBattleDisplayCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x8195feu, 0x22u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85ec81u || cpu->S != stack - 3u)
        return false;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, 0x819601u, 0x81u))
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
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
static bool RunDirectBattleDisplayModeBoundary(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint32_t site, uint8_t opcode) {
    const unsigned length = opcode == 0x22u ? 4u : 1u;
    if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return true;
}

static bool ResumeDirectBattleDisplayModeUploads(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x85ecdbu || cpu->S != 0x1fc4u || cpu->DB != 0x97u ||
        cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859d1fu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != 0x8594e3u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 7u) != 0x81b189u)
        return false;
    static const struct { uint32_t begin, end; uint16_t stack; } returns[] = {
        {0x859d20u, 0x859d32u, 0x1fc7u},
        {0x8594e4u, 0x8594e6u, 0x1fcau},
    };
    if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (interp_owner_crossed(cpu->S + 3u) ||
        !RunDirectBattleDisplayModeBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x85ecefu, 0x6bu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    for (unsigned index = 0u; index < sizeof returns / sizeof returns[0]; ++index) {
        if (*pc != returns[index].begin || cpu->S != returns[index].stack)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, returns[index].begin, returns[index].end))
            return true;
        if (interp_owner_crossed(cpu->S + 3u) ||
            !RunDirectBattleDisplayModeBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, returns[index].end, 0x6bu))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x81b18au || cpu->S != 0x1fcdu)
        return false;
    const DirectFieldCallFlow setup = RunDirectFieldCall(cpu, pc, 0x81bae8u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (setup == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (setup != DIRECT_FIELD_CALL_NEXT || *pc != 0x81b18eu)
        return false;
    const DirectFieldCallFlow upload = RunDirectFieldCall(cpu, pc, 0x859dd4u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (upload == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (upload != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ecdbu || cpu->S != 0x1fc7u ||
        cpu->DB != 0x97u || cpu->m_flag || cpu->x_flag)
        return false;
    if (Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x859dd9u) {
        if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (interp_owner_crossed(cpu->S + 3u) ||
            !RunDirectBattleDisplayModeBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x85ecefu, 0x6bu))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x859ddau, 0x859decu))
            return true;
        if (*pc != 0x859decu || cpu->S != 0x1fcau)
            return false;
        const DirectFieldCallFlow queued = RunDirectFieldCall(cpu, pc, 0x85ecdbu, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunBattleSecondUploadJsl);
        if (queued == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (queued != DIRECT_FIELD_CALL_HANDOFF && queued != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc != 0x859df0u) {
        if (*pc != 0x85ecdbu || cpu->S != 0x1fc7u ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859defu ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != 0x81b191u)
            return false;
        if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (interp_owner_crossed(cpu->S + 3u) ||
            !RunDirectBattleDisplayModeBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x85ecefu, 0x6bu))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x859df0u, 0x859e04u))
        return true;
    if (cpu->S != 0x1fcau || interp_owner_crossed(cpu->S + 3u) ||
        !RunDirectBattleDisplayModeBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x859e04u, 0x6bu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (cpu->S != 0x1fcdu || !RunDirectBattleDisplayModeBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x81b192u, 0x22u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x1fcau, 0x81b195u, 0x97u))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            break;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectBattleDisplayMode(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || stack != 0x1fc9u || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x97u || interp_owner_crossed(stack + 4u))
        return false;
    const uint32_t saved_return = Lufia2DecompStackLongReturn(cpu->ram + stack + 2u);
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + stack + 5u);
    if ((saved_return != 0x81b15bu || parent != 0x81b097u) &&
        (saved_return != 0x81b185u || parent != 0x81b0a1u))
        return false;

    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818c51u, 0x818c57u))
        return true;
    if (cpu->S != stack + 1u || !RunDirectBattleDisplayModeBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x818c57u, 0x6bu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == 0x81b15cu) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81b15cu, 0x81b173u))
            return true;
        if (interp_owner_crossed(stack + 7u) ||
            !RunDirectBattleDisplayModeBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x81b173u, 0x6bu))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81b098u, 0x81b09eu))
            return true;
    }
    const uint32_t site = *pc;
    if (site != 0x81b09eu && site != 0x81b186u)
        return false;
    const uint32_t target = site == 0x81b09eu ? 0x81b174u : 0x85948cu;
    const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (site == 0x81b186u)
        return ResumeDirectBattleDisplayModeUploads(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x1fc6u, 0x818a5bu, 0x7eu))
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
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool RunDirectBattleDisplayCleanupWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = *pc;
    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (frame != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x1fc6u, site + 3u, 0x97u))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            break;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectBattleSpriteUploadReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint32_t site) {
    if (*pc != site || interp_owner_crossed(cpu->S + 3u) ||
        !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x6bu, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return true;
}

static bool RunDirectBattleSpriteUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint32_t target, uint32_t caller) {
    if (*pc == 0x85ecdbu && cpu->S == 0x1fc3u && !cpu->m_flag && !cpu->x_flag &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == target + 3u &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) == caller + 3u) {
        if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (!RunDirectBattleSpriteUploadReturn(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x85ecefu))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    const uint32_t return_site = target + 22u;
    if (*pc != target + 4u || cpu->S != 0x1fc6u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != caller + 3u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, target + 4u, return_site))
        return true;
    if (!RunDirectBattleSpriteUploadReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, return_site))
        return false;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectBattleDisplaySpriteUpload(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    if (!cpu->ram || cpu->S != 0x1fc9u || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[cpu->S + 1u] != 0x97u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 2u);
    if (caller != 0x81b15bu && caller != 0x81b185u)
        return false;

    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818befu, 0x818bfbu))
        return true;
    while (*pc >= 0x818bfbu && *pc < 0x818c01u) {
#if defined(LUFIA2_EFFECT_CLEAR_CLOCK_H)
        if (*pc == 0x818bfbu && RunDirectFieldHook(cpu, pc, steps, write_epoch,
                dynamic_epoch, Lufia2DecompEffectClearHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
#endif
        const uint32_t site = *pc;
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    static const struct { uint32_t begin, site, target; uint8_t frame; } calls[] = {
        {0x818c01u, 0x818c13u, 0x81b974u, 2u},
        {0x818c16u, 0x818c27u, 0x859c08u, 3u},
        {0x818c2bu, 0x818c2bu, 0x859bf1u, 3u},
        {0x818c2fu, 0x818c36u, 0x81b9afu, 3u},
        {0x818c3au, 0x818c3eu, 0x81c2c0u, 2u},
        {0x818c41u, 0x818c41u, 0x859aaau, 3u},
        {0x818c45u, 0x818c45u, 0x858a2fu, 3u},
        {0x818c49u, 0x818c49u, 0x859abcu, 3u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        const uint32_t site = calls[index].site;
        if (*pc != calls[index].begin || cpu->S != 0x1fc9u)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, calls[index].begin, site))
            return true;
        if (*pc != site)
            return false;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, calls[index].target,
            calls[index].frame, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunAotCallSite);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && (site == 0x818c27u || site == 0x818c2bu)) {
            if (RunDirectBattleSpriteUpload(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, calls[index].target, site))
                return true;
            if (*pc != site + 4u)
                return false;
        } else if (child != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
    }
    if (*pc != 0x818c4du || cpu->S != 0x1fc9u)
        return false;
    return RunDirectBattleDisplayCleanupWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectBattleDisplayCleanup(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || stack != 0x1fc9u || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x97u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 2u);
    if (caller != 0x81b15bu && caller != 0x81b185u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818bd6u, 0x818be3u))
        return true;
    if (*pc != 0x818be3u || cpu->S != stack || cpu->DB != 0x97u)
        return false;
    const DirectFieldCallFlow prepared = RunDirectFieldCall(cpu, pc, 0x858a39u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (prepared == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (prepared != DIRECT_FIELD_CALL_NEXT || *pc != 0x818be7u || cpu->S != stack)
        return false;
    const DirectFieldCallFlow rendered = RunDirectFieldCall(cpu, pc, 0x858a2fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (rendered == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (rendered != DIRECT_FIELD_CALL_NEXT || *pc != 0x818bebu || cpu->S != stack)
        return false;
    return RunDirectBattleDisplayCleanupWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool RunDirectBattlePreparedCommandBoundary(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode, uint32_t target) {
    const uint32_t site = *pc;
    const unsigned length = opcode == 0x22u ? 4u : 1u;
    if ((opcode == 0x6bu && interp_owner_crossed(cpu->S + 3u)) ||
        !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
    if (!cart || BoundarySkipsInstruction(&registers) ||
        (opcode == 0x22u && Lufia2DecompStackLongReturn(cart->rom + offset + 1u) != target))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return true;
}

static bool ResumeDirectBattleFrameStatusIcons(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x85ec81u || stack < 0x1f08u || stack > 0x1ffcu ||
        !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85919cu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85919cu || cpu->S + 3u != stack ||
        !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x858850u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x858850u, 0x858905u))
        return true;
    if (*pc != 0x8588f1u || cpu->S + 6u != stack ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x85919fu ||
        !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x8591a0u || cpu->S + 3u != stack ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x85ec84u ||
        !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectBattleActionFinishWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const uint32_t saved_return = *pc + 3u;
    const uint8_t data_bank = cpu->DB;
    if (!RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ec81u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, saved_return, data_bank))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2NativeCounterWaitHookOwned))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool DirectBattleVictoryMusicSite(uint32_t site) {
    return (site >= 0x8093feu && site <= 0x80953au) ||
        (site >= 0x809911u && site <= 0x8099b1u) ||
        (site >= 0x8099fdu && site <= 0x809a33u);
}

#if defined(LUFIA2_HAVE_DIRECT_MUSIC_CACHE_SPANS)
static int RunDirectBattleMusicCacheSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    (void)room;
    const int cycles = Lufia2DecompRunMusicCacheSpan(registers, cpu, site, opcode);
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

static bool ContinueDirectBattleVictoryMusic(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x80940eu, 0x8099fdu, 2u}, {0x809411u, 0x809a0au, 2u},
        {0x809425u, 0x8095d2u, 3u}, {0x80943bu, 0x808e9du, 3u},
        {0x809479u, 0x8099fdu, 2u}, {0x80947cu, 0x809a0au, 2u},
        {0x809514u, 0x809911u, 3u}, {0x80951au, 0x8099fdu, 2u},
        {0x80951du, 0x809a0au, 2u}, {0x8099aeu, 0x809a0au, 2u},
    };
    if (*pc != 0x809a0fu || cpu->S != 0x1fc8u || cpu->PB != 0x80u ||
        cpu->DB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1fcau] != 0x36u || cpu->ram[0x1fcbu] != 0x95u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fcfu) != 0x809424u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fdcu) != 0x818903u)
        return false;
    while (DirectBattleVictoryMusicSite(*pc)) {
        const uint32_t site = *pc;
        if (cpu->PB != 0x80u || cpu->S < 0x1fb0u || cpu->S > 0x1fdbu)
            return false;
        if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompSoundBoundaryHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu || opcode == 0x6cu || opcode == 0x7cu || opcode == 0xdcu)
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            unsigned index = 0u;
            while (index < sizeof calls / sizeof calls[0] && calls[index].site != site)
                ++index;
            if (index == sizeof calls / sizeof calls[0])
                return false;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, calls[index].target,
                calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
                Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = 0x80u;
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            continue;
        }
        if (opcode == 0x60u || opcode == 0x6bu) {
            const unsigned size = opcode == 0x60u ? 2u : 3u;
            if (cpu->S + size > 0x1fdeu || interp_owner_crossed(cpu->S + size))
                return false;
            const uint8_t *saved = cpu->ram + cpu->S + 1u;
            const uint32_t bank = opcode == 0x60u ? 0x800000u : (uint32_t)saved[2] << 16;
            const uint32_t landing = bank | (uint16_t)((saved[0] | (uint16_t)saved[1] << 8) + 1u);
            if (!DirectBattleVictoryMusicSite(landing) &&
                !(landing == 0x818904u && cpu->S == 0x1fdbu))
                return false;
        }
        DirectAccountedSpan span = NULL;
#if defined(LUFIA2_HAVE_DIRECT_MUSIC_CACHE_SPANS)
        if (site == 0x8094b0u || site == 0x8094deu)
            span = RunDirectBattleMusicCacheSpan;
#endif
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, span);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ContinueDirectBattleResultSetup(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    for (;;) {
        const uint32_t site = *pc;
        if ((site != 0x81b0bfu && site != 0x81b0c2u &&
             (site < 0x8188d5u || site >= 0x8188fau) && site != 0x8188feu) ||
            cpu->PB != 0x81u || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        if (site == 0x8188e9u &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleTilemapHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x40u || opcode == 0x60u ||
            opcode == 0x6bu || opcode == 0xfcu || opcode == 0x6cu || opcode == 0x7cu || opcode == 0xdcu)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static bool ResumeDirectBattleRoundOutcome(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x81b0bbu || !cpu->ram || stack != 0x1fd0u ||
        cpu->PB != 0x81u || cpu->DB != 0x97u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81b088u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != 0x81a966u)
        return false;
    const DirectFieldCallFlow outcome = RunDirectFieldCall(cpu, pc, 0x8593b7u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (outcome == DIRECT_FIELD_CALL_NEXT && *pc == 0x81b0bfu)
        cpu->PB = 0x81u;
    if (outcome == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (outcome != DIRECT_FIELD_CALL_NEXT || *pc != 0x81b0bfu || cpu->S != stack)
        return false;
    if (ContinueDirectBattleResultSetup(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x8188fau || cpu->S != 0x1fdeu || cpu->DB != 0x81u)
        return false;
    const DirectFieldCallFlow transition = RunDirectFieldCall(cpu, pc, 0x85e7bcu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (transition == DIRECT_FIELD_CALL_NEXT && *pc == 0x8188feu)
        cpu->PB = 0x81u;
    if (transition == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (transition != DIRECT_FIELD_CALL_NEXT || *pc != 0x8188feu || cpu->S != 0x1fdeu)
        return false;
    if (ContinueDirectBattleResultSetup(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x818900u || cpu->S != 0x1fdeu)
        return false;
    const DirectFieldCallFlow music = RunDirectFieldCall(cpu, pc, 0x8093feu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (music == DIRECT_FIELD_CALL_NEXT && *pc == 0x818904u)
        cpu->PB = 0x81u;
    if (music == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (music == DIRECT_FIELD_CALL_HANDOFF &&
        ContinueDirectBattleVictoryMusic(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x818904u || cpu->S != 0x1fdeu)
        return false;
    const DirectFieldCallFlow results = RunDirectFieldCall(cpu, pc, 0x81d9e1u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (results == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (results != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x81d9e1u || cpu->S != 0x1fdcu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || cpu->ram[0x1fddu] != 0x06u ||
        cpu->ram[0x1fdeu] != 0x89u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81d9e1u, 0x81d9f4u))
        return true;
    return *pc == 0x81d9f4u && cpu->S == 0x1fdbu &&
        ResumeDirectBattleActionFinishWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectBattleActionFinish(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || stack != 0x1fcdu || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81b0a1u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != 0x81b088u)
        return false;

    if (*pc == 0x81b196u) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81b196u, 0x81b198u))
            return true;
        if (*pc != 0x81b198u || cpu->m_flag)
            return false;
        const DirectFieldCallFlow status = RunDirectFieldCall(cpu, pc, 0x859bdau, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (status == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (status == DIRECT_FIELD_CALL_HANDOFF && (*pc == 0x85ecdbu || *pc == 0x85ecefu) &&
            cpu->S + 6u == stack &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x859bddu) {
            if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x85ecefu ||
                !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x6bu, 0u))
                return false;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
                RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x859bdeu, 0x859bf0u))
                return true;
            if (*pc != 0x859bf0u || cpu->S + 3u != stack ||
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x81b19bu ||
                !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x6bu, 0u))
                return false;
        }
        if (*pc != 0x81b19cu || cpu->S != stack)
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
            RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x81b19cu, 0x81b19eu))
            return true;
        return *pc == 0x81b19eu && cpu->m_flag &&
            ResumeDirectBattleActionFinishWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }

    if (*pc != 0x81b1a2u || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x81b0a2u, 0x81b0adu))
        return true;
    if (*pc != 0x81b0adu || cpu->S != stack + 3u)
        return false;
    const DirectFieldCallFlow render = RunDirectFieldCall(cpu, pc, 0x858a39u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (render == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (render != DIRECT_FIELD_CALL_NEXT || *pc != 0x81b0b1u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x81b0b1u, 0x81b0b7u))
        return true;
    return *pc == 0x81b0b7u && cpu->S == stack + 3u &&
        ResumeDirectBattleActionFinishWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool ResumeDirectBattleDisplayCommandEntry(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x81958fu || !cpu->ram || stack != 0x1fc4u ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0xa6u ||
        cpu->ram[stack + 2u] != 0x8au || cpu->ram[stack + 3u] != 0xa8u ||
        cpu->ram[stack + 4u] != 0x8au)
        return false;

    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81958fu, 0x8195a8u))
        return true;
    if (*pc != 0x8195a8u || cpu->S != stack - 2u ||
        !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x858a39u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x858a39u, 0x858a51u))
        return true;
    while (*pc >= 0x858a51u && *pc < 0x858a5au) {
        if (*pc == 0x858a51u && DirectFieldBoundaryReady(cpu, *pc, 9u, *steps, cap) &&
            RunDirectSpan(cpu, pc, 0x9cu, steps, write_epoch, dynamic_epoch, RunDirectBattlePartyGridFill)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x858a51u, 0x858a5au))
            return true;
        break;
    }
    if (*pc != 0x858a5au)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x858a5au, 0x858a64u))
        return true;
    static const struct {
        uint32_t call;
        uint32_t entry;
        uint32_t end;
    } setup[] = {
        {0x858a64u, 0x858aafu, 0x858af3u},
        {0x858a68u, 0x858b22u, 0x858b4au},
    };
    for (unsigned index = 0u; index < sizeof setup / sizeof setup[0]; ++index) {
        if (*pc != setup[index].call ||
            !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x22u, setup[index].entry))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
            RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, setup[index].entry, setup[index].end))
            return true;
        if (*pc != setup[index].end ||
            !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x6bu, 0u))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (ResumeDirectBattleSpriteRecordsCall(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x8195acu || cpu->S != stack - 2u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x8195acu, 0x8195aeu))
        return true;
    if (*pc != 0x8195aeu || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x859bf1u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x859bf1u || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ecdbu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x85ecefu || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x859bf5u, 0x859c07u))
        return true;
    if (*pc != 0x859c07u || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x8195b2u, 0x8195bau))
        return true;
    if (*pc != 0x8195bau || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x81b9afu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81b9afu, 0x81b9c6u))
        return true;
    if (*pc != 0x81b9c6u || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x8195beu || cpu->S != stack - 2u ||
        !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ec81u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 5u, 0x8195c1u, 0x81u))
        return true;
    if (*pc == 0x81b5c4u &&
        ResumeDirectBattleFrameSprites(cpu, pc, steps, write_epoch, dynamic_epoch, result))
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

static bool ResumeDirectBattlePreparedCommand(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || stack != 0x1fc2u || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 3u] != 0xa6u || cpu->ram[stack + 4u] != 0x8au ||
        cpu->ram[stack + 5u] != 0xa8u || cpu->ram[stack + 6u] != 0x8au)
        return false;
    const bool late = *pc == 0x819602u || *pc == 0x819628u;
    const uint32_t prepare = late ? 0x819624u : 0x8195e6u;
    const uint32_t upload = prepare + 6u;
    const uint32_t target = late ? 0x859c4du : 0x859c1fu;
    const uint32_t wait = upload + 6u;
    if (*pc < prepare) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, *pc, prepare))
            return true;
        if (*pc != prepare || cpu->S != stack ||
            !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x22u, 0x808e9du))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x808e9du || cpu->S != stack - 3u)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x808e9du, 0x808eefu))
            return true;
        if (*pc >= 0x808eefu && *pc <= 0x808f92u &&
            ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
    }
    if (*pc != prepare + 4u || cpu->S != stack || cpu->DB != 0x81u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, prepare + 4u, upload))
        return true;
    if (*pc != upload || cpu->S != stack ||
        !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, target))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != target || cpu->S != stack - 3u ||
        !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ecdbu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85ecdbu || cpu->S != stack - 6u)
        return false;
    if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x85ecefu || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != target + 4u || cpu->S != stack - 3u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, target + 4u, target + 22u))
        return true;
    if (*pc != target + 22u || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != upload + 4u || cpu->S != stack)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, upload + 4u, wait))
        return true;
    if (*pc != wait || !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ec81u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, wait + 3u, 0x81u))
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
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool RunDirectBattleResultWindowReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode) {
    const uint32_t site = *pc;
    const unsigned frame_size = opcode == 0x6bu ? 3u : 2u;
    if (interp_owner_crossed(cpu->S + frame_size) ||
        !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, opcode, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return true;
}

static bool ResumeDirectBattleResultCycle(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool ResumeDirectBattleAnimationExit(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || (stack != 0x1fc1u && stack != 0x1fc5u) || cpu->PB != 0x85u ||
        cpu->DB != 0x97u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x92u || cpu->ram[stack + 2u] != 0xe7u)
        return false;
    if (!RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x85e793u, 0x85e79au))
        return true;
    if (*pc != 0x85e79au || cpu->S != stack + 10u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x81b000u ||
        !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x81b001u || cpu->S != stack + 13u ||
        cpu->ram[cpu->S + 1u] != 0x8cu || cpu->ram[cpu->S + 2u] != 0xb0u ||
        !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81b08du, 0x81b094u))
        return true;
    if (*pc != 0x81b094u || cpu->S != stack + 15u)
        return false;
    const DirectFieldCallFlow action = RunDirectFieldCall(cpu, pc, 0x81b139u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (action == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (action != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ec81u || cpu->S != stack + 5u)
        return false;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack + 5u, 0x818a5bu, 0x7eu))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            break;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectBattleAnimationInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || (stack != 0x1fbeu && stack != 0x1fc2u) || cpu->PB != 0x85u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0xa0u || cpu->ram[stack + 2u] != 0xe7u)
        return false;
    if (!RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85e7a1u)
        return false;
    while (*pc != 0x85e7adu) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x85e77eu, 0x85e7adu))
            return true;
        if (*pc == 0x85e7adu)
            break;
        if (*pc == 0x85e7a5u && cpu->S == stack + 3u) {
            const uint8_t *saved = cpu->ram + cpu->S + 1u;
            const uint16_t caller = saved[0] | (uint16_t)saved[1] << 8;
            if ((caller != 0xe77du && caller != 0xe784u && caller != 0xe78bu) ||
                !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
                return false;
        } else {
            const uint32_t site = *pc;
            const bool inner_call = site == 0x85e79eu;
            const bool repeat_call = site == 0x85e782u || site == 0x85e789u;
            if ((!inner_call && !repeat_call && site != 0x85e790u) ||
                cpu->S != stack + (inner_call ? 2u : 5u) ||
                !DirectFieldBoundaryReady(cpu, site, 3u, *steps, cap))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, site);
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x20u, 3u, &offset);
            if (!cart || cart->rom[offset + 1u] != (repeat_call ? 0x9bu : 0xa6u) ||
                cart->rom[offset + 2u] != 0xe7u || BoundarySkipsInstruction(&registers))
                return false;
            RunDirectAccountedSpan(cpu, &registers, pc, 0x20u, steps, cap, write_epoch, dynamic_epoch, NULL);
        }
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x85e7adu || (cpu->S != stack && cpu->S != stack + 3u))
        return false;
    const DirectFieldCallFlow sprites = RunDirectFieldCall(cpu, pc, 0x858a2fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (sprites == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (sprites != DIRECT_FIELD_CALL_NEXT || *pc != 0x85e7b1u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x85e7b1u, 0x85e7b7u))
        return true;
    if (*pc != 0x85e7b7u)
        return false;
    const DirectFieldCallFlow upkeep = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (upkeep == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (upkeep != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, cpu->S, 0x85e7bau, 0x97u))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            break;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectBattleResultWindowUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t parent_stack) {
    if (*pc < 0x85ecdbu || *pc > 0x85ecefu || cpu->S > parent_stack ||
        cpu->S < parent_stack - 12u || cpu->DB != 0x7eu || cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859c0bu)
        return false;
    const uint16_t upload_stack = cpu->S;
    const uint32_t upload_caller = Lufia2DecompStackLongReturn(cpu->ram + upload_stack + 4u);
    if (upload_caller != 0x81de50u && upload_caller != 0x81de87u)
        return false;
    if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x85ecefu || !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x859c0cu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x859c0cu, 0x859c1eu))
        return true;
    if (*pc != 0x859c1eu || !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == 0x81de88u && cpu->S == upload_stack + 6u)
        return ResumeDirectBattleResultCycle(cpu, pc, steps, write_epoch, dynamic_epoch, result);
    if (*pc != 0x81de51u || cpu->S != parent_stack - 3u || cpu->ram[cpu->S + 1u] != 0x81u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de51u, 0x81de54u))
        return true;
    if (*pc != 0x81de54u || cpu->S != parent_stack - 2u ||
        !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x60u))
        return false;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectBattleResultWindowLine(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t parent_stack = cpu->S;
    const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81dde7u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return drawn == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeDirectBattleResultWindowUpload(cpu, pc, steps, cap, write_epoch,
            dynamic_epoch, result, parent_stack);
}

static bool ResumeDirectBattleResultCycle(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool start = *pc == 0x81de88u;
    const uint16_t stack = cpu->S - start;
    const long cap = interp_step_cap();
    if ((!start && *pc != 0x81de93u) || !cpu->ram || stack < 0x1fd1u || stack > 0x1fd9u ||
        cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        cpu->m_flag == start || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 2u) != 0x81de0du)
        return false;

    if (start && !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompBattleResultHookOwned) &&
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de88u, 0x81de8eu))
        return true;
    if (*pc == 0x81de95u && cpu->S == stack + 1u &&
        !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleResultHookOwned) &&
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de95u, 0x81de9du))
        return true;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;

    while ((*pc == 0x81de93u && cpu->S == stack) ||
           (*pc == 0x81de8eu && cpu->S == stack + 1u)) {
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleResultHookOwned) &&
            RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81de93u, 0x81de95u))
            return true;
        if (*pc == 0x81de95u &&
            !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleResultHookOwned) &&
            RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81de95u, 0x81de9du))
            return true;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x81de8eu || cpu->S != stack + 1u)
            break;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleResultHookOwned) &&
            RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81de8eu, 0x81de8fu))
            return true;
        if (*pc != 0x81de8fu || cpu->S != stack)
            return false;
        const DirectFieldCallFlow upkeep = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (upkeep == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (upkeep == DIRECT_FIELD_CALL_HANDOFF) {
            if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 3u, 0x81de92u, 0x7eu))
                return true;
            while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                        Lufia2NativeCounterWaitHookOwned))
                    break;
            }
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        }
        if (upkeep != DIRECT_FIELD_CALL_NEXT)
            return false;
        cpu->PB = 0x81u;
    }
    if (*pc != 0x81de9du || cpu->S != stack + 1u ||
        !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x81de0eu || cpu->S != stack + 3u || cpu->DB != 0x7eu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de0eu, 0x81de4du))
        return true;
    if (*pc != 0x81de4du || cpu->S != stack + 3u)
        return false;
    const DirectFieldCallFlow upload = RunDirectFieldCall(cpu, pc, 0x859c08u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (upload == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (upload == DIRECT_FIELD_CALL_HANDOFF) {
        if (*pc == 0x85ecdbu && cpu->S == stack - 3u &&
            RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x85ecefu && cpu->S == stack - 3u) {
            if (!RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x6bu, 0u))
                return false;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
        if (*pc != 0x859c0cu || cpu->S != stack)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x859c0cu, 0x859c1eu))
            return true;
        if (*pc != 0x859c1eu || cpu->S != stack ||
            !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x6bu, 0u))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    } else if (upload != DIRECT_FIELD_CALL_NEXT) {
        return false;
    }
    if (*pc != 0x81de51u || cpu->S != stack + 3u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de51u, 0x81de54u))
        return true;
    if (*pc != 0x81de54u || cpu->S != stack + 4u ||
        !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const DirectFieldCallFlow wait = RunDirectFieldCall(cpu, pc, 0x81de9eu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (wait == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (wait != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack + 1u, 0x81dea1u, cpu->DB))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            break;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectBattleResultExit(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x81dea8u || !cpu->ram || stack != 0x1fd9u ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x62u || cpu->ram[stack + 2u] != 0xddu ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 3u) != 0x890681u ||
        cpu->ram[stack + 6u] != 0x54u || cpu->ram[stack + 7u] != 0x88u)
        return false;

    if (!RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x81dd63u || cpu->S != stack + 2u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81dd63u, 0x81dd7eu))
        return true;
    if (*pc != 0x81dd7eu || cpu->S != stack + 3u ||
        !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x818907u || cpu->S != stack + 5u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818907u, 0x818909u))
        return true;
    if (*pc != 0x818909u || cpu->S != stack + 5u ||
        !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x818855u || cpu->S != stack + 7u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818855u, 0x818859u))
        return true;

    static const struct { uint32_t site, target; uint8_t size; } calls[] = {
        {0x818859u, 0x85edbbu, 3u}, {0x81885du, 0x85eea1u, 3u},
        {0x818861u, 0x81876bu, 2u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (*pc != calls[index].site)
            return false;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, calls[index].target,
            calls[index].size, steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && calls[index].site == 0x818861u &&
            *pc == 0x85ec81u && cpu->S == stack - 1u && cpu->DB == 0x81u &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x81c333u) {
            if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 1u, 0x81c333u, 0x81u))
                return true;
            while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                        Lufia2NativeCounterWaitHookOwned))
                    break;
            }
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        }
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    return false;
}

static bool ResumeDirectBattleResultWindow(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || stack < 0x1fd5u || stack > 0x1fddu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const uint16_t caller = cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8;
    const bool item_list = stack == 0x1fd5u && caller >= 0xdb55u && caller <= 0xdbb7u &&
        (caller - 0xdb55u) % 14u == 0u;
    const bool two_lines = stack == 0x1fd7u && caller == 0xdbebu;
    const bool followup = caller == 0xda9fu || caller == 0xdabau;
    const bool short_result = stack >= 0x1fd9u && (caller == 0xda96u || followup);
    const unsigned root_offset = item_list ? 7u : two_lines ? 5u : 3u;
    if ((!item_list && !two_lines && !short_result) ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + root_offset) != 0x890681u)
        return false;
    if (!RunDirectBattleResultWindowReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != (0x810001u + caller) || cpu->S != stack + 2u)
        return false;
    const uint32_t fixed_draw = two_lines ? 0x81dd57u : followup ? 0x81dac0u : 0x81da9au;
    const uint32_t list_end = 0x81dbb8u;
    const uint32_t draw_begin = two_lines ? 0x81dac6u : *pc;
    const uint16_t parent_stack = two_lines ? stack + 4u : stack + 2u;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, draw_begin, item_list ? list_end : fixed_draw))
        return true;
    const bool list_complete = item_list && *pc == list_end && cpu->S == parent_stack;
    if (!list_complete) {
        if (item_list && (*pc < 0x81db5eu || *pc >= list_end || (*pc - 0x81db5eu) % 14u != 0u))
            return false;
        const uint32_t draw_site = item_list ? *pc : fixed_draw;
        if (*pc != draw_site || cpu->S != parent_stack)
            return false;
        if (RunDirectBattleResultWindowLine(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != draw_site + 3u || cpu->S != parent_stack)
            return false;
    }
    if (two_lines) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81dd5au, 0x81dd5du))
            return true;
        if (*pc != 0x81dd5du || cpu->S != parent_stack)
            return false;
        if (RunDirectBattleResultWindowLine(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x81dd60u || cpu->S != parent_stack)
            return false;
    }
    uint16_t scan_stack = parent_stack;
    if (list_complete) {
        scan_stack += 4u;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81db2fu, 0x81dbbdu))
            return true;
    }
    if (followup || list_complete) {
        if (followup && RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81dac3u, 0x81db3bu))
            return true;
        if (*pc != 0x81db3bu || cpu->S != scan_stack - 4u)
            return false;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x81f7cau, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x81db3eu)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81db3eu, 0x81dbe6u))
            return true;
        uint32_t line_site = 0x81dbe6u;
        uint16_t line_stack = scan_stack - 2u;
        if (*pc == 0x81db49u) {
            line_stack = cpu->S;
            if (line_stack != scan_stack && line_stack != scan_stack - 4u)
                return false;
            const DirectFieldCallFlow sound = RunDirectFieldCall(cpu, pc, 0x80953bu, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (sound == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = 0x81u;
            if (sound == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (sound != DIRECT_FIELD_CALL_NEXT || *pc != 0x81db4du)
                return false;
            line_site = 0x81db50u;
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x81db4du, line_site))
                return true;
        }
        if (*pc != line_site || cpu->S != line_stack)
            return false;
        if (RunDirectBattleResultWindowLine(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != line_site + 3u || cpu->S != line_stack)
            return false;
    }
    const uint16_t wait_stack = cpu->S - 5u;
    const DirectFieldCallFlow wait = RunDirectFieldCall(cpu, pc, 0x81de9eu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (wait == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (wait != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, wait_stack, 0x81dea1u, cpu->DB))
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

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
static bool ResumeDirectPaletteFadeExit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const uint32_t sites[] = {
        0x868b30u, 0x868b31u, 0x82871fu, 0x829b0fu,
        0x82a441u, 0x82a443u, 0x828b08u, 0x828b0au,
    };
    for (unsigned index = 0u; index < sizeof sites / sizeof sites[0]; ++index) {
        const uint32_t site = sites[index];
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return RunDirectMenuInputResume(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectPaletteFadeFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x868b27u && *pc != 0x868b2bu) ||
        !cpu->ram || cpu->S != 0x1feeu || cpu->PB != 0x86u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff0u) != 0x82871eu ||
        cpu->ram[0x1ff3u] != 0x0eu || cpu->ram[0x1ff4u] != 0x9bu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    const long cap = interp_step_cap();
    while (*pc == 0x868b2bu || *pc == 0x868b2eu) {
        const uint32_t site = *pc;
        if (!DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap,
                Lufia2DecompMenuFadeHookOwned))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME)
    if (*pc == 0x868b30u)
        return ResumeDirectPaletteFadeExit(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
    if (*pc != 0x868b27u)
        return false;
    const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x868b55u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectMenuDisplayFadeBoundary);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (*pc == 0x868b48u)
        return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeDirectPaletteCursor(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x828b22u || !cpu->ram || cpu->PB != 0x82u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff7u] != 0x98u || cpu->ram[0x1ff8u] != 0x9au ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    const bool palette = stack == 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0x45u && cpu->ram[0x1ff6u] == 0xa4u;
    const bool category = stack == 0x1ff2u &&
        ((cpu->ram[0x1ff3u] == 0x2au && cpu->ram[0x1ff4u] == 0xbfu) ||
         (cpu->ram[0x1ff3u] == 0x9eu && cpu->ram[0x1ff4u] == 0xa8u)) &&
        cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u;
    if (!palette && !category)
        return false;
    const long cap = interp_step_cap();
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x828b0cu || site == 0x828b1cu)
            return RunDirectMenuInputResume(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (site == 0x828b36u)
            return RunDirectMenuRedraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        const bool sound = (site >= 0x80953bu && site <= 0x809553u) ||
            (site >= 0x8099fdu && site <= 0x809a33u);
        const bool cursor = (site >= 0x828720u && site <= 0x828827u) ||
            (site >= 0x828892u && site <= 0x82891du) ||
            (site >= 0x828000u && site <= 0x828027u);
        const bool menu_loop = (palette && (site == 0x82a446u || site == 0x82a441u ||
            site == 0x82a443u)) || (category && ((site >= 0x82bf28u && site <= 0x82bf3fu) ||
            (site >= 0x82a89cu && site <= 0x82a8b7u)));
        const bool input = (site >= 0x828b22u && site <= 0x828b4au) ||
            site == 0x828b08u || site == 0x828b0au || menu_loop;
        if ((!sound && !cursor && !input) || cpu->S < 0x1fc0u ||
            cpu->S > stack + (menu_loop ? 2u : 0u) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        if (sound && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompSoundBoundaryHookOwned))
            continue;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S + 2u > stack +
                (site == 0x828b44u || site == 0x828b47u || site == 0x828b4au ? 2u : 0u) ||
                interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > stack || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectPalettePanelSpan);
    }
    return true;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
bool Lufia2DecompMenuRectangleHookOwned(uint32_t, InterpPreOpcodeHook);

static bool ResumeDirectEquipmentSlideReturn(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x828b07u || !cpu->ram || cpu->S != 0x1fecu || cpu->PB != 0x82u ||
        cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1fedu] != 0xf8u || cpu->ram[0x1feeu] != 0x89u ||
        cpu->ram[0x1fefu] != 0xc2u || cpu->ram[0x1ff0u] != 0x9fu ||
        cpu->ram[0x1ff1u] != 0x1au || cpu->ram[0x1ff2u] != 0xb8u ||
        cpu->ram[0x1ff3u] != 0xe3u || cpu->ram[0x1ff4u] != 0xb7u)
        return false;
    const long cap = interp_step_cap();
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x828b0cu || site == 0x828b1cu)
            return RunDirectMenuInputResume(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        const bool redraw = (site >= 0x829fc3u && site <= 0x829ffau) ||
            (site >= 0x8283b5u && site <= 0x82841du) ||
            (site >= 0x82810eu && site <= 0x828258u) ||
            (site >= 0x828c43u && site <= 0x828ce8u) ||
            (site >= 0x868cf5u && site <= 0x868d46u) ||
            (site >= 0x82be04u && site <= 0x82be70u) ||
            (site >= 0x829302u && site <= 0x829312u) ||
            (site >= 0x82bc96u && site <= 0x82bcb5u) ||
            (site >= 0x828579u && site <= 0x8285d1u) ||
            (site >= 0x8293f6u && site <= 0x82942eu) ||
            (site >= 0x81f1abu && site <= 0x81f2e6u) ||
            (site >= 0x808878u && site <= 0x808e15u) ||
            (site >= 0x82b81bu && site <= 0x82b882u);
        const bool returning = site == 0x828b07u || site == 0x8289f9u ||
            site == 0x828b08u || site == 0x828b0au;
        bool (*owns_hook)(uint32_t, InterpPreOpcodeHook) = NULL;
#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN)
    if (site == 0x868333u || site == 0x868352u || site == 0x8682fcu)
        owns_hook = Lufia2DecompSelectResumeHookOwned;
#endif
        if (site >= 0x8283b5u && site <= 0x8283e9u)
            owns_hook = Lufia2DecompMenuRectangleHookOwned;
        const uint16_t stack_limit = site == 0x82b81bu ? 0x1ff2u : 0x1ff0u;
        if ((!redraw && !returning) || cpu->S < 0x1fc0u || cpu->S > stack_limit ||
            !DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap, owns_hook))
            return false;
        if (owns_hook && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook))
            continue;
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
        if (site == 0x808922u && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                MenuWindowNumberHookOwned))
            continue;
#endif
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S + 2u > (site == 0x829ffau ? 0x1ff2u : 0x1ff0u) ||
                interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > 0x1ff0u || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectPalettePanelSpan);
    }
    return true;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && \
    defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeDirectMenuMosaicFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x8297f8u || (stack != 0x1ff2u && stack != 0x1feau) ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D)
        return false;

    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x8297ecu, 0x8297ffu))
        return true;
    if (*pc == 0x8297f4u && cpu->S == stack) {
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x868b55u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b55u)
            return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        return false;
    }

    if (*pc != 0x8297ffu || cpu->S != stack + 2u || interp_owner_crossed(cpu->S + 2u) ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool ResumeDirectMenuSpriteMotion(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (*pc != 0x829396u || !cpu->ram || stack != 0x1fecu ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x10u ||
        cpu->ram[stack + 2u] != 0xacu || interp_owner_crossed(stack + 2u))
        return false;

    while (cpu->S == stack) {
        const uint32_t site = *pc;
        if (site == 0x829392u) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x868b55u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b55u)
                return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        const bool poll = site == 0x829396u || site == 0x829384u;
        uint8_t opcode;
        unsigned length;
        switch (site) {
        case 0x829380u: opcode = 0x22u; length = 4u; break;
        case 0x829384u: opcode = 0xadu; length = 14u; break;
        case 0x829396u: opcode = 0xadu; length = 5u; break;
        case 0x82939bu: opcode = 0x60u; length = 1u; break;
        default:
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x829384u, 0x829392u))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart || BoundarySkipsInstruction(&registers))
            return false;
        if (opcode == 0x22u &&
            (cart->rom[offset + 1u] != 0x4bu || cart->rom[offset + 2u] != 0x8bu ||
             cart->rom[offset + 3u] != 0x82u))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, poll ? RunDirectMenuFrameCountdownPoll : NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (opcode == 0x22u &&
            RunDirectMenuButtonsReset(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_SAVE_BUFFER_SPANS)
static int RunDirectNameSaveBuffer(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    const int cycles = Lufia2DecompRunSaveBufferSpan(registers, cpu, site, opcode);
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

static bool ResumeDirectNameConfirmation(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if ((*pc != 0x82eb9fu && *pc != 0x82ebbfu) || !cpu->ram || cpu->PB != 0x82u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !((stack == 0x1ff1u && cpu->DB == 0x83u) ||
          (stack == 0x1fedu && cpu->DB == 0x87u)) ||
        cpu->ram[stack + 1u] != 0x45u || cpu->ram[stack + 2u] != 0xebu ||
        (stack == 0x1ff1u && (cpu->ram[stack + 3u] != 0xbfu || cpu->ram[stack + 4u] != 0xe8u)) ||
        (stack == 0x1fedu && (cpu->ram[stack + 3u] != 0x94u || cpu->ram[stack + 4u] != 0xe9u)))
        return false;
    const long cap = interp_step_cap();
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN)
        if (site == 0x868b48u)
            return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (site == 0x868b55u)
            return ResumeDirectMenuSpriteFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
        uint32_t target = 0u;
        uint8_t width = 2u;
        switch (site) {
        case 0x82ebb8u: target = 0x82895bu; break;
        case 0x82ebbbu: target = 0x868b55u; width = 3u; break;
        case 0x82eb55u: target = 0x82efc5u; break;
        case 0x82eb5bu: target = 0x8288a0u; break;
        case 0x82eb61u: target = 0x8090c9u; width = 3u; break;
        case 0x82eb74u: target = 0x80953bu; width = 3u; break;
        case 0x82eb7eu: target = 0x829330u; break;
        case 0x8090d3u: target = 0x8eba0du; width = 3u; break;
        case 0x8090d7u: target = 0x85c954u; width = 3u; break;
        case 0x8090dcu: target = 0x809184u; break;
        case 0x85c9afu: case 0x85c9b7u: case 0x85c9bfu: case 0x85c9c7u:
        case 0x85c9cfu: case 0x85c9d7u: case 0x85c9dfu:
            target = 0x85ca22u; break;
        case 0x85c9e7u: target = 0x85cb7bu; break;
        case 0x85ca16u: target = 0x85de6cu; width = 3u; break;
        case 0x85ca22u: target = 0x85cc69u; break;
        case 0x85cac4u: case 0x85cacau: case 0x85cad0u: case 0x85cad6u:
        case 0x85cadcu: case 0x85cae2u: case 0x85cae8u: case 0x85caecu:
            target = 0x85cbd2u; break;
        case 0x809186u: case 0x8090fcu: target = 0x8091d3u; break;
        case 0x809192u: case 0x8091a5u: target = 0x808299u; width = 3u; break;
        case 0x80919bu: target = 0x8082e7u; width = 3u; break;
        case 0x8091b9u: target = 0x8090fcu; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, width,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = (uint8_t)(site >> 16);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            continue;
        }
        const bool name = site >= 0x82eb46u && site <= 0x82ebd0u;
        const bool save_record = (site >= 0x85c954u && site <= 0x85cccdu) ||
            (site >= 0x85de6cu && site <= 0x85de8du);
        const bool save_file = (site >= 0x8090c9u && site <= 0x8090e4u) ||
            (site >= 0x8090fcu && site <= 0x80911bu) ||
            (site >= 0x809184u && site <= 0x8091deu);
        if ((!name && !save_record && !save_file) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        if (site == 0x85c954u && (cpu->S != stack - 12u ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x8090dau))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        DirectAccountedSpan span = NULL;
#if defined(LUFIA2_HAVE_SAVE_BUFFER_SPANS)
        if (save_record)
            span = RunDirectNameSaveBuffer;
#endif
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, span);
    }
    return true;
}

static bool ResumeDirectNameCounterCaller(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    const bool secondary = *pc == 0x82eb0bu;
    if ((!secondary && *pc != 0x82ecccu) || !cpu->ram ||
        cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !((stack == 0x1fefu && cpu->DB == 0x87u) ||
          (secondary && stack == 0x1ff3u && cpu->DB == 0x83u)))
        return false;
    const uint16_t caller = cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8;
    if (caller != (secondary ? (stack == 0x1fefu ? 0xe994u : 0xe8bfu) : 0xe96au))
        return false;

    const uint32_t loop = secondary ? 0x82eb08u : 0x82ecc9u;
    const uint32_t end = secondary ? 0x82eb9au : 0x82ecf3u;
    while (cpu->S == stack) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, loop, end))
            return true;
        const uint32_t site = *pc;
        uint32_t target;
        unsigned frame_size = 2u;
        if (!secondary && site == 0x82ece9u) {
            if (interp_owner_crossed(stack + 2u) ||
                !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, site);
            unsigned offset;
            if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x60u, 1u, &offset))
                return false;
            RunDirectFieldBoundary(cpu, &registers, site, 0x60u, 6u,
                steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x82e96bu || cpu->S != stack + 2u)
                return false;
            goto resume_alternate_menu;
        }
        switch (site) {
        case 0x82ecc9u: case 0x82eb08u: target = 0x828b08u; break;
        case 0x82eb2au: target = 0x82895bu; break;
        case 0x82eb2du: target = 0x868b55u; frame_size = 3u; break;
        case 0x82eb87u: case 0x82eceau: target = 0x868b32u; frame_size = 3u; break;
        case 0x82eb8du: case 0x82eceeu: target = 0x82838fu; break;
        case 0x82eb91u: target = 0x82f3ddu; break;
        case 0x82eb94u: target = 0x82f3fcu; break;
        case 0x82ecdeu: target = 0x80953bu; frame_size = 3u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_NEXT)
            cpu->PB = 0x82u;
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b48u &&
            (target == 0x828b08u || target == 0x868b32u || target == 0x868b55u))
            return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }

    return false;

resume_alternate_menu:
    while (cpu->S == stack + 2u) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x82e96bu, 0x82e988u))
            return true;
        const uint32_t site = *pc;
        if (site != 0x82e981u && site != 0x82e984u)
            return false;
        const bool update_frame = site == 0x82e984u;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc,
            update_frame ? 0x868b55u : 0x82895bu, update_frame ? 3u : 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && update_frame && *pc == 0x868b48u)
            return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
        cpu->PB = 0x82u;
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
static bool ResumeDirectSceneFadeReturn(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8eb2ebu || !cpu->ram || cpu->S != 0x1ffcu ||
        cpu->PB != 0x8eu || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || interp_owner_crossed(0x1fffu) ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x83806cu)
        return false;

    static const struct { uint32_t site; uint16_t operand; uint8_t opcode, length; } tail[] = {
        {0x8eb2ebu, 0x0010u, 0xe2u, 2u},
        {0x8eb2edu, 0u, 0x6bu, 1u},
        {0x83806du, 0xff94u, 0x82u, 3u},
    };
    const long cap = interp_step_cap();
    for (unsigned index = 0u; index < sizeof tail / sizeof tail[0]; ++index) {
        const uint32_t site = tail[index].site;
        const unsigned length = tail[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = tail[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        uint8_t native_opcode;
        if (!cart || BoundarySkipsInstruction(&registers) ||
            !Lufia2FindNativeOpcode(cpu, site, &native_opcode) || native_opcode != opcode)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte) {
            if (cart->rom[offset + byte] != (uint8_t)(tail[index].operand >> (8u * (byte - 1u))))
                return false;
        }
        registers.write_word = bridge_bus_write_word;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return *pc == 0x838004u && cpu->S == 0x1fffu &&
        RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
static bool ResumeDirectSceneBrightnessReturn(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8eb2c2u || !cpu->ram || cpu->S != 0x1ffcu ||
        cpu->PB != 0x8eu || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x83806cu)
        return false;

    const long cap = interp_step_cap();
    while (*pc >= 0x8eb2c2u && *pc < 0x8eb2e6u) {
        const uint32_t site = *pc;
        if (site == 0x8eb2ceu || site == 0x8eb2e2u) {
            const uint32_t target = site == 0x8eb2ceu ? 0x808285u : 0x80ed9cu;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF &&
                ResumeDirectReloadTilemap(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != site + 4u || cpu->S != 0x1ffcu)
                return false;
            continue;
        }
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x8eb2c2u, 0x8eb2e6u))
            return true;
        if (*pc == site)
            return false;
    }

    /* The paired attribute builder leaves its program bank cached. */
    if (*pc == 0x8eb2e6u && cpu->S == 0x1ffcu && cpu->PB == 0x80u)
        cpu->PB = 0x8eu;
    while (*pc == 0x8eb2e6u || *pc == 0x8eb2e9u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2NativeSceneWaitHookOwned))
            return false;
    }
    return *pc == 0x8eb2ebu &&
        ResumeDirectSceneFadeReturn(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
static bool ResumeDirectFieldSceneEntry(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x838069u || cpu->S != 0x1fffu || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;

    const long cap = interp_step_cap();
    const DirectFieldCallFlow scene = RunDirectFieldCall(cpu, pc, 0x8eb28fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (scene == DIRECT_FIELD_CALL_FINISHED ||
        FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (scene != DIRECT_FIELD_CALL_HANDOFF ||
        (*pc != 0x80cbaeu && *pc != 0x80cc25u) || cpu->S != 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau) != 0x8eb2aeu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x83806cu)
        return false;
    if (ResumeDirectFieldEventTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x8eb2afu || cpu->S != 0x1ffcu)
        return false;

    while (*pc >= 0x8eb2afu && *pc < 0x8eb2bdu) {
        const uint32_t site = *pc;
        if (site == 0x8eb2b2u || site == 0x8eb2b9u) {
            const DirectFieldCallFlow upload = RunDirectFieldCall(cpu, pc, 0x80f47au, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (upload == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (upload != DIRECT_FIELD_CALL_NEXT || *pc != site + 4u)
                return false;
            continue;
        }
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x8eb2afu, 0x8eb2bdu))
            return true;
        if (*pc == site)
            return false;
    }

    if (*pc == 0x8eb2bdu && cpu->S == 0x1ffcu && cpu->PB == 0x80u)
        cpu->PB = 0x8eu;
    while (*pc == 0x8eb2bdu || *pc == 0x8eb2c0u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeSceneWaitHookOwned))
            return false;
    }
    return *pc == 0x8eb2c2u &&
        ResumeDirectSceneBrightnessReturn(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG && \
    defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleSetupWait(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x8181e3u || !cpu->ram || stack != 0x1fdeu ||
        cpu->PB != 0x81u || cpu->DB != 0x97u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x51u || cpu->ram[stack + 2u] != 0x88u)
        return false;

    const long cap = interp_step_cap();
    while (*pc >= 0x8181d1u && *pc < 0x8181e5u) {
        const uint32_t site = *pc;
        if (site == 0x8181d6u) {
            const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81d9d0u, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (drawn == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != 0x8181d9u || cpu->S != stack)
                return false;
            continue;
        }
        if (site == 0x8181dfu) {
            if (!RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x22u, 0x85ec81u))
                return false;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result) ||
                ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 3u, 0x8181e2u, 0x97u))
                return true;
            if (*pc == 0x81b5c4u &&
                ResumeDirectBattleFrameSprites(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                        Lufia2NativeCounterWaitHookOwned))
                    return false;
            }
            if (*pc != 0x85ec9au || cpu->S != stack - 3u ||
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x8181e2u ||
                !RunDirectBattlePreparedCommandBoundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x6bu, 0u))
                return false;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x8181d1u, 0x8181e5u))
            return true;
        if (*pc == site)
            return false;
    }
    return false;
}
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectBattleCommandQueue(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);
#endif

static bool ResumeDirectBattleOpeningFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address) {
    if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack, return_address, 0x97u))
        return true;
    if (*pc == 0x81b5c4u &&
        ResumeDirectBattleFrameSprites(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2NativeCounterWaitHookOwned))
            return false;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectBattleOpeningFill(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x81e7d2u || !cpu->ram || stack != 0x1fd0u ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x76u ||
        cpu->ram[stack + 2u] != 0xe6u || cpu->ram[stack + 11u] != 0x0fu ||
        cpu->ram[stack + 12u] != 0x89u || cpu->ram[stack + 13u] != 0xc3u ||
        cpu->ram[stack + 14u] != 0x88u)
        return false;
    const uint16_t refresh_stack = stack + 10u;
    const uint16_t caller_stack = refresh_stack + 2u;
    if (RunDirectBattleRefreshTurnSpan(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, refresh_stack, 0x81def3u, 0x818910u))
        return true;
    if (*pc != 0x818910u || cpu->S != caller_stack)
        return false;

    const DirectFieldCallFlow rows = RunDirectFieldCall(cpu, pc, 0x859dd4u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (rows == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
    if (rows == DIRECT_FIELD_CALL_HANDOFF && ResumeDirectBattleCommandQueue(cpu, pc, steps,
            cap, write_epoch, dynamic_epoch, result))
        return true;
#else
    if (rows != DIRECT_FIELD_CALL_NEXT)
        return false;
#endif
    if (*pc != 0x818914u || cpu->S != caller_stack)
        return false;

    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return frame == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeDirectBattleOpeningFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, caller_stack - 3u, 0x818917u);
}

static bool ResumeDirectBattleSetupExit(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x8181e5u || !cpu->ram || stack != 0x1fdeu ||
        cpu->PB != 0x81u || cpu->DB != 0x97u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x51u ||
        cpu->ram[stack + 2u] != 0x88u || interp_owner_crossed(stack + 2u))
        return false;

    const long cap = interp_step_cap();
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (interp_owner_crossed(stack + 2u) ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap) ||
        BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x818852u || cpu->S != stack + 2u)
        return false;

    const DirectFieldCallFlow main = RunDirectFieldCall(cpu, pc, 0x81886fu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (main == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (main == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x81e7d2u)
        return ResumeDirectBattleOpeningFill(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    const uint16_t upkeep_stack = stack - 5u;
    if (main != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ec81u ||
        cpu->S != upkeep_stack || cpu->ram[upkeep_stack + 4u] != 0xa0u ||
        cpu->ram[upkeep_stack + 5u] != 0x88u)
        return false;
    return ResumeDirectBattleOpeningFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, upkeep_stack, 0x81c75fu);
}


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
        if (*pc != returns[index] || !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x6bu))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81a830u, 0x81a831u))
        return true;
    if (*pc != 0x81a831u || !RunDirectBattleResultWindowReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x60u))
        return false;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

bool Lufia2DecompBattleActionCopyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompBattleActionParameterHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool ResumeDirectBattleCommandPhase(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    if (*pc == 0x81b0c1u &&
        ResumeDirectBattlePresentationReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    const bool target_selected = *pc == 0x81cd3bu;
    const bool execute_turn = *pc == 0x818918u || *pc == 0x81892eu;
    switch (*pc) {
    case 0x81c760u: case 0x81c776u: case 0x81c7b3u: case 0x81cb48u: case 0x81cb57u:
    case 0x81c7bfu: case 0x81c7d8u: case 0x81cd3bu:
    case 0x81cb76u: case 0x818918u: case 0x81892eu:
        break;
    default:
        return false;
    }
    const uint16_t stack = cpu->S;
    const uint16_t command_stack = stack + (target_selected ? 4u : 0u);
    const uint16_t caller = target_selected ? 0xcabfu : execute_turn ? 0x88c3u : 0x88a0u;
    if (!cpu->ram || (command_stack != 0x1fdcu && command_stack != 0x1fdfu && command_stack != 0x1fe0u) ||
        cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        (cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8) != caller)
        return false;

    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        const bool action_clear = execute_turn && site >= 0x85ccceu && site <= 0x85cce2u;
        const bool resolve_action = execute_turn && site >= 0x85d22au && site <= 0x85d710u;
        const bool place_targets = execute_turn && site >= 0x85cf0eu && site <= 0x85cf67u;
        const bool alternate_action_tail = execute_turn && site >= 0x85ce43u && site <= 0x85ce6eu;
        const bool action_prepare = execute_turn && site >= 0x81a79au && site <= 0x81a863u;
        const bool action_dispatch = execute_turn && (site == 0x81a864u ||
            (site >= 0x81a8a8u && site <= 0x81a967u) ||
            (site >= 0x81aa1bu && site <= 0x81aa72u) ||
            (site >= 0x81b079u && site <= 0x81b089u));
        const bool action_record = execute_turn && site >= 0x85cdaau && site <= 0x85ce20u;
        const bool action_work = execute_turn && site >= 0x85cd8cu && site < 0x85cdaau;
        bool (*action_hook)(uint32_t, InterpPreOpcodeHook) = action_record || action_work
            ? Lufia2DecompBattleActionCopyHookOwned : NULL;
        if (resolve_action)
            action_hook = Lufia2DecompBattleActionParameterHookOwned;
#if defined(LUFIA2_ACTION_CLEAR_CLOCK_H)
        if (action_clear)
            action_hook = Lufia2DecompActionClearStepHookOwned;
#endif
        if (action_hook && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, action_hook))
            continue;
        if (site == 0x85ec81u) {
            uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
            unsigned frame_depth = caller == 0x81cbf0u ? 5u : 3u;
            if (target_selected) {
                if (caller == 0x81d4e4u)
                    frame_depth = 8u;
                else if (caller == 0x81d19du)
                    frame_depth = 7u;
                else
                    frame_depth = 5u;
            }
            const bool action_frame = execute_turn &&
                ((caller == 0x818a5bu && cpu->S == stack - 22u && cpu->DB == 0x7eu) ||
                 (caller == 0x859664u && cpu->S == stack - 23u && cpu->DB == 0x85u));
            if (!action_frame && (cpu->S != stack - frame_depth || cpu->DB != 0x97u))
                return false;
            if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, cpu->S, caller, cpu->DB))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site == 0x85ec94u || site == 0x85ec96u || site == 0x85ec98u) {
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2NativeCounterWaitHookOwned))
                return false;
            continue;
        }
        if (site >= 0x85ecdbu && site < 0x85ecefu) {
            if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site == 0x81be58u && cpu->DB == 0x97u &&
            (cpu->S == 0x1fd6u || cpu->S == 0x1fd8u)) {
            const uint16_t return_slot = cpu->S + 1u;
            const uint16_t saved_return = cpu->ram[return_slot] | (uint16_t)cpu->ram[return_slot + 1u] << 8;
            if (saved_return != 0xcbb1u && saved_return != 0xcbdfu)
                return false;
            if (RunDirectBattleTimedTileBlock(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, 0x97u, saved_return))
                return true;
            if (*pc != (0x810000u | ((uint32_t)saved_return + 1u)))
                return false;
            continue;
        }
        if (site == 0x81cb99u) {
            if (ResumeDirectBattleCommandDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != site)
                continue;
        }
        if ((site == 0x81cb99u || site == 0x81cbb8u) &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompCommandTileHookOwned))
            continue;
        if (site == 0x81cbb2u && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleCommandLoopHookOwned))
            continue;
#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
        if ((site == 0x859ddau || site == 0x859df0u) &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompTurnDisplayRegionHookOwned))
            continue;
#endif
        if (site == 0x80834cu && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleMultiplyHookOwned))
            continue;
        uint32_t target = 0u;
        uint8_t frame_size = 3u;
        switch (site) {
        case 0x81c768u: case 0x81c7c4u: target = 0x859b67u; break;
        case 0x81c7bfu: target = 0x81dea9u; frame_size = 2u; break;
        case 0x81c7c8u: target = 0x859c08u; break;
        case 0x81c7e6u: target = 0x808e9du; break;
        case 0x81c7ecu: target = 0x859c92u; break;
        case 0x81c7f4u: target = 0x859326u; break;
        case 0x81c7f8u: target = 0x81cb77u; frame_size = 2u; break;
        case 0x81cb83u: target = 0x81b974u; frame_size = 2u; break;
        case 0x81cb86u: target = 0x81b9afu; break;
        case 0x81cbafu: case 0x81cbddu: target = 0x81be58u; frame_size = 2u; break;
        case 0x81cbe0u: target = 0x859dd4u; break;
        case 0x81cbe4u: target = 0x81d9d0u; frame_size = 2u; break;
        case 0x81cd3bu: target = 0x80953bu; break;
        case 0x81cd5eu: target = 0x81f291u; break;
        case 0x81cd90u: target = 0x81d4e0u; frame_size = 2u; break;
        case 0x81cef3u: target = 0x81d12fu; frame_size = 2u; break;
        case 0x81e1f8u: case 0x81e2dcu: target = 0x81e808u; frame_size = 2u; break;
        case 0x81e235u: case 0x81e25bu: target = 0x81e2c8u; frame_size = 2u; break;
        case 0x81e238u: case 0x81e25eu: case 0x81e2a9u:
            target = 0x81e308u; frame_size = 2u; break;
        case 0x81e318u: target = 0x80834cu; break;
        case 0x81e32au: target = 0x808378u; break;
        case 0x81dec6u: target = 0x81e3ecu; frame_size = 2u; break;
        case 0x81dedcu: case 0x81df8fu: target = 0x81e4d1u; frame_size = 2u; break;
        case 0x81e524u: case 0x81e53bu: target = 0x81e542u; frame_size = 2u; break;
        case 0x81e532u: target = 0x81e570u; frame_size = 2u; break;
        case 0x859decu: target = 0x85ecdbu; break;
        case 0x818877u: target = 0x85ecf0u; break;
        case 0x818894u: target = 0x859236u; break;
        case 0x81889au: target = 0x8596a2u; break;
        case 0x81889eu: target = 0x81c739u; frame_size = 2u; break;
        case 0x8188d0u: target = 0x81c240u; frame_size = 2u; break;
        case 0x8188a1u: target = 0x8596b0u; break;
        case 0x8188a5u: target = 0x859275u; break;
        case 0x8188a9u: target = 0x81c294u; frame_size = 2u; break;
        case 0x8188b3u: target = 0x81c254u; frame_size = 2u; break;
        case 0x8188b9u: target = 0x85ab78u; break;
        case 0x8188bdu: target = 0x8589e5u; break;
        case 0x8188c1u: target = 0x81890au; frame_size = 2u; break;
        case 0x81890au: target = 0x81c2e3u; frame_size = 2u; break;
        case 0x81890du: case 0x81894bu: target = 0x81dee9u; frame_size = 2u; break;
        case 0x818910u: case 0x818959u: target = 0x859dd4u; break;
        case 0x81e674u: target = 0x81e7d2u; frame_size = 2u; break;
        case 0x81e6eeu: case 0x81e711u: case 0x81e735u:
            target = 0x81e2afu; frame_size = 2u; break;
        case 0x818914u: target = 0x85ec81u; break;
        case 0x818925u: target = 0x85cdaau; break;
        case 0x85cdb5u: case 0x85cddfu: target = 0x85cdfau; frame_size = 2u; break;
        case 0x81892bu: target = 0x81a79au; frame_size = 2u; break;
        case 0x81a79au: case 0x85cdd0u: target = 0x85ccceu; break;
        case 0x81a7c1u: target = 0x81b2b5u; break;
        case 0x81a7f9u: case 0x81a800u: case 0x81a815u: target = 0x85cdd0u; break;
        case 0x81a80eu: target = 0x81b1a3u; break;
        case 0x81a823u: target = 0x81b1c9u; break;
        case 0x81a82cu: target = 0x81a832u; break;
        case 0x81a832u: target = 0x85cd8cu; break;
        case 0x81a841u: target = 0x81b228u; frame_size = 2u; break;
        case 0x81a850u: case 0x81a936u: target = 0x81b2b5u; break;
        case 0x81a8b3u: case 0x81a949u: case 0x81aa24u: case 0x81aa39u: target = 0x81f1c5u; break;
        case 0x81a928u: case 0x81a95du: case 0x81aa6au: target = 0x81fac9u; break;
        case 0x81aa2au: target = 0x859510u; break;
        case 0x81aa53u: target = 0x81f15bu; break;
        case 0x81a963u: case 0x81aa6eu: target = 0x81b057u; break;
        case 0x81b079u: target = 0x85ce21u; break;
        case 0x81b07du: target = 0x85cd9bu; break;
        case 0x81b081u: target = 0x8595feu; break;
        case 0x81b085u: target = 0x81b08au; break;
        case 0x85d250u: case 0x85d275u: case 0x85d28eu: case 0x85d2b8u:
        case 0x85d2e2u: case 0x85d30eu:
            target = 0x80834cu; break;
        case 0x85d324u: case 0x85d409u: case 0x85d43bu: target = 0x808299u; break;
        case 0x85d361u: case 0x85d3b2u: target = 0x80834cu; break;
        case 0x85d374u: case 0x85d3c5u: target = 0x85dc6fu; break;
        case 0x85d538u: target = 0x85db6du; break;
        case 0x85d546u: case 0x85d5aeu: target = 0x80834cu; break;
        case 0x85d554u: target = 0x85de1eu; break;
        case 0x85d569u: target = 0x85da5fu; break;
        case 0x85d68au: target = 0x81f4d5u; break;
        case 0x85d6acu: target = 0x85d9f0u; break;
        case 0x85d6c3u: target = 0x81fbdbu; break;
        case 0x85d6eeu: target = 0x81fb1au; break;
        case 0x85cf2eu: target = 0x85d025u; frame_size = 2u; break;
        case 0x85cf37u: case 0x85cf50u: target = 0x85d0cdu; frame_size = 2u; break;
        case 0x85cf3cu: case 0x85cf56u: target = 0x85d94fu; frame_size = 2u; break;
        case 0x85ce56u: target = 0x85cf68u; frame_size = 2u; break;
        case 0x85ce59u: target = 0x85d025u; frame_size = 2u; break;
        case 0x85ce61u: target = 0x85d0cdu; frame_size = 2u; break;
        case 0x85ce64u: target = 0x85d94fu; frame_size = 2u; break;
        case 0x81892eu: target = 0x8593b7u; break;
        case 0x818940u: target = 0x81c600u; frame_size = 2u; break;
        case 0x818943u: target = 0x859099u; break;
        case 0x818947u: target = 0x858f67u; break;
        case 0x81c76cu: target = 0x859c7bu; break;
        case 0x81c784u: target = 0x81b974u; frame_size = 2u; break;
        case 0x81c787u: target = 0x81b9afu; break;
        case 0x81c7a0u: target = 0x85a804u; break;
        case 0x81c7a4u: target = 0x81e872u; frame_size = 2u; break;
        case 0x81c7a9u: case 0x81cb4du: target = 0x859b0bu; break;
        case 0x81c7b3u: target = 0x81eb93u; break;
        case 0x81c7b7u: case 0x81cb5bu: target = 0x858a2fu; break;
        case 0x81cb48u: target = 0x81e877u; frame_size = 2u; break;
        case 0x81cb57u: target = 0x81ebf4u; break;
        case 0x81cb64u: target = 0x858a39u; break;
        case 0x81cb68u: target = 0x8589e5u; break;
        case 0x81c772u: case 0x81c7afu: case 0x81c7bbu: case 0x81c7d4u:
        case 0x81cb53u: case 0x81cb72u: case 0x81cbedu:
            target = 0x85ec81u;
            break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = (uint8_t)(site >> 16);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            continue;
        }
        const bool command = (site >= 0x81c760u && site < 0x81c7fbu) ||
            (site >= 0x81cb48u && site <= 0x81cbf0u) ||
            (site >= 0x81cd3bu && site <= 0x81cef6u) ||
            site == 0x81cb76u || (site >= 0x818877u && site <= 0x8188d3u) ||
            (site >= 0x81890au && site <= 0x81895du);
        const bool upload = (site >= 0x859b0bu && site <= 0x859b21u) ||
            (site >= 0x859b67u && site <= 0x859b7du) ||
            (site >= 0x859c08u && site <= 0x859c1eu) ||
            (site >= 0x859c7bu && site <= 0x859ca8u) ||
            (site >= 0x859dd4u && site <= 0x859e04u) || site == 0x85ecefu;
        const bool render = (site >= 0x81dea9u && site <= 0x81dfa1u) ||
            (site >= 0x81e1b5u && site <= 0x81e38eu) ||
            (site >= 0x81e503u && site <= 0x81e592u) ||
            (site >= 0x81e808u && site <= 0x81e834u);
        const bool arithmetic = site >= 0x80834cu && site <= 0x80844fu;
        bool refresh = false;
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        refresh = DirectBattleRefreshTurnSite(site);
#endif
        if (!command && !upload && !render && !arithmetic && !refresh && !action_record && !action_work && !action_clear && !action_prepare && !action_dispatch && !resolve_action && !place_targets && !alternate_action_tail)
            return false;
        if (render && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompCommandRenderingHookOwned))
            continue;
        if ((render || arithmetic || refresh) && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleTurnSupportHookOwned))
            continue;
        if (!DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap,
                action_hook ? action_hook : render ? Lufia2DecompCommandRenderingHookOwned : NULL))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, NULL);
    }
    return true;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
bool Lufia2DecompBackgroundWordHookOwned(uint32_t, InterpPreOpcodeHook);

static bool ResumeDirectBattleBackgroundReturn(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x81ba0cu || !cpu->ram || stack < 0x1fd9u || stack > 0x1ff0u ||
        cpu->PB != 0x81u || cpu->DB != 0x97u || cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x8186c3u)
        return false;
    const long cap = interp_step_cap();
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x85ec81u) {
            if (ResumeDirectBattleOpeningFrame(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack, 0x818745u))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site == 0x85ec94u || site == 0x85ec96u || site == 0x85ec98u) {
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2NativeCounterWaitHookOwned))
                return false;
            continue;
        }
        if (site >= 0x85ecdbu && site < 0x85ecefu) {
            if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site >= 0x808eefu && site <= 0x808f92u) {
            if (ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site == 0x81ba59u && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBackgroundWordHookOwned))
            continue;

        uint32_t target = 0u;
        uint8_t call_width = 3u;
        switch (site) {
        case 0x81ba23u: target = 0x808e9du; break;
        case 0x81ba44u: case 0x81ba49u: case 0x8186ccu: case 0x8186d8u:
            target = 0x81b974u; call_width = 2u; break;
        case 0x8186e0u: target = 0x858a39u; break;
        case 0x8186e4u: target = 0x81b9afu; break;
        case 0x8186f0u: target = 0x859addu; break;
        case 0x8186f4u: target = 0x859af4u; break;
        case 0x8186f8u: target = 0x859b0bu; break;
        case 0x8186fcu: target = 0x859b39u; break;
        case 0x818700u: target = 0x859b50u; break;
        case 0x818704u: target = 0x859b67u; break;
        case 0x818708u: target = 0x859b7eu; break;
        case 0x81870cu: target = 0x859b95u; break;
        case 0x818710u: target = 0x859bacu; break;
        case 0x81873eu: target = 0x85ab5bu; break;
        case 0x818742u: target = 0x85ec81u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, call_width,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = (uint8_t)(site >> 16);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            continue;
        }
        const bool background = site >= 0x81ba0cu && site <= 0x81bacau;
        const bool prepare = site >= 0x8186c4u && site < 0x818746u;
        const bool upload = (site >= 0x859addu && site <= 0x859bc2u) || site == 0x85ecefu;
        const bool decompress_setup = site >= 0x808e9du && site < 0x808eefu;
        if ((!background && !prepare && !upload && !decompress_setup) ||
            !DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap,
                Lufia2DecompBackgroundWordHookOwned))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
    }
    return true;
}
#endif

#if defined(LUFIA2_HAVE_MENU_BUFFER_SPANS) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static int RunDirectMenuFieldBufferSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)budget;
    const int cycles = Lufia2DecompRunMenuBufferSpan(registers, cpu, site, opcode);
    if (!cycles)
        return 0;
    Lufia2SpanAccountInstruction(cpu, (unsigned)cycles);
    if (dynamic_epoch != s_interp_dynamic_progress_epoch || write_epoch != g_interp_bridge_write_epoch) {
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        *steps = 0;
    }
    return cycles;
}

static bool ResumeDirectMenuFieldBuffer(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (cpu != &g_cpu || !cpu->ram || cpu->PB != 0x82u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !((stack == 0x1febu && cpu->DB == 0x87u) ||
          (stack == 0x1fefu && cpu->DB == 0x83u)) ||
        cpu->ram[stack + 1u] != 0x98u || cpu->ram[stack + 2u] != 0xf0u ||
        g_interp_bridge_pc_hook || Lufia2NativeObserversActive() ||
        itrace_enabled() || s_interp_pctrace)
        return false;
    const long cap = interp_step_cap();
    for (;;) {
        const uint32_t site = *pc;
        if (FinishDirectWait(cpu, site, *steps, cap, result))
            return true;
        const bool buffer = site >= 0x82f685u && site <= 0x82f6a3u && cpu->S == stack;
        const bool parent = site >= 0x82f099u && site <= 0x82f0a1u && cpu->S == stack + 2u &&
            cpu->ram[stack + 3u] == 0x42u && cpu->ram[stack + 4u] == 0xebu;
        if (!buffer && !parent)
            return false;
        if (site == 0x82f09bu || site == 0x82f09eu) {
            const uint32_t target = site == 0x82f09bu ? 0x8293f6u : 0x828704u;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = 0x82u;
            continue;
        }
        const bool returning = site == 0x82f6a3u || site == 0x82f0a1u;
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap) ||
            (returning && interp_owner_crossed(cpu->S + 2u)))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x6bu || opcode == 0x40u || (opcode == 0x60u && !returning))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectMenuFieldBufferSpan);
    }
}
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
    if (entry == 0x8eb2c2u && ResumeDirectSceneBrightnessReturn(cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x8eb2ebu && ResumeDirectSceneFadeReturn(cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (entry == 0x808f66u && cpu->ram && cpu->S >= 0x1f03u && cpu->S <= 0x1ff8u &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 5u) == 0x81ba0bu &&
        ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#if defined(LUFIA2_HAVE_MENU_BUFFER_SPANS)
    if ((entry == 0x82f685u || entry == 0x82f690u) &&
        ResumeDirectMenuFieldBuffer(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (RunDirectSchedulerWait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) && defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (entry >= 0x808eefu && entry <= 0x808f92u && *pc == 0x81ba0cu &&
        ResumeDirectBattleBackgroundReturn(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && ResumeDirectBattleCommandPhase(cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && *pc == 0x8181e3u &&
        ResumeDirectBattleSetupWait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc == 0x8181e5u &&
        ResumeDirectBattleSetupExit(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif

#if defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if ((entry == 0x868b4eu || entry == 0x868b50u) &&
        (*pc == 0x82ecccu || *pc == 0x82eb0bu) &&
        ResumeDirectNameCounterCaller(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x868b50u && ResumeDirectNameConfirmation(cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_FRAME_COUNTDOWN)
    if ((entry == 0x868b4eu || entry == 0x868b50u) && *pc == 0x829396u &&
        ResumeDirectMenuSpriteMotion(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if ((entry == 0x868b4eu || entry == 0x868b50u) && *pc == 0x8297f8u &&
        ResumeDirectMenuMosaicFrame(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS)
    if (entry == 0x85ec9au && *pc == 0x85920eu) {
        const long cap = interp_step_cap();
        if (ResumeDirectBattlePartyTargetToggle(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818aa7u &&
            (ResumeDirectBattleEffectCommand(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
             RunDirectBattleEffectCommandTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)))
            return true;
        if (ResumeDirectBattleTargetRender(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }
#endif
#if defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if ((entry == 0x868b4eu || entry == 0x868b50u) &&
        (ResumeDirectEquipmentSlideReturn(cpu, pc, steps, write_epoch, dynamic_epoch, result) ||
         ResumeDirectPaletteCursor(cpu, pc, steps, write_epoch, dynamic_epoch, result) ||
         ((*pc == 0x82bf1fu || *pc == 0x82bf23u || *pc == 0x82bf4fu ||
           *pc == 0x82bf66u || *pc == 0x82bf72u) &&
          ResumeDirectPalettePanel(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result))))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
    if (*pc == 0x868b27u && ResumeDirectPaletteFadeFrame(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER) && defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL) && \
    defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    if ((entry == 0x869752u || entry == 0x869754u) && *pc == 0x86d3a2u &&
        ResumeDirectWorldDisplayDelay(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x869752u || entry == 0x869754u) && *pc == 0x869e38u &&
        ResumeDirectWorldSceneGate(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x869752u || entry == 0x869754u) && *pc == 0x869ecfu &&
        ResumeDirectWorldRegionDisplayReturn(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((entry == 0x869752u || entry == 0x869754u) &&
        (*pc == 0x869279u || *pc == 0x869288u || *pc == 0x869adbu) &&
        ResumeDirectWorldFrameTransitions(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (*pc == 0x868b2bu || *pc == 0x868b41u || *pc == 0x868b3du) {
        const long cap = interp_step_cap();
        if (ResumeDirectMenuDisplayFade(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if ((*pc == 0x868b2bu || *pc == 0x868b27u) &&
            ResumeDirectPaletteFadeFrame(cpu, pc, steps, write_epoch, dynamic_epoch, result))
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
        ResumeDirectBattleDecelerationVector(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_COMMAND_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
    if (entry == 0x85ec9au && *pc == 0x81a12au &&
        ResumeDirectBattleActorPackedDraw(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && (*pc == 0x81a1ccu || *pc == 0x81a4f7u || *pc == 0x81a512u || *pc == 0x81a54au)) {
        if (ResumeDirectBattleActorSpawn(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818b18u &&
            ResumeDirectBattleActorCommands(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
    }
    if (entry == 0x85ec9au && *pc >= 0x81a69au && *pc <= 0x81a770u &&
        RunDirectBattleActorMotion(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc >= 0x81a605u && *pc <= 0x81a655u &&
        (*pc - 0x81a605u) % 10u == 0u && cpu->ram && cpu->PB == 0x81u && cpu->DB == 0x81u &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        ResumeDirectBattleActorLeaf(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result, *pc + 9u))
        return true;
    if (entry == 0x85ec9au && (*pc == 0x818b18u || *pc == 0x818b08u) &&
        ResumeDirectBattleActorCommands(cpu, pc, steps, write_epoch, dynamic_epoch, result))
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
            ResumeDirectBattleConditionalSound(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x819c76u &&
            ResumeDirectScriptTargetStatus(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x819968u &&
            ResumeDirectBattleRefreshTurn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81a455u &&
            ResumeDirectBattleActorSpawn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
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
            ResumeDirectBattleActorCommands(cpu, pc, steps, write_epoch, dynamic_epoch, result))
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
        ResumeDirectBattleDisplaySpriteUpload(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc == 0x818bd6u &&
        ResumeDirectBattleDisplayCleanup(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && *pc == 0x81b0bbu) {
        if (ResumeDirectBattleRoundOutcome(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81b0c1u && ResumeDirectBattleCommandPhase(cpu, pc, steps,
                write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81892eu && ResumeDirectBattleCommandPhase(cpu, pc, steps,
                write_epoch, dynamic_epoch, result))
            return true;
    }
    if (entry == 0x85ec9au && (*pc == 0x81b196u || *pc == 0x81b1a2u) &&
        ResumeDirectBattleActionFinish(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    if (entry == 0x85ec9au && *pc == 0x81958fu &&
        ResumeDirectBattleDisplayCommandEntry(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (((entry == 0x85ec9au && (*pc == 0x8195c2u || *pc == 0x819602u)) ||
         (entry >= 0x808eefu && entry <= 0x808f92u && (*pc == 0x8195eau || *pc == 0x819628u))) &&
        ResumeDirectBattlePreparedCommand(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (entry == 0x85ec9au && *pc == 0x85e7bbu &&
        (ResumeDirectBattleAnimationExit(cpu, pc, steps, write_epoch, dynamic_epoch, result) ||
         (*pc == 0x85e7bbu &&
          ResumeDirectBattleAnimationInput(cpu, pc, steps, write_epoch, dynamic_epoch, result))))
        return true;
    if (entry == 0x85ec9au && *pc == 0x81de93u &&
        ResumeDirectBattleResultCycle(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc == 0x81dea8u &&
        ResumeDirectBattleResultWindow(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry == 0x85ec9au && *pc == 0x81dea8u &&
        ResumeDirectBattleResultExit(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (entry == 0x848d53u && *pc == 0x848c95u)
        return ResumeDirectBattleSwirlRows(cpu, pc, steps, write_epoch, dynamic_epoch, result);
    return entry == 0x85ec9au && *pc == 0x81b5c4u &&
        ResumeDirectBattleFrameSprites(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#else
    return RunDirectSchedulerWait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static int RunDirectTextWindowClearCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x848328u,
        true, true, registers->xf);
}

static DirectFieldCallFlow ResumeDirectFieldWindowTimer(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x80c21au;
    const uint32_t clear = 0x80c234u;
    const uint32_t return_site = 0x80c23cu;
    const uint16_t stack = cpu->S;
    if (*pc != entry || cpu->PB != 0x80u || cpu->DB != 0x83u || !cpu->ram ||
        !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffau || interp_owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0x78u || cpu->ram[stack + 2u] != 0x9cu)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, entry, clear))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc == clear) {
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x848328u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectTextWindowClearCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return DIRECT_FIELD_CALL_FINISHED;
        if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x80c237u || cpu->S != stack)
            return DIRECT_FIELD_CALL_HANDOFF;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x80c237u, return_site))
            return DIRECT_FIELD_CALL_FINISHED;
    }
    if (*pc != return_site || cpu->S != stack ||
        !DirectFieldBoundaryReady(cpu, return_site, 1u, *steps, cap))
        return DIRECT_FIELD_CALL_HANDOFF;
    Interp816 registers = DirectFieldRegisters(cpu, return_site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, return_site, 0x60u, 1u, &offset))
        return DIRECT_FIELD_CALL_HANDOFF;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    return *pc == 0x809c79u && cpu->S == stack + 2u ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static DirectFieldCallFlow ResumeDirectIdleScreenEffects(CpuState *, uint32_t *, long *,
    long, uint64_t *, uint64_t *, int *);
static bool RunDirectFieldTickEntry(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
#endif

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static DirectFieldCallFlow ResumeDirectFieldMenuRequest(CpuState *, uint32_t *, long *,
    long, uint64_t *, uint64_t *, int *);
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
    static const struct {
        uint32_t target;
        uint8_t frame_size;
    } calls[] = {
        {0x83aeb5u, 2u}, {0x809c72u, 3u}, {0x8383a0u, 2u}, {0x838682u, 2u},
        {0x83bb93u, 3u},
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
        {0x83e03eu, 2u}, {0x8ebd77u, 3u}, {0x83a21au, 3u}, {0x8381c6u, 2u},
        {0x838103u, 2u},
#endif
    };
    if (getenv("SNESRECOMP_YIELD_STACK_DIAG"))
        return false;
    const long step_cap = interp_step_cap();
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    const unsigned first_call = *pc == 0x838081u ? 5u : *pc == 0x838077u ? 2u : 0u;
#else
    const unsigned first_call = 0u;
#endif
    for (unsigned call = first_call; call < sizeof calls / sizeof calls[0]; ++call) {
        const uint32_t site = *pc;
        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc,
            calls[call].target, calls[call].frame_size, steps, step_cap,
            write_epoch, dynamic_epoch, result, Lufia2DecompRunFieldFrameBoundary);
        if (flow == DIRECT_FIELD_CALL_NEXT)
            continue;
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
        if (flow == DIRECT_FIELD_CALL_HANDOFF && site == 0x83808fu && *pc == 0x838103u) {
            if (ResumeDirectFieldStatusRequest(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x838092u)
                continue;
        }
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        if (flow == DIRECT_FIELD_CALL_HANDOFF && site == 0x838077u && *pc == 0x8383a0u) {
            const DirectFieldCallFlow request = ResumeDirectFieldMenuRequest(
                cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
            if (request == DIRECT_FIELD_CALL_NEXT)
                continue;
            return request == DIRECT_FIELD_CALL_FINISHED;
        }
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
        if (flow == DIRECT_FIELD_CALL_HANDOFF && site == 0x838073u && *pc == 0x80c21au &&
            ResumeDirectFieldWindowTimer(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result) == DIRECT_FIELD_CALL_FINISHED)
            return true;
        if (flow == DIRECT_FIELD_CALL_HANDOFF && site == 0x838073u && *pc == 0x848000u) {
            const DirectFieldCallFlow effects = ResumeDirectIdleScreenEffects(cpu, pc, steps,
                step_cap, write_epoch, dynamic_epoch, result);
            if (effects == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (effects == DIRECT_FIELD_CALL_NEXT)
                return RunDirectFieldTickEntry(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        }
        if (flow == DIRECT_FIELD_CALL_HANDOFF && site == 0x838073u && *pc == 0x809c79u) {
            const DirectFieldCallFlow text = RunDirectFieldText(
                cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
            if (text == DIRECT_FIELD_CALL_NEXT)
                continue;
            return text == DIRECT_FIELD_CALL_FINISHED;
        }
#endif
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_ENTRY)
        if (flow == DIRECT_FIELD_CALL_HANDOFF && site == 0x83807du && *pc == 0x83bb93u) {
            RunDirectActorSlotEntry(cpu, pc, steps, write_epoch, dynamic_epoch);
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
            if (*pc == 0x83bb93u && cpu->ram && cpu->S == 0x1ffcu &&
                cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && cpu->x_flag &&
                !cpu->D && !cpu->_flag_D &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x838080u &&
                RunDirectMapGraphicsInstructions(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch,
                    result, 0x83bb93u, 0x83bba1u))
                return true;
#endif
            const DirectFieldCallFlow actor = RunDirectActorSlotCalls(
                cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
            if (actor == DIRECT_FIELD_CALL_NEXT)
                continue;
            return actor == DIRECT_FIELD_CALL_FINISHED;
#endif
        }
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
        if (flow == DIRECT_FIELD_CALL_HANDOFF && site == 0x83808cu && *pc == 0x8381c6u) {
            const DirectFieldCallFlow trigger = RunDirectFieldTriggerFront(
                cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, 0x808eu, result);
            if (trigger == DIRECT_FIELD_CALL_NEXT)
                continue;
            return trigger == DIRECT_FIELD_CALL_FINISHED;
        }
#endif
        return flow == DIRECT_FIELD_CALL_FINISHED;
    }
    const bool finished = RunDirectFieldFrameEnd(cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (!finished && *pc == 0x838004u)
        return RunDirectFieldWait(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#endif
    return finished;
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
static bool RunDirectEventTimerLoad(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x80cbbdu || cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag ||
        cpu->X >= 8u || !DirectFieldBoundaryReady(cpu, *pc, 4u, *steps, step_cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xbfu, 4u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x8cu ||
        cart->rom[offset + 2u] != 0xd1u || cart->rom[offset + 3u] != 0x7fu)
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0xbfu, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (*pc != 0x80cbc1u || !DirectFieldBoundaryReady(cpu, *pc, 2u, *steps, step_cap))
        return false;
    registers = DirectFieldRegisters(cpu, *pc);
    cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x10u, 2u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x2du)
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x10u, 2u + !cpu->_flag_N,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
}

static bool RunDirectActiveEventTimerSlot(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x80cbc3u;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->X >= 8u ||
        cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {0x3au, 0x9fu, 0x8cu, 0xd1u, 0x7fu, 0x29u, 0x7fu, 0xd0u, 0x24u};
    static const uint8_t lengths[] = {1u, 4u, 2u, 2u};
    static const uint8_t cycles[] = {2u, 5u, 2u, 2u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[index];
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        const unsigned instruction_cycles = cycles[index] + (site == 0x80cbcau && !registers.z);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], instruction_cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += length;
    }
    return false;
}

static bool RunDirectEventTimerLoopTail(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x80cbf0u;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->X >= 8u)
        return false;
    static const uint8_t signature[] = {0xe8u, 0xe0u, 0x08u, 0x00u, 0x90u, 0xc7u};
    static const unsigned lengths[] = {1u, 3u, 2u};
    static const unsigned cycles[] = {2u, 3u, 2u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[index];
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        const unsigned instruction_cycles = cycles[index] + (site == 0x80cbf4u && !cpu->_flag_C);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], instruction_cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        position += length;
    }
    return false;
}

static bool RunDirectEventTimerScan(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x80cbf6u && (*pc != 0x80cbf9u || cpu->X >= 8u)) ||
        cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x05b5u))
        return false;
    static const struct {
        uint32_t site;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } scan[] = {
        {0x80cbf6u, 0x00000007u, 0xa2u, 3u, 3u},
        {0x80cbf9u, 0x007fd18cu, 0xbfu, 4u, 5u},
        {0x80cbfdu, 0x00000007u, 0x10u, 2u, 2u},
        {0x80cbffu, 0x00000002u, 0xa9u, 2u, 2u},
        {0x80cc01u, 0x000005b5u, 0x0cu, 3u, 6u},
        {0x80cc04u, 0x00000003u, 0x80u, 2u, 3u},
        {0x80cc06u, 0x00000000u, 0xcau, 1u, 2u},
        {0x80cc07u, 0x000000f0u, 0x10u, 2u, 2u},
    };
    for (unsigned index = 0u; index < sizeof scan / sizeof scan[0]; ++index) {
        const uint32_t site = scan[index].site;
        if (*pc != site)
            continue;
        const unsigned length = scan[index].length;
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = scan[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(scan[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned cycles = scan[index].cycles + (opcode == 0x10u && !cpu->_flag_N);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (scan[index].site == 0x80cbf6u)
            break;
    }
    return false;
}

static int RunEventTimerLongReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, registers->mf, true);
}

static bool MapHeaderEventTimerFrame(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || (stack != 0x1ff5u && stack != 0x1ff0u && stack != 0x1fe4u && stack != 0x1fefu) ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x83b66au)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 6u);
    if (stack == 0x1fefu)
        return caller == 0x83863du &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 11u) == 0x8eb01cu;
    if (stack == 0x1fe4u)
        return caller == 0x83863du &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 11u) == 0x80bbd1u;
    if (stack == 0x1ff5u)
        return caller == 0x838542u;
    return caller == 0x83863du &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 11u) == 0x838599u;
}

static bool MapInstallEventTimerFrame(const CpuState *cpu, uint16_t stack) {
    return cpu->ram && stack == 0x1ff1u &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x80eae3u &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 6u) == 0x83b578u &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 10u) == 0x838554u;
}

static bool SceneTransitionEventTimerFrame(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram)
        return false;
    if (stack != 0x1ff9u && stack != 0x1ffau)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 1u);
    if (stack == 0x1ff9u)
        return caller == 0x8eb2aeu &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) == 0x83806cu;
    return stack == 0x1ffau && (caller == 0x838533u || caller == 0x8385acu);
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
static bool ResumeDirectFieldRegionTrigger(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83823bu || !cpu->ram || cpu->S > 0x1ffcu ||
        cpu->ram[cpu->S + 2u] != 0x8eu || cpu->ram[cpu->S + 3u] != 0x80u ||
        interp_owner_crossed(cpu->S + 3u))
        return false;
    const DirectFieldCallFlow flow = RunDirectFieldTriggerReturn(cpu, pc, steps,
        step_cap, write_epoch, dynamic_epoch, cpu->S + 1u, 0x808eu, result);
    if (flow == DIRECT_FIELD_CALL_FINISHED ||
        FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    const uint32_t region_entry = 0x83823bu;
    if (flow != DIRECT_FIELD_CALL_HANDOFF || *pc != region_entry ||
        cpu->PB != 0x83u || cpu->DB != 0x83u)
        return false;
    static const struct {
        uint32_t operand;
        uint16_t address;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } region[] = {
        {0x005b5u, 0x823bu, 0xadu, 3u, 4u},
        {0x00010u, 0x823eu, 0x89u, 2u, 2u},
        {0x0005cu, 0x8240u, 0xf0u, 2u, 2u},
        {0x00622u, 0x8242u, 0xadu, 3u, 4u},
        {0x00080u, 0x8245u, 0x89u, 2u, 2u},
        {0x00055u, 0x8247u, 0xd0u, 2u, 2u},
        {0x7fd0a1u, 0x8249u, 0xafu, 4u, 5u},
        {0x00008u, 0x824du, 0x89u, 2u, 2u},
        {0x0004du, 0x824fu, 0xd0u, 2u, 2u},
        {0x00010u, 0x8251u, 0xa9u, 2u, 2u},
        {0x005b5u, 0x8253u, 0x1cu, 3u, 6u},
        {0x006bau, 0x8256u, 0xadu, 3u, 4u},
        {0x0008fu, 0x8259u, 0x85u, 2u, 3u},
        {0x006e2u, 0x825bu, 0xadu, 3u, 4u},
        {0x00091u, 0x825eu, 0x85u, 2u, 3u},
        {0x00000u, 0x8260u, 0x8bu, 1u, 3u},
        {0x0007eu, 0x8261u, 0xa9u, 2u, 2u},
        {0x00000u, 0x8263u, 0x48u, 1u, 3u},
        {0x00000u, 0x8264u, 0xabu, 1u, 4u},
    };
    for (unsigned index = 0u; index < sizeof region / sizeof region[0]; ++index) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        const uint32_t site = 0x830000u | region[index].address;
        if (*pc != site)
            break;
        const uint8_t opcode = region[index].opcode;
        const unsigned length = region[index].length;
        if (!cpu->m_flag || (region[index].address >= 0x8251u && cpu->D) ||
            !DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte) {
            if (cart->rom[offset + byte] != (uint8_t)(region[index].operand >> (8u * (byte - 1u))))
                return false;
        }
        const bool taken = (opcode == 0xf0u && cpu->_flag_Z) ||
            (opcode == 0xd0u && !cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, region[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    if (Lufia2DecompFieldRegionEntry(*pc)) {
        const FieldRegionOwnerFlow owner = RunNativeFieldRegionOwner(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, false, false, result);
        if (owner == FIELD_REGION_OWNER_FINISHED)
            return true;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    for (unsigned child = 0u; child < 2u; ++child) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        const uint32_t call = *pc;
        if (call != 0x838265u && call != 0x838268u)
            break;
        if (cpu->PB != 0x83u || cpu->DB != 0x7eu || !cpu->m_flag || cpu->x_flag ||
            cpu->D || cpu->_flag_D || !cpu->ram || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
            cpu->ram[cpu->S + 1u] != 0x83u)
            break;
        const uint32_t target = call == 0x838265u ? 0x83b66eu : 0x83b747u;
        const DirectFieldCallFlow child_flow = RunDirectFieldCall(cpu, pc, target, 2u,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (child_flow == DIRECT_FIELD_CALL_FINISHED)
            return true;
        if (child_flow != DIRECT_FIELD_CALL_NEXT)
            break;
    }
#endif
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    const uint32_t status = 0x83829eu;
    const uint16_t saved_stack = cpu->S;
    if (*pc != status || cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->ram ||
        saved_stack > 0x1ffcu || cpu->ram[saved_stack + 2u] != 0x8eu ||
        cpu->ram[saved_stack + 3u] != 0x80u || interp_owner_crossed(saved_stack + 3u))
        return false;
    if (!RunDirectFieldTriggerExitStep(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    const uint32_t return_site = 0x83829fu;
    if (*pc != return_site || cpu->S != saved_stack + 1u ||
        !RunDirectFieldTriggerExitStep(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
        return false;
    return FinishDirectWait(cpu, *pc, *steps, step_cap, result);
}
#endif

static bool RunDirectEventTimerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x80cc25u;
    if (*pc != site || !cpu->ram || cpu->S < 0x1f03u || cpu->S > 0x1ffcu)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
    const bool field_return = caller == 0x8381ceu ||
        (!cpu->x_flag && SceneTransitionEventTimerFrame(cpu, cpu->S)) || MapHeaderEventTimerFrame(cpu, cpu->S) || MapInstallEventTimerFrame(cpu, cpu->S);
    const bool region_return = caller == 0x0083823au && !cpu->x_flag &&
        !interp_owner_crossed(cpu->S + 3u);
    if (cpu->PB != 0x80u || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, step_cap) ||
        (!field_return && !region_return))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, RunEventTimerLongReturn);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    if (region_return)
        return ResumeDirectFieldRegionTrigger(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#endif
    return false;
}

static int RunDirectEventTimerActorCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83ab4fu, true, true, false);
}

static int RunDirectDueEventScriptCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x80cc35u, false, true, false);
}

static bool RunDirectDueEventActorResume(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x80cbd3u;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->ram ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f05u || cpu->S > 0x1ffau)
        return false;
    if (cpu->DB != 0x83u && (cpu->DB != 0x80u || !MapInstallEventTimerFrame(cpu, cpu->S + 4u)))
        return false;
    const unsigned record = cpu->ram[0xabu] | (unsigned)cpu->ram[0xacu] << 8;
    if (record > 0xffffu - 0xd136u)
        return false;
    static const struct {
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } restore[] = {
        {0x20u, 0xc2u, 2u, 3u},
        {0xabu, 0xa6u, 2u, 4u},
        {0x7fd134u, 0xbfu, 4u, 6u},
        {0x7fd197u, 0x8fu, 4u, 6u},
        {0u, 0xa8u, 1u, 2u},
        {0x20u, 0xe2u, 2u, 3u},
        {0x7fd136u, 0xbfu, 4u, 5u},
        {0x7fd199u, 0x8fu, 4u, 5u},
        {0u, 0x48u, 1u, 3u},
        {0u, 0xabu, 1u, 4u},
    };
    uint32_t site = entry;
    for (unsigned index = 0u; index < sizeof restore / sizeof restore[0]; ++index) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const unsigned length = restore[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = restore[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(restore[index].operand >> (8u * (byte - 1u))))
                return false;
        RunDirectFieldBoundary(cpu, &registers, site, opcode, restore[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        site += length;
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t call = 0x0080cbecu;
    if (*pc != call || cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D ||
        cpu->_flag_D || !lle_yield_bounce_enabled())
        return false;
    const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x80cc35u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectDueEventScriptCall);
    if (flow == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t pull = 0x0080cbefu;
    if (flow != DIRECT_FIELD_CALL_NEXT || *pc != pull || cpu->PB != 0x80u || cpu->x_flag ||
        cpu->S > 0x1ffdu || !DirectFieldBoundaryReady(cpu, pull, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, pull);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, pull, 0xfau, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, pull, 0xfau, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectDueEventTimerSlot(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x80cbccu;
    if (*pc != entry || cpu->PB != 0x80u || !cpu->ram ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || cpu->X >= 8u ||
        cpu->S < 0x1f05u || cpu->S > 0x1ffau)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u);
    const bool map_install = cpu->DB == 0x80u && MapInstallEventTimerFrame(cpu, cpu->S + 2u);
    if (!map_install && (cpu->DB != 0x83u || (caller != 0x008381ceu && caller != 0x0083823au &&
        !SceneTransitionEventTimerFrame(cpu, cpu->S + 2u))))
        return false;
    static const uint8_t signature[] = {0xdau, 0x86u, 0xa7u};
    static const uint8_t lengths[] = {1u, 2u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], 4u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    if (*pc != 0x80cbcfu)
        return false;
    const uint16_t stack = cpu->S;
    const DirectFieldCallFlow actor = RunDirectFieldCall(cpu, pc, 0x83ab4fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectEventTimerActorCall);
    if (actor == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
    if (actor == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83ab4fu &&
        ResumeDirectActorRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch, stack, 0x80cbd3u)) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        return RunDirectDueEventActorResume(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
#else
    (void)stack;
#endif
    return false;
}

static void RunDirectEventTimerRestore(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (*pc != 0x80cc09u || cpu->PB != 0x80u || !cpu->ram || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D || cpu->S < 0x1f05u || cpu->S > 0x1ffau ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x1273u))
        return;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u);
    if (caller != 0x8381ceu && caller != 0x0083823au &&
        !SceneTransitionEventTimerFrame(cpu, cpu->S + 2u) &&
        !MapHeaderEventTimerFrame(cpu, cpu->S + 2u) && !MapInstallEventTimerFrame(cpu, cpu->S + 2u))
        return;

    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } restore[] = {
        {0x80cc09u, 0x1273u, 0xadu, 3u, 4u},
        {0x80cc0cu, 0x0015u, 0xf0u, 2u, 2u},
        {0x80cc23u, 0u, 0x28u, 1u, 4u},
        {0x80cc24u, 0u, 0xabu, 1u, 4u},
    };
    for (unsigned index = 0u; index < sizeof restore / sizeof restore[0]; ++index) {
        const uint32_t site = restore[index].site;
        const unsigned length = restore[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = restore[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(restore[index].operand >> (8u * (byte - 1u))))
                return;
        const unsigned cycles = restore[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
}

static bool RunDirectEventTimerBody(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, bool owned_active_slot, int *result) {
    /* Allow one load and tail per slot, plus the start of the final scan. */
    const unsigned phases = owned_active_slot ? 18u : 17u;
    for (unsigned phase = 0u; phase < phases; ++phase) {
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        const uint32_t site = *pc;
        const uint64_t clock = cpu->master_cycles;
        if (site == 0x80cc25u)
            return RunDirectEventTimerReturn(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        if (owned_active_slot && site == 0x80cbc3u) {
            if (RunDirectActiveEventTimerSlot(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (cpu->master_cycles == clock)
                return false;
            continue;
        }
        if (site == 0x80cbccu) {
            if (RunDirectDueEventTimerSlot(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x80cbf0u)
                return false;
            continue;
        }
        if (site == 0x80cbf0u) {
            if (RunDirectEventTimerLoopTail(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (cpu->master_cycles == clock)
                return false;
            continue;
        }
        if (site != 0x80cbbdu && site != 0x80cbf6u && site != 0x80cbf9u && site != 0x80cc09u)
            return false;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEventTimerStepHookOwned)) {
            if (site == 0x80cbbdu &&
                RunDirectEventTimerLoad(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if ((site == 0x80cbf6u || site == 0x80cbf9u) &&
                RunDirectEventTimerScan(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (site == 0x80cc09u)
                RunDirectEventTimerRestore(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
        }
        if (cpu->master_cycles == clock)
            return false;
    }
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    /* Use the eight-slot scan limit at the phase boundary. */
    if (*pc == 0x80cbf9u) {
        for (unsigned slot = 0u; slot < 8u && *pc == 0x80cbf9u; ++slot) {
            const uint64_t clock = cpu->master_cycles;
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompEventTimerStepHookOwned) &&
                RunDirectEventTimerScan(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                return true;
            if (clock == cpu->master_cycles)
                break;
        }
        if (*pc != 0x80cc09u)
            return false;
    }
    if (*pc == 0x80cc09u &&
        !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEventTimerStepHookOwned))
        RunDirectEventTimerRestore(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
    if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (*pc != 0x80cc25u)
        return false;
    const bool finished = RunDirectEventTimerReturn(cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
    return finished;
}

static bool ResumeDirectFieldEventTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool owned_active_slot = SceneTransitionEventTimerFrame(cpu, cpu->S) ||
        (cpu->DB == 0x80u && MapInstallEventTimerFrame(cpu, cpu->S));
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEventTimerStepHookOwned))
        RunDirectEventTimerPrefix(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
    return *pc != 0x80cbaeu &&
        RunDirectEventTimerBody(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, owned_active_slot, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static int RunDirectRecoveryAnimationCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x838682u, false, true, true);
}

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
static int RunDirectRecoveryFieldService(Interp816 *registers, uint32_t site, uint8_t opcode) {
    const bool near_call = site == 0x008381a8u;
    const uint32_t target = near_call ? 0x0083e03eu :
        site == 0x008381abu ? 0x008ebd77u : 0x0083a21au;
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, target, !near_call, true, true);
}

static int RunDirectRecoveryTriggerCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x008381c6u, false, true, true);
}

static int RunDirectRecoveryTailOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (opcode == 0x6bu)
        return Lufia2DecompRunReturn(registers, site, opcode, true, registers->mf, true);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static bool ResumeDirectRecoveryTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x8381b6u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f20u || stack > 0x1ffbu || interp_owner_crossed(stack + 4u))
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 2u);
    if (caller != 0x838512u && caller != 0x8385d0u && (caller != 0x8ec2adu || stack != 0x1fecu))
        return false;

    const DirectFieldCallFlow effects = RunDirectFieldCall(cpu, pc, 0x83aeb5u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryTailOpcode);
    if (effects == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (effects != DIRECT_FIELD_CALL_NEXT || *pc != 0x8381b9u || cpu->S != stack)
        return false;

    static const struct {
        uint32_t site, operand;
        uint8_t opcode, length, cycles;
    } tail[] = {
        {0x8381b9u, 0x17acu, 0xadu, 3u, 4u},
        {0x8381bcu, 0xffu, 0xc9u, 2u, 2u},
        {0x8381beu, 4u, 0xf0u, 2u, 2u},
        {0x8381c0u, 0x80953bu, 0x22u, 4u, 8u},
        {0x8381c4u, 0u, 0x28u, 1u, 4u},
        {0x8381c5u, 0u, 0x6bu, 1u, 6u},
    };
    for (unsigned index = 0u; index < sizeof tail / sizeof tail[0]; ++index) {
        const uint32_t site = tail[index].site;
        if (*pc > site)
            continue;
        const uint8_t opcode = tail[index].opcode;
        const unsigned length = tail[index].length;
        if (*pc != site || cpu->PB != 0x83u || cpu->DB != 0x83u ||
            (site < 0x8381c5u && !cpu->m_flag) ||
            cpu->S != stack + (site == 0x8381c5u) ||
            !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        if (opcode == 0x22u) {
            const DirectFieldCallFlow sound = RunDirectFieldCall(cpu, pc, tail[index].operand, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryTailOpcode);
            if (sound == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (sound != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(tail[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned cycles = tail[index].cycles + (opcode == 0xf0u && registers.z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, RunDirectRecoveryTailOpcode);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool ResumeDirectMapRecoveryWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t expected_stack,
    uint32_t caller, int *result) {
    const uint16_t stack = cpu->S;
    if (cpu->PB != 0x83u || stack != expected_stack ||
        cpu->ram[stack + 1u] != 0x97u || cpu->ram[stack + 2u] != 0x81u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != caller)
        return false;
    while (*pc == 0x83900eu || *pc == 0x839010u) {
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            return false;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

static bool ResumeDirectMapRecoveryLoop(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    if ((entry != 0x838513u && entry != 0x8385d1u) || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag != (entry == 0x8385d1u) ||
        cpu->D || cpu->_flag_D || cpu->S != 0x1ffdu)
        return false;

    static const uint8_t signature[] = {0xadu, 0x81u, 0x05u, 0xd0u, 0xf7u};
    unsigned offset;
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature) ||
        !DirectFieldBoundaryReady(cpu, entry, 3u, *steps, cap))
        return false;
    RunDirectFieldBoundary(cpu, &registers, entry, signature[0], 4u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;

    const uint32_t branch = entry + 3u;
    if (*pc != branch || !DirectFieldBoundaryReady(cpu, branch, 2u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, branch);
    RunDirectFieldBoundary(cpu, &registers, branch, signature[3], 2u + !registers.z,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != entry - 4u)
        return false;
    const DirectFieldCallFlow recovery = RunDirectFieldCall(cpu, pc, 0x838192u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (recovery == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (recovery == DIRECT_FIELD_CALL_HANDOFF)
        return ResumeDirectMapRecoveryWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            0x1ff7u, entry - 1u, result);
#endif
    return false;
}

static bool ResumeDirectMapHeaderTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x80cbaeu || cpu->PB != 0x80u || cpu->DB != 0x7eu ||
        !MapHeaderEventTimerFrame(cpu, cpu->S))
        return false;
    const uint16_t header_stack = cpu->S + 3u;
    const uint32_t header_return = Lufia2DecompStackLongReturn(cpu->ram + header_stack + 3u);
    if (ResumeDirectFieldEventTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x83b66bu || cpu->PB != 0x83u || cpu->S != header_stack ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u) != header_return)
        return false;

    static const uint8_t opcodes[] = {0xabu, 0x28u, 0x6bu};
    for (unsigned index = 0u; index < sizeof opcodes; ++index) {
        const uint32_t site = 0x83b66bu + index;
        const uint8_t opcode = opcodes[index];
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, site, opcode, 1u, &offset))
            return false;
        RunDirectFieldBoundary(cpu, &registers, site, opcode, index == 2u ? 6u : 4u,
            steps, write_epoch, dynamic_epoch,
            index == 2u ? RunEventTimerLongReturn : Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    assert(*pc == header_return + 1u && cpu->S == header_stack + 5u);
    return false;
}

typedef struct MapTailStep {
    uint32_t site;
    uint32_t operand;
    uint8_t opcode, length, cycles;
} MapTailStep;

static int RunMapTailOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (opcode == 0x60u || opcode == 0x6bu)
        return Lufia2DecompRunReturn(registers, site, opcode, opcode == 0x6bu, registers->mf, true);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static bool RunDirectMapTail(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const MapTailStep *tail, unsigned count) {
    for (unsigned index = 0u; index < count; ++index) {
        const uint32_t site = tail[index].site;
        const unsigned length = tail[index].length;
        const uint8_t opcode = tail[index].opcode;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        if ((site == 0x80bef8u || site == 0x80bea8u) && (!cpu->m_flag || cpu->x_flag ||
            !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x099eu)))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(tail[index].operand >> (8u * (byte - 1u))))
                return false;
        RunDirectFieldBoundary(cpu, &registers, site, opcode, tail[index].cycles,
            steps, write_epoch, dynamic_epoch,
            RunMapTailOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
static bool RunDirectBattleQueueRows(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc == 0x85ecdbu &&
        !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleQueueHookOwned)) {
        static const MapTailStep first_row = {0x85ecdbu, 0u, 0xa0u, 3u, 3u};
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &first_row, 1u))
            return true;
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    for (unsigned boundary = 0u; boundary < 32u && *pc != 0x85ecefu; ++boundary) {
        const uint32_t site = *pc;
        if ((site == 0x85ecdeu || site == 0x85ece3u) &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleQueueHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (site == 0x85ecdeu) {
            static const MapTailStep read_length = {0x85ecdeu, 0x1a8fu, 0xbeu, 3u, 5u};
            if (cpu->Y > 0x5au || cpu->Y % 6u)
                return false;
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &read_length, 1u))
                return true;
            if (*pc != 0x85ece1u)
                return false;
            const MapTailStep free_slot = {0x85ece1u, 0x0cu, 0xf0u, 2u, 2u + cpu->_flag_Z};
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &free_slot, 1u))
                return true;
            if (*pc != site)
                continue;
            return false;
        }
        if (site != 0x85ece3u || cpu->Y > 0x5au || cpu->Y % 6u)
            return false;
        static const MapTailStep next_row[] = {
            {0x85ece3u, 0u, 0xc8u, 1u, 2u}, {0x85ece4u, 0u, 0xc8u, 1u, 2u},
            {0x85ece5u, 0u, 0xc8u, 1u, 2u}, {0x85ece6u, 0u, 0xc8u, 1u, 2u},
            {0x85ece7u, 0u, 0xc8u, 1u, 2u}, {0x85ece8u, 0u, 0xc8u, 1u, 2u},
            {0x85ece9u, 0x60u, 0xc0u, 3u, 3u},
        };
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                next_row, sizeof next_row / sizeof next_row[0]))
            return true;
        if (*pc != 0x85ececu)
            return false;
        const MapTailStep repeat = {0x85ececu, 0xf0u, 0xd0u, 2u, 2u + !cpu->_flag_Z};
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &repeat, 1u))
            return true;
        if (*pc != 0x85ecdeu)
            return false;
    }
    return false;
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectSecondBattleQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if ((*pc != 0x85ecdeu && *pc != 0x85ece3u && *pc != 0x85ecefu) ||
        !cpu->ram || (stack != 0x1fd2u && stack != 0x1fd6u) ||
        cpu->PB != 0x85u || (cpu->DB != 0x97u && cpu->DB != 0x7eu) ||
        cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859defu)
        return false;
    if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    static const MapTailStep queue_return = {0x85ecefu, 0u, 0x6bu, 1u, 6u};
    if (*pc != queue_return.site || interp_owner_crossed(cpu->S + 3u))
        return false;
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &queue_return, 1u))
        return true;
    if (*pc != 0x859df0u || cpu->S != stack + 3u || cpu->Y > 0x5au || cpu->Y % 6u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x81ccdeu)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTurnDisplayRegionHookOwned)) {
        static const MapTailStep upload[] = {
            {0x859df0u, 0x3400u, 0xa9u, 3u, 3u}, {0x859df3u, 0x1a91u, 0x99u, 3u, 7u},
            {0x859df6u, 0x0a00u, 0xa9u, 3u, 3u}, {0x859df9u, 0x1a93u, 0x99u, 3u, 7u},
            {0x859dfcu, 0x0400u, 0xa9u, 3u, 3u}, {0x859dffu, 0x1a8fu, 0x99u, 3u, 7u},
            {0x859e02u, 0x20u, 0xe2u, 2u, 3u},
        };
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                upload, sizeof upload / sizeof upload[0]))
            return true;
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    static const MapTailStep upload_return = {0x859e04u, 0u, 0x6bu, 1u, 6u};
    if (*pc != upload_return.site || interp_owner_crossed(cpu->S + 3u))
        return false;
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &upload_return, 1u))
        return true;
    if (*pc != 0x81ccdfu || cpu->S != stack + 6u || !cpu->m_flag || cpu->x_flag)
        return false;
    const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81d9d0u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != 0x81cce2u || !cpu->m_flag)
        return false;
    static const MapTailStep redraw[] = {
        {0x81cce2u, 0xffu, 0xa9u, 2u, 2u},
        {0x81cce4u, 0x0012f3u, 0x8fu, 4u, 5u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            redraw, sizeof redraw / sizeof redraw[0]))
        return true;
    if (*pc != 0x81cce8u)
        return false;
    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
    if (frame == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ec81u &&
        RunDirectResultBattleUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (frame == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ec85u &&
        (cpu->DB == 0x97u || cpu->DB == 0x7eu) &&
        ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack + 3u, 0x81ccebu, cpu->DB))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    if (frame == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ec8fu && cpu->S == stack + 3u &&
        cpu->PB == 0x85u && cpu->m_flag && !cpu->D &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x81ccebu) {
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFrameDecisionHookOwned)) {
            static const MapTailStep clear_request[] = {
                {0x85ec8fu, 0u, 0x7bu, 1u, 2u},
                {0x85ec90u, 0x0012f3u, 0x8fu, 4u, 5u},
            };
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                    clear_request, sizeof clear_request / sizeof clear_request[0]))
                return true;
        }
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (frame == DIRECT_FIELD_CALL_HANDOFF) {
        while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
                break;
        }
    }
#endif
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleFrameUpkeep(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address, uint8_t data_bank) {
    if (*pc < 0x85ec81u || *pc > 0x85ec8fu || cpu->S != stack ||
        cpu->PB != 0x85u || cpu->DB != data_bank || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != return_address)
        return false;
    while (*pc >= 0x85ec81u && *pc <= 0x85ec8fu) {
        const uint32_t site = *pc;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
        if (Lufia2DecompBattleUpkeepEntry(site) &&
            RunDirectResultBattleUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != site)
            continue;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
        if (site == 0x85ec81u && data_bank == 0x81u &&
            (return_address == 0x8195c1u || return_address == 0x8195f5u ||
             return_address == 0x819601u || return_address == 0x819633u)) {
            if (ResumeDirectBattleFrameStatusIcons(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x85ec85u)
                continue;
            if (*pc != site)
                return false;
        }
#endif
        if (site == 0x85ec81u || site == 0x85ec8bu) {
            const uint32_t target = site == 0x85ec81u ? 0x85919cu : 0x81b5c4u;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
        } else {
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
            if ((site == 0x85ec85u || site == 0x85ec8fu) &&
                RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFrameDecisionHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
#endif
            const uint32_t end = site < 0x85ec8bu ? 0x85ec8bu : 0x85ec94u;
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, site, end))
                return true;
            if (*pc == site)
                return false;
        }
    }
    return false;
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeDirectBattleTargetFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const long cap = interp_step_cap();
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        (stack != 0x1fd4u && stack != 0x1fd8u) || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag)
        return false;

    while (*pc == 0x81d466u && cpu->S == stack) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d466u, 0x81d472u))
            return true;
        if (*pc != 0x81d237u && *pc != 0x81d34bu)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d237u, 0x81d444u))
            return true;
        if (*pc != 0x81d444u || cpu->S != stack)
            return false;
        const DirectFieldCallFlow queue = RunDirectFieldCall(cpu, pc, 0x859ca9u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (queue == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (queue == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ecdbu &&
            cpu->S == stack - 6u && cpu->PB == 0x85u && cpu->DB == 0x97u &&
            !cpu->m_flag && !cpu->x_flag &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x859cacu &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) == 0x81d447u) {
            if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x85ecefu || interp_owner_crossed(cpu->S + 3u))
                return false;
            static const MapTailStep queue_return = {0x85ecefu, 0u, 0x6bu, 1u, 6u};
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &queue_return, 1u))
                return true;
            if (*pc != 0x859cadu || cpu->S != stack - 3u || cpu->Y > 0x5au || cpu->Y % 6u)
                return false;
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleDisplayHookOwned) &&
                RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x859cadu, 0x859cbfu))
                return true;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x859cbfu || cpu->S != stack - 3u || interp_owner_crossed(cpu->S + 3u))
                return false;
            static const MapTailStep staging_return = {0x859cbfu, 0u, 0x6bu, 1u, 6u};
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &staging_return, 1u))
                return true;
        } else if (queue != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
        if (*pc != 0x81d448u || cpu->S != stack)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d448u, 0x81d459u))
            return true;
        if (*pc != 0x81d459u || cpu->S != stack)
            return false;
        const DirectFieldCallFlow draw = RunDirectFieldCall(cpu, pc, 0x81d9d0u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (draw == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (draw != DIRECT_FIELD_CALL_NEXT || *pc != 0x81d45cu)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d45cu, 0x81d462u))
            return true;
        if (*pc != 0x81d462u || cpu->S != stack)
            return false;
        const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (frame == DIRECT_FIELD_CALL_HANDOFF) {
            if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 3u, 0x81d465u, 0x97u))
                return true;
            while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                        Lufia2NativeCounterWaitHookOwned))
                    break;
            }
            if (*pc == 0x85ec9au && RunDirectBattleInput(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
        } else if (frame != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS) && \
    defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT) && defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
static bool ResumeDirectBattleFadeFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool dimming = *pc == 0x81c355u;
    const uint8_t data_bank = dimming ? 0x97u : 0x81u;
    const uint32_t begin = dimming ? 0x81c347u : 0x81c323u;
    const uint32_t continuation = *pc;
    const uint32_t draw_site = dimming ? 0x81c348u : 0x81c327u;
    const uint32_t wait_site = dimming ? 0x81c351u : 0x81c330u;
    const uint32_t return_site = dimming ? 0x81c35eu : 0x81c338u;
    const uint16_t stack = 0x1fdbu;
    const uint16_t caller = dimming ? 0x81d0u : 0x8795u;
    const long cap = interp_step_cap();

    while (*pc == continuation && cpu->PB == 0x81u && cpu->DB == data_bank &&
           cpu->S == stack && cpu->ram && cpu->m_flag && !cpu->x_flag &&
           !cpu->D && !cpu->_flag_D &&
           cpu->ram[stack + 2u] == (uint8_t)caller && cpu->ram[stack + 3u] == (uint8_t)(caller >> 8)) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, begin, return_site))
            return true;
        if (*pc == return_site && cpu->S == stack + 1u &&
            !interp_owner_crossed(cpu->S + 2u) &&
            DirectFieldBoundaryReady(cpu, return_site, 1u, *steps, cap)) {
            Interp816 registers = DirectFieldRegisters(cpu, return_site);
            uint8_t opcode;
            if (BoundarySkipsInstruction(&registers) ||
                !Lufia2FindNativeOpcode(cpu, return_site, &opcode) || opcode != 0x60u)
                return false;
            RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, NULL);
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        }
        if (*pc != draw_site || cpu->S != stack)
            return false;
        const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81d9d0u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != draw_site + 3u || !cpu->m_flag)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, draw_site + 3u, wait_site))
            return true;
        if (*pc != wait_site || cpu->S != stack)
            return false;
        const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (frame == DIRECT_FIELD_CALL_HANDOFF) {
            if (ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 3u, wait_site + 3u, data_bank))
                return true;
            while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
                    break;
            }
            if (*pc == 0x85ec9au && RunDirectSchedulerWait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
        } else if (frame != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
    }
    return false;
}
#endif

static bool ResumeDirectTargetDisplayUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool first = *pc == 0x81d640u;
    if ((!first && *pc != 0x81d644u) || cpu->S != 0x1fd1u || cpu->PB != 0x81u ||
        cpu->DB != 0x7eu || cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const uint32_t target = first ? 0x859cc0u : 0x859c64u;
    const DirectFieldCallFlow call = RunDirectFieldCall(cpu, pc, target, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (call == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (call != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ecdbu || cpu->S != 0x1fcbu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != target + 3u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != (first ? 0x81d643u : 0x81d647u))
        return false;
    if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    static const MapTailStep queue_return = {0x85ecefu, 0u, 0x6bu, 1u, 6u};
    if (*pc != queue_return.site || interp_owner_crossed(cpu->S + 3u))
        return false;
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &queue_return, 1u))
        return true;
    const uint32_t staging = target + 4u;
    const uint32_t finish = staging + 18u;
    if (*pc != staging || cpu->S != 0x1fceu || cpu->Y > 0x5au || cpu->Y % 6u)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleDisplayHookOwned) &&
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, staging, finish))
        return true;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != finish || interp_owner_crossed(cpu->S + 3u))
        return false;
    const MapTailStep upload_return = {finish, 0u, 0x6bu, 1u, 6u};
    return RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &upload_return, 1u);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
static bool ResumeDirectBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81d5b8u || !cpu->ram || cpu->S != 0x1fcfu ||
        cpu->PB != 0x81u || cpu->DB != 0x7eu || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81d5b8u, 0x81d5e3u))
        return true;
    if (*pc != 0x81d5e3u)
        return false;
    const DirectFieldCallFlow text = RunDirectFieldCall(cpu, pc, 0x808878u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (text == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (text != DIRECT_FIELD_CALL_NEXT || *pc != 0x81d5e7u)
        return false;
    while (*pc >= 0x81d5e7u && *pc < 0x81d635u) {
        const uint32_t site = *pc;
        if ((site == 0x81d5e7u || site == 0x81d603u || site == 0x81d623u) &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTargetCursorHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
#if defined(LUFIA2_BATTLE_TARGET_MARKER_CLOCK_H)
        if (site == 0x81d60eu &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTargetMarkerHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
#endif
        uint32_t end = 0x81d635u;
        if (site < 0x81d603u)
            end = 0x81d603u;
        else if (site < 0x81d60eu)
            end = 0x81d60eu;
        else if (site < 0x81d623u)
            end = 0x81d623u;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, site, end))
            return true;
        if (*pc == 0x81d618u) {
            const DirectFieldCallFlow marker = RunDirectFieldCall(cpu, pc, 0x81d948u, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (marker == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (marker != DIRECT_FIELD_CALL_NEXT)
                return false;
        }
        if (*pc == site)
            return false;
    }
    if (*pc != 0x81d635u || cpu->S != 0x1fd1u)
        return false;
    const DirectFieldCallFlow draw = RunDirectFieldCall(cpu, pc, 0x81d9d0u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (draw == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (draw != DIRECT_FIELD_CALL_NEXT || *pc != 0x81d638u || !cpu->m_flag)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleTargetInputHookOwned)) {
        static const MapTailStep prepare[] = {
            {0x81d638u, 0xffu, 0xa9u, 2u, 2u},
            {0x81d63au, 0x0012f3u, 0x8fu, 4u, 5u},
            {0x81d63eu, 0x20u, 0xc2u, 2u, 3u},
        };
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                prepare, sizeof prepare / sizeof prepare[0]))
            return true;
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
    if (*pc != 0x81d640u)
        return false;
    if (ResumeDirectTargetDisplayUpload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x81d644u)
        return false;
    if (ResumeDirectTargetDisplayUpload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x81d648u || cpu->m_flag || cpu->x_flag)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleTargetInputHookOwned)) {
        static const MapTailStep narrow = {0x81d648u, 0x20u, 0xe2u, 2u, 3u};
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &narrow, 1u))
            return true;
    }
    if (*pc != 0x81d64au)
        return false;
    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (frame == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeDirectBattleFrameUpkeep(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x1fceu, 0x81d64du, 0x7eu))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (frame == DIRECT_FIELD_CALL_HANDOFF) {
        while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
                break;
        }
    }
#endif
#endif
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

static bool ResumeDirectMapTextReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x809db0u || cpu->PB != 0x80u || cpu->DB != 0x80u ||
        cpu->S != 0x1ff2u || !cpu->ram || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u) != 0x80bef7u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 9u) != 0x83854cu)
        return false;

    static const MapTailStep tail[] = {
        {0x809db0u, 0x0000u, 0x28u, 1u, 4u},
        {0x809db1u, 0x0000u, 0xabu, 1u, 4u},
        {0x809db2u, 0x0000u, 0x6bu, 1u, 6u},
        {0x80bef8u, 0x099bu, 0x9cu, 3u, 4u},
        {0x80befbu, 0x099cu, 0x9cu, 3u, 4u},
        {0x80befeu, 0x0020u, 0xc2u, 2u, 3u},
        {0x80bf00u, 0x0000u, 0x68u, 1u, 5u},
        {0x80bf01u, 0x099eu, 0x8du, 3u, 5u},
        {0x80bf04u, 0x0020u, 0xe2u, 2u, 3u},
        {0x80bf06u, 0x0000u, 0xabu, 1u, 4u},
        {0x80bf07u, 0x0000u, 0x6bu, 1u, 6u},
    };
    return RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        tail, sizeof tail / sizeof tail[0]);
}

static bool ResumeDirectMapInitialSceneRecord(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x809db0u || cpu->PB != 0x80u || cpu->DB != 0x80u ||
        cpu->S != 0x1fecu || !cpu->ram || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u) != 0x80bea7u ||
        cpu->ram[cpu->S + 6u] != 0x5au || cpu->ram[cpu->S + 7u] != 0xbeu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 15u) != 0x838550u)
        return false;
    static const MapTailStep tail[] = {
        {0x809db0u, 0x0000u, 0x28u, 1u, 4u},
        {0x809db1u, 0x0000u, 0xabu, 1u, 4u},
        {0x809db2u, 0x0000u, 0x6bu, 1u, 6u},
        {0x80bea8u, 0x099bu, 0x9cu, 3u, 4u},
        {0x80beabu, 0x099cu, 0x9cu, 3u, 4u},
        {0x80beaeu, 0x0000u, 0x60u, 1u, 6u},
        {0x80be5bu, 0x0000u, 0x28u, 1u, 4u},
        {0x80be5cu, 0x0000u, 0xabu, 1u, 4u},
        {0x80be5du, 0x0000u, 0x7au, 1u, 5u},
        {0x80be5eu, 0x0000u, 0xfau, 1u, 5u},
        {0x80be5fu, 0x0000u, 0x68u, 1u, 4u},
        {0x80be60u, 0x0000u, 0x6bu, 1u, 6u},
    };
    return RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        tail, sizeof tail / sizeof tail[0]);
}

static bool ResumeDirectMapInstallCommit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x83b580u;
    if (*pc != site || cpu->S != 0x1ffau ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x838554u ||
        !Lufia2MapLoadCanCommitDirectly() ||
        !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
        return false;

    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;

    const uint32_t key = site & 0x7fffffu;
    for (unsigned link = s_pre_opcode_hook_heads[key >> 8]; link;
         link = s_pre_opcode_hook_next[link - 1u]) {
        if (s_pre_opcode_hooks[link - 1u].pc24 == key) {
            Lufia2DecompMapLoadCommitBoundary(cpu, site);
            break;
        }
    }
    RunDirectFieldBoundary(cpu, &registers, site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, RunEventTimerLongReturn);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    assert(*pc == 0x838555u && cpu->S == 0x1ffdu);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectMapInstallTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x80cbaeu || cpu->PB != 0x80u || cpu->DB != 0x80u ||
        !MapInstallEventTimerFrame(cpu, cpu->S))
        return false;
    if (ResumeDirectFieldEventTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x80eae4u || cpu->PB != 0x80u || cpu->S != 0x1ff4u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 3u) != 0x83b578u)
        return false;

    static const MapTailStep object_return[] = {
        {0x80eae4u, 0u, 0xabu, 1u, 4u},
        {0x80eae5u, 0u, 0x28u, 1u, 4u},
        {0x80eae6u, 0u, 0x6bu, 1u, 6u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            object_return, sizeof object_return / sizeof object_return[0]))
        return true;
    if (*pc != 0x83b579u || cpu->S != 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 2u) != 0x838554u)
        return false;

    DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x8386eau, 2u, steps, cap,
        write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x83b57cu || cpu->S != 0x1ff9u)
        return false;
    child = RunDirectFieldCall(cpu, pc, 0x838728u, 2u, steps, cap,
        write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x83b57fu || cpu->S != 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 2u) != 0x838554u)
        return false;

    static const MapTailStep map_return[] = {
        {0x83b57fu, 0u, 0x28u, 1u, 4u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            map_return, sizeof map_return / sizeof map_return[0]))
        return true;
    return ResumeDirectMapInstallCommit(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_DIRECT_SCENE_REBUILD_FLAGS)
bool Lufia2DecompActorScenePresentationHookOwned(uint32_t, InterpPreOpcodeHook);

static bool RunSceneFinePositionAtVideoEdge(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x83a746u;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->D || cpu->_flag_D ||
        (!cpu->x_flag && (cpu->ram[0xa8u] || cpu->ram[0xaau])))
        return false;
    const unsigned slot = cpu->ram[0xa7u];
    if (slot >= 40u)
        return false;
    static const uint8_t signature[] = {
        0xa6u, 0xa7u, 0x7bu, 0xbdu, 0xbau, 0x06u, 0xc2u, 0x20u, 0x0au, 0x0au,
        0x0au, 0x0au, 0x48u, 0xe2u, 0x20u, 0x7bu, 0xbdu, 0xe2u, 0x06u, 0xc2u,
        0x20u, 0x0au, 0x0au, 0x0au, 0x0au, 0xa6u, 0xa9u, 0x9fu, 0x3eu, 0xdeu,
        0x7fu, 0x68u, 0x9fu, 0xaeu, 0xddu, 0x7fu, 0xe2u, 0x20u,
    };
    static const uint8_t lengths[] = {2u, 1u, 3u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 3u, 2u, 1u, 1u, 1u, 1u, 2u, 4u, 1u, 4u, 2u};
    static const uint8_t cycles[] = {3u, 2u, 4u, 3u, 2u, 2u, 2u, 2u, 4u, 3u, 2u, 4u, 3u, 2u, 2u, 2u, 2u, 3u, 6u, 5u, 6u, 3u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[index];
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        registers = DirectFieldRegisters(cpu, site);
        const unsigned instruction_cycles = cycles[index] + (site == 0x83a756u && slot >= 0x1eu) +
            (!registers.xf && (site == 0x83a746u || site == 0x83a75fu));
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], instruction_cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += length;
    }
    return false;
}

static bool ResumeDirectSceneFinePosition(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83a746u || !cpu->ram ||
        cpu->S != (cpu->x_flag ? 0x1ff6u : 0x1ffau) ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) !=
            (cpu->x_flag ? 0x83a877u : 0x838583u))
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompActorFinePositionHookOwned) &&
        RunSceneFinePositionAtVideoEdge(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83a76cu || cpu->S != (cpu->x_flag ? 0x1ff6u : 0x1ffau))
        return false;
    static const MapTailStep tail[] = {
        {0x83a76cu, 0u, 0x6bu, 1u, 6u},
    };
    return RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        tail, sizeof tail / sizeof tail[0]);
}

bool Lufia2DecompActorSceneValueHookOwned(uint32_t, InterpPreOpcodeHook);

static int RunDirectSceneRebuildOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunSceneRebuildSpan(registers, registers->mem, pc, opcode);
}

static bool ResumeDirectSceneActorPresentation(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x83a8a2u;
    const unsigned span_length = 0x83a8deu - site;
    if (*pc != site || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ff9u ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0xa7u] >= 40u || BufferSpanCycleBudget(cpu, s_lle_master_deadline) < 58u ||
        !DirectFieldBoundaryReady(cpu, site, span_length, *steps, cap))
        return false;
    static const uint8_t signature[] = {
        0x90u, 0x04u, 0xa6u, 0xa9u, 0x80u, 0x13u, 0xa6u, 0xa7u, 0xe0u, 0x04u,
        0xb0u, 0x30u, 0x8au, 0x9fu, 0xa6u, 0xe5u, 0x7fu, 0xa6u, 0xa9u, 0xafu,
        0xfeu, 0xd0u, 0x7fu, 0xf0u, 0x0eu, 0xa9u, 0xf8u, 0x9fu, 0x8cu, 0xdcu,
        0x7fu, 0xa9u, 0xffu, 0x9fu, 0x8du, 0xdcu, 0x7fu, 0x80u, 0x09u, 0x7bu,
        0x9fu, 0x8cu, 0xdcu, 0x7fu, 0x9fu, 0x8du, 0xdcu, 0x7fu, 0xa9u, 0xf0u,
        0x9fu, 0x1cu, 0xddu, 0x7fu, 0xa9u, 0xffu, 0x9fu, 0x1du, 0xddu, 0x7fu,
    };
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    const unsigned cycles = registers.c ? 39u : cpu->ram[0xa7u] >= 4u ? 11u :
        cpu->ram[0x1d0feu] ? 58u : 54u;
    RunDirectFieldBoundary(cpu, &registers, site, signature[0], cycles,
        steps, write_epoch, dynamic_epoch, RunDirectSceneRebuildOpcode);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;

    for (unsigned phase = 0u; phase < 8u; ++phase) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->PB != 0x83u || cpu->S != 0x1ff9u)
            return false;
        const uint32_t current_site = *pc;
        uint32_t target;
        uint8_t frame_size = 3u;
        switch (current_site) {
        case 0x83a8deu: case 0x83a90au: case 0x83a96fu:
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorScenePresentationHookOwned))
                return false;
            continue;
        case 0x83a92cu: case 0x83a961u:
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorSceneValueHookOwned))
                return false;
            continue;
        case 0x83a906u: target = 0x80c01du; break;
        case 0x83a95eu: target = 0x83a97eu; frame_size = 2u; break;
        case 0x83a96bu: target = 0x83d416u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
        if (current_site == 0x83a906u && *pc == 0x83a90au && cpu->PB == 0x80u)
            cpu->PB = 0x83u;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectSceneActorDelay(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83a87cu || cpu->PB != 0x83u || cpu->S != 0x1ff9u ||
        !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompActorScenePresentationHookOwned))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83a89fu || cpu->S != 0x1ff9u)
        return false;
    const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x83a97eu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return child == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectSceneActorPresentation(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectSceneRebuildFlags(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x83a852u;
    if (*pc != site || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ff9u ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0xa7u] >= 40u || BufferSpanCycleBudget(cpu, s_lle_master_deadline) < 34u)
        return false;
    static const uint8_t signature[] = {
        0xa6u, 0xa7u, 0xbdu, 0x22u, 0x06u, 0x29u, 0x7fu, 0x9du, 0x22u, 0x06u,
        0xbdu, 0x6au, 0x06u, 0x29u, 0x06u, 0x9du, 0x6au, 0x06u, 0xbdu, 0xd2u, 0x05u,
    };
    if (!DirectFieldBoundaryReady(cpu, site, sizeof signature, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, signature[0], 29u,
        steps, write_epoch, dynamic_epoch, RunDirectSceneRebuildOpcode);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83a867u || cpu->S != 0x1ff9u)
        return false;
    const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x83a9d0u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x83a86bu || cpu->S != 0x1ff9u ||
        cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag)
        return false;

    static const MapTailStep activate[] = {
        {0x83a86bu, 0x20u, 0xa9u, 2u, 2u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            activate, sizeof activate / sizeof activate[0]))
        return true;
    const uint32_t store = 0x83a86du;
    if (*pc != store || !cpu->m_flag || !DirectFieldBoundaryReady(cpu, store, 4u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, store);
    cart = Lufia2DecompPlainRomOpcode(&registers, store, 0x9fu, 4u, &offset);
    static const uint8_t store_signature[] = {0x9fu, 0x16u, 0xe3u, 0x7fu};
    if (!cart || memcmp(cart->rom + offset, store_signature, sizeof store_signature))
        return false;
    RunDirectFieldBoundary(cpu, &registers, store, 0x9fu, 5u, steps,
        write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;

    static const struct {
        uint32_t site, target;
        uint8_t frame_size;
    } calls[] = {
        {0x83a871u, 0x83a6dfu, 2u},
        {0x83a874u, 0x83a746u, 3u},
        {0x83a878u, 0x83aa30u, 3u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (*pc != calls[index].site || cpu->S != 0x1ff9u || cpu->PB != 0x83u)
            return false;
        const DirectFieldCallFlow follow_up = RunDirectFieldCall(cpu, pc, calls[index].target,
            calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunNativeRomControl);
        if (follow_up == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (follow_up == DIRECT_FIELD_CALL_HANDOFF && calls[index].site == 0x83a874u && *pc == 0x83a746u) {
            if (ResumeDirectSceneFinePosition(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x83a878u)
                continue;
        }
        if (follow_up != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    return ResumeDirectSceneActorDelay(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
static bool ResumeDirectSceneActorScan(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t scan = 0x83a83bu;
    if (*pc != scan || cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->ram ||
        cpu->S != 0x1ff9u || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->X >= 40u || BufferSpanCycleBudget(cpu, s_lle_master_deadline) < 25u)
        return false;
    static const uint8_t scan_signature[] = {
        0xbdu, 0xd2u, 0x05u, 0xc9u, 0xfeu, 0xd0u, 0x03u, 0x82u, 0x2eu, 0x01u,
        0xc9u, 0xffu, 0xd0u, 0x03u, 0x82u, 0x27u, 0x01u,
    };
    static const uint8_t advance_signature[] = {
        0xcau, 0x30u, 0x03u, 0x82u, 0xc2u, 0xfeu,
    };
    if (!DirectFieldBoundaryReady(cpu, scan, sizeof scan_signature, *steps, cap) ||
        !Lufia2DecompFrameRangeQuiet(0x83a973u, 0x83a979u))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, scan);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, scan, scan_signature[0],
        sizeof scan_signature, &offset);
    const unsigned advance_offset = 0xa973u - 0xa83bu;
    if (!cart || cart->romSize - offset < advance_offset + sizeof advance_signature ||
        memcmp(cart->rom + offset, scan_signature, sizeof scan_signature) ||
        memcmp(cart->rom + offset + advance_offset, advance_signature, sizeof advance_signature))
        return false;
    RunDirectFieldBoundary(cpu, &registers, scan, scan_signature[0], 0u,
        steps, write_epoch, dynamic_epoch, RunDirectSceneRebuildOpcode);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83a84cu)
        return false;
    static const MapTailStep store_actor[] = {
        {0x83a84cu, 0xa7u, 0x86u, 2u, 3u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            store_actor, sizeof store_actor / sizeof store_actor[0]))
        return true;
    if (*pc != 0x83a84eu)
        return false;
    const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x83ab4fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83ab4fu && cpu->S == 0x1ff6u)
        ResumeDirectActorRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x1ff9u, 0x83a852u);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectSceneActorRebuild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    for (unsigned phase = 0u; phase < 80u; ++phase) {
        const uint32_t scene_pc = *pc;
        const uint64_t clock = cpu->master_cycles;
        if (scene_pc == 0x83a852u) {
            if (ResumeDirectSceneRebuildFlags(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
        } else if (scene_pc == 0x83a83bu) {
            if (ResumeDirectSceneActorScan(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
        } else {
            break;
        }
        if (*pc == scene_pc && cpu->master_cycles == clock)
            return false;
    }
    if (*pc != 0x83a979u || cpu->PB != 0x83u || cpu->S != 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 2u) != 0x838561u)
        return false;
    const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x83a998u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x83a97cu || cpu->S != 0x1ff9u)
        return false;
    static const MapTailStep tail[] = {
        {0x83a97cu, 0u, 0x28u, 1u, 4u},
        {0x83a97du, 0u, 0x6bu, 1u, 6u},
    };
    return RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        tail, sizeof tail / sizeof tail[0]);
}

#endif

static bool ResumeDirectMapTransitionActorFlags(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x838584u || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ffdu ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const MapTailStep first[] = {
        {0x838584u, 39u, 0xa2u, 3u, 3u},
    };
    static const MapTailStep clear_flag[] = {
        {0x838587u, 0x0736u, 0xbdu, 3u, 4u},
        {0x83858au, 0xdfu, 0x29u, 2u, 2u},
        {0x83858cu, 0x0736u, 0x9du, 3u, 6u},
        {0x83858fu, 0u, 0xcau, 1u, 2u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            first, sizeof first / sizeof first[0]))
        return true;
    while (*pc == 0x838587u && cpu->X < 40u) {
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                clear_flag, sizeof clear_flag / sizeof clear_flag[0]))
            return true;
        if (*pc != 0x838590u)
            return false;
        const MapTailStep branch = {0x838590u, 0xf5u, 0x10u, 2u, cpu->X == 0xffffu ? 2u : 3u};
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &branch, 1u))
            return true;
    }
    return false;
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
    const uint16_t stack = cpu->S;
    if (*pc != 0x8383a0u || !cpu->ram || stack != 0x1ffdu ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || !cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x79u ||
        cpu->ram[stack + 2u] != 0x80u || interp_owner_crossed(stack + 2u) ||
        (cpu->ram[0x05b5u] & 0x40u) || (cpu->ram[0x09a7u] & 2u))
        return DIRECT_FIELD_CALL_HANDOFF;

    static const MapTailStep request_return = {0x8383dfu, 0u, 0x60u, 1u, 6u};
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x8383a0u, request_return.site))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != request_return.site || cpu->S != stack)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &request_return, 1u))
        return DIRECT_FIELD_CALL_FINISHED;
    return *pc == 0x83807au && cpu->S == stack + 2u ?
        DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_CLOCK)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
static bool ResumeDirectBattleCommandQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x85ecdbu || !cpu->ram ||
        (stack != 0x1fd4u && stack != 0x1fd6u && stack != 0x1fd7u && stack != 0x1fd8u) ||
        cpu->PB != 0x85u ||
        cpu->DB != 0x97u || cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x859dd9u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 4u);
    if (caller != (stack == 0x1fd6u ? 0x818913u : 0x81cbe3u))
        return false;
    if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    RunDirectBattleQueueReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x859ddau || cpu->S != stack + 3u)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTurnDisplayRegionHookOwned) &&
        RunDirectBattleFirstUpload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x859decu)
        return false;
    const DirectFieldCallFlow queued = RunDirectFieldCall(cpu, pc, 0x85ecdbu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunBattleSecondUploadJsl);
    if (queued == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (queued == DIRECT_FIELD_CALL_HANDOFF) {
        if (cpu->S != stack ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859defu)
            return false;
        if (RunDirectBattleQueueRows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        static const MapTailStep queue_return = {0x85ecefu, 0u, 0x6bu, 1u, 6u};
        if (*pc != queue_return.site || interp_owner_crossed(cpu->S + 3u))
            return false;
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &queue_return, 1u))
            return true;
    }
    if (*pc != 0x859df0u || cpu->S != stack + 3u || cpu->Y > 0x5au || cpu->Y % 6u)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTurnDisplayRegionHookOwned) &&
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x859df0u, 0x859e04u))
        return true;
    static const MapTailStep upload_return = {0x859e04u, 0u, 0x6bu, 1u, 6u};
    if (*pc != upload_return.site || interp_owner_crossed(cpu->S + 3u))
        return false;
    return RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &upload_return, 1u);
}
#endif

static bool ResumeDirectBattleCommandDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x81cb99u || (stack != 0x1fdau && stack != 0x1fddu && stack != 0x1fdeu) ||
        cpu->PB != 0x81u ||
        cpu->DB != 0x97u || !cpu->ram || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->X)
        return false;
    for (unsigned tile = 0u; tile < 3u && *pc == 0x81cb99u; ++tile) {
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompCommandTileHookOwned) &&
            RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81cb99u, 0x81cbafu))
            return true;
        if (*pc != 0x81cbafu || cpu->S != stack - 2u)
            return false;
        const DirectFieldCallFlow drawn = RunDirectFieldCall(cpu, pc, 0x81be58u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != 0x81cbb2u || cpu->S != stack - 2u)
            return false;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleCommandLoopHookOwned) &&
            RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81cbb2u, 0x81cbb8u))
            return true;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x81cbb8u || cpu->S != stack || !cpu->m_flag || cpu->x_flag)
        return false;
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompCommandTileHookOwned) &&
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81cbb8u, 0x81cbddu))
        return true;
    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x81cbddu, 0x81be58u, 2u},
        {0x81cbe0u, 0x859dd4u, 3u},
        {0x81cbe4u, 0x81d9d0u, 2u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (*pc != calls[index].site)
            return false;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, calls[index].target,
            calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
        if (child == DIRECT_FIELD_CALL_HANDOFF && calls[index].site == 0x81cbe0u) {
            if (ResumeDirectBattleCommandQueue(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x81cbe4u)
                continue;
        }
#endif
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81cbe7u, 0x81cbedu))
        return true;
    if (*pc != 0x81cbedu || cpu->S != stack || !cpu->m_flag || cpu->x_flag)
        return false;
    const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (frame == DIRECT_FIELD_CALL_HANDOFF && ResumeDirectBattleFrameUpkeep(cpu, pc,
            steps, cap, write_epoch, dynamic_epoch, result, stack - 3u, 0x81cbf0u, 0x97u))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (frame == DIRECT_FIELD_CALL_HANDOFF) {
        while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
                break;
        }
    }
#endif
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static inline bool MenuSpriteFrameParent(const CpuState *cpu, uint16_t stack) {
#if defined(LUFIA2_HAVE_DIRECT_CURSOR_SLIDE)
    if (stack >= 0x1fe3u && stack <= 0x1fedu &&
        (PanelVerticalSlideCaller(cpu, stack + 3u) || PanelHorizontalSlideCaller(cpu, stack + 3u)) &&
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

#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
static int RunDirectMenuSpriteBatch(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    if (site == 0x868b77u || site == 0x868bffu || site == 0x868c10u) {
        const SpriteSlotScanResult span = Lufia2DecompRunSpriteSlotScan(
            registers, cpu, site, opcode, budget, true, dynamic_epoch);
        if (!span.instructions)
            return 0;
        if (span.progress)
            *steps = 0;
        *steps += span.instructions - 1u;
        return (int)span.cycles;
    }
    if (site == 0x868bdau || site == 0x868beau) {
        const int cycles = Lufia2DecompRunSpriteOamClearSpan(registers, cpu, site, opcode, true);
        if (cycles)
            *steps = 4;
        return cycles;
    }
    if (site == 0x868cbfu) {
        const int cycles = Lufia2DecompRunSpriteOamRotateSpan(registers, cpu, site, opcode, true);
        if (cycles)
            *steps = 1;
        return cycles;
    }
    if (site >= 0x868cdau && site < 0x868cf5u)
        return Lufia2DecompRunSpriteSetTableSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, steps);
    return 0;
}
#endif

static bool ResumeDirectMenuSpriteFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool resuming = *pc == 0x868b7au;
    const uint16_t parent = resuming ? cpu->S + 8u : cpu->S;
    if ((!resuming && *pc != 0x868b55u) || cpu->PB != 0x86u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag != resuming || cpu->D || cpu->_flag_D ||
        !MenuSpriteFrameParent(cpu, parent))
        return false;
    if (resuming && (cpu->S != 0x1fe3u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fe4u) != 0x868b5fu))
        return false;
    while (*pc >= 0x868b55u && *pc <= 0x868d46u) {
        const uint32_t site = *pc;
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap) ||
            cpu->S > parent || cpu->S < parent - 24u)
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S + 2u > parent || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > parent || interp_owner_crossed(cpu->S + 3u))))
            return false;
        DirectAccountedSpan batch = NULL;
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        batch = RunDirectMenuSpriteBatch;
#endif
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, batch);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x868b48u || cpu->S != parent - 7u ||
        cpu->ram[cpu->S + 1u] != 0x6eu || cpu->ram[cpu->S + 2u] != 0x8bu)
        return false;
    return RunDirectMenuWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
static int RunDirectMenuWindowStringBatch(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    long tail_steps;
    int cycles = 0;
    switch (site) {
    case 0x8088aau: case 0x8088adu:
        if (budget >= (site == 0x8088aau ? 5u : 4u))
            cycles = Lufia2DecompRunMenuStringRead(registers, cpu, site, opcode, dynamic_epoch, &tail_steps);
        break;
    case 0x8088b4u:
        if (budget >= 2u)
            cycles = Lufia2DecompRunMenuGlyphCall(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x808db3u: case 0x808dbeu:
        if (budget >= 6u)
            cycles = Lufia2DecompRunMenuGlyph(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, budget, &tail_steps);
        break;
    case 0x808922u: case 0x808926u: case 0x808949u: case 0x80894cu: case 0x8089a3u:
        cycles = Lufia2DecompRunMenuNumberEntry(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, &tail_steps);
        break;
    case 0x8088ddu:
        cycles = Lufia2DecompRunRenderPrep(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, &tail_steps);
        break;
    }
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}
#endif

bool Lufia2DecompItemRecordHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool EquipmentListDrawHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x82a3b4u || pc == 0x82a3f0u) && hook == Lufia2DecompEquipmentListDraw;
}

static int RunDirectStatusLayerSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
    if (site >= 0x808878u && site <= 0x808e15u) {
        const int cycles = RunDirectMenuWindowStringBatch(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
#endif
    if (Lufia2DecompIsInventorySpritePc(site)) {
        const int cycles = Lufia2DecompRunInventorySpriteSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    return Lufia2RunNativeContinuation(registers, cpu, site, dynamic_epoch, write_epoch,
        true, room, steps);
}

static bool ResumeDirectStatusLayer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        const bool portrait = site == 0x8283b4u || (site >= 0x82b7d8u && site <= 0x82b7e4u) ||
            (site >= 0x829f0cu && site < 0x829f6fu) ||
            (site >= 0x829214u && site < 0x82922du) ||
            (site >= 0x868d47u && site < 0x868dbbu);
        const bool status = (site >= 0x82a318u && site < 0x82a432u) ||
            (site >= 0x828028u && site < 0x828044u) ||
            (site >= 0x829971u && site < 0x82999bu) ||
            (site >= 0x82f703u && site < 0x82f9f0u) ||
            (site >= 0x81f194u && site <= 0x81f2e6u) ||
            (site >= 0x8294c0u && site <= 0x82950du);
        const bool text = site >= 0x808878u && site <= 0x808e15u;
        bool (*owns_hook)(uint32_t, InterpPreOpcodeHook) = NULL;
        if (site == 0x81f194u || site == 0x81f19du)
            owns_hook = Lufia2DecompItemRecordHookOwned;
        if (site == 0x82a3b4u || site == 0x82a3f0u)
            owns_hook = EquipmentListDrawHookOwned;
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if (site == 0x82803du)
            owns_hook = PalettePanelDispatchHookOwned;
#endif
        if ((!portrait && !status && !text) ||
            !DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap, owns_hook))
            return false;
#if defined(LUFIA2_HAVE_DIRECT_SPRITE_WAIT_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
        if (site == 0x82803du && SchedulerWaitHasHook(site, PalettePanelDispatchHookOwned))
            Lufia2SoundMenuCorrectTarget(cpu, site);
#endif
        if (owns_hook == Lufia2DecompItemRecordHookOwned &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook))
            continue;
        if (site == 0x808922u && RunDirectFieldHook(cpu, pc, steps, write_epoch,
                dynamic_epoch, MenuWindowNumberHookOwned))
            continue;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        if (owns_hook == EquipmentListDrawHookOwned &&
            SchedulerWaitHasHook(site, EquipmentListDrawHookOwned)) {
            if (*steps < 0 || cap - *steps < 16 || s_interp_continuous_read_epoch > UINT64_MAX - 16u)
                return false;
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, EquipmentListDrawHookOwned))
                continue;
            registers = DirectFieldRegisters(cpu, site);
            registers.write_word = bridge_bus_write_word;
        }
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectStatusLayerSpan);
    }
    return true;
}

static bool ResumeDirectMenuWindowString(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x8088aau || (stack != 0x1fe9u && stack != 0x1fe5u) ||
        cpu->PB != 0x80u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 7u) != 0x82932au ||
        cpu->ram[stack + 10u] != 0x38u || cpu->ram[stack + 11u] != 0x8bu)
        return false;
    const uint16_t restore_stack = stack + 9u;
    while (*pc >= 0x808878u && *pc <= 0x808e15u) {
        const uint32_t site = *pc;
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap) ||
            cpu->S < stack - 24u || cpu->S > restore_stack)
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S + 2u > restore_stack || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > restore_stack || interp_owner_crossed(cpu->S + 3u))))
            return false;
        if (site == 0x808922u && SchedulerWaitHasHook(site, MenuWindowNumberHookOwned)) {
            if (*steps < 0 || interp_step_cap() - *steps < 16 ||
                s_interp_continuous_read_epoch > UINT64_MAX - 16u)
                return false;
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, MenuWindowNumberHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
            registers = DirectFieldRegisters(cpu, site);
            registers.write_word = bridge_bus_write_word;
        }
        DirectAccountedSpan batch = NULL;
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        batch = RunDirectMenuWindowStringBatch;
#endif
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, batch);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectMenuWindowRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x82932bu || cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag ||
        cpu->S > 0x1ffdu || cpu->ram[cpu->S + 1u] != 0x38u || cpu->ram[cpu->S + 2u] != 0x8bu)
        return false;
    return RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, 0x82932bu, 0x82932fu);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
static int RunDirectBattleSpriteBatch(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    long tail_steps;
    int cycles = 0;
    switch (site) {
    case 0x81b5c4u: case 0x81b67fu:
        cycles = Lufia2DecompRunBattleSpriteEdges(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x81b5a3u: case 0x81b5b2u: case 0x81b5c1u:
        if (budget >= (site == 0x81b5a3u ? 3u : 2u))
            cycles = Lufia2DecompRunBattleOamHideBoundaries(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x81b5abu: case 0x81b5b8u:
        if (budget < 6u)
            return 0;
        cycles = Lufia2DecompRunOamHide(registers, cpu, site, opcode, dynamic_epoch, write_epoch);
        if (cycles)
            *steps = site == 0x81b5b8u ? 5 : 3;
        return cycles;
    }
    if (!cycles && site >= 0x81b705u && site <= 0x81b7d8u)
        cycles = Lufia2DecompRunBattleOamPack(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, budget, &tail_steps);
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}
#endif

static bool ResumeDirectBattleFrameSprites(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t parent = cpu->S;
    if (*pc != 0x81b5c4u || !cpu->ram || parent > 0x1fd8u || cpu->PB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const bool display = parent == 0x1fbcu && cpu->DB == 0x81u &&
        Lufia2DecompStackLongReturn(cpu->ram + parent + 4u) == 0x8195c1u;
    const uint32_t setup_caller = Lufia2DecompStackLongReturn(cpu->ram + parent + 4u);
    const bool command =
        (setup_caller == 0x81c775u || setup_caller == 0x81c7beu ||
         setup_caller == 0x81c7d7u || setup_caller == 0x81cb75u) &&
        cpu->ram[parent + 7u] == 0xa0u &&
        cpu->ram[parent + 8u] == 0x88u;
    const bool setup = cpu->DB == 0x97u &&
        ((parent == 0x1fd8u && setup_caller == 0x8181e2u) ||
         (parent == 0x1fd6u && (setup_caller == 0x81c75fu || setup_caller == 0x818745u ||
             setup_caller == 0x818917u || command)));
    if (!setup && parent > 0x1fd5u)
        return false;
    const bool party = parent == 0x1fd5u;
    if (party) {
        const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + parent + 4u);
        if ((cpu->DB != 0x81u || caller != 0x81c333u) &&
            (cpu->DB != 0x97u || caller != 0x81c354u))
            return false;
    }
    if ((!display && !party && (parent < 0x1fc3u || (cpu->DB != 0x7eu && cpu->DB != 0x97u))) ||
        Lufia2DecompStackLongReturn(cpu->ram + parent + 1u) != 0x85ec8eu)
        return false;
    const long cap = interp_step_cap();
    while (*pc >= 0x81b5a3u && *pc <= 0x81b7d8u) {
        const uint32_t site = *pc;
        if (cpu->S < parent - 10u || cpu->S > parent ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        if (site == 0x81b680u &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSpriteOverlayHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x22u || opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S + 2u > parent || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (site != 0x81b704u || cpu->S != parent || interp_owner_crossed(cpu->S + 3u))))
            return false;
        if (opcode == 0x20u) {
            const uint32_t target = site == 0x81b5c6u ? 0x81b5a3u : 0x81b705u;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT ||
                (child == DIRECT_FIELD_CALL_HANDOFF && *pc == target))
                continue;
            if (child != DIRECT_FIELD_CALL_DECLINED || site != 0x81b5c6u)
                return false;
        }
        DirectAccountedSpan batch = NULL;
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        batch = RunDirectBattleSpriteBatch;
#endif
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, batch);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x85ec8fu || cpu->S != parent + 3u || !cpu->m_flag || cpu->x_flag)
        return false;
#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
    if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFrameDecisionHookOwned))
#endif
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x85ec8fu, 0x85ec94u))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            break;
    }
#endif
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

#if defined(LUFIA2_HAVE_BATTLE_EFFECT_REPEAT_SPAN) && defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
static int RunDirectDecelerationSpan(Interp816 *registers, CpuState *cpu, uint32_t site, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    long tail_steps;
    int cycles = 0;
    switch (site) {
    case 0x85dd63u:
        if (budget >= 4u)
            cycles = Lufia2DecompRunBattleVelocityEntry(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x85dd6au:
        if (budget >= 8u)
            cycles = Lufia2DecompRunBattleVelocityAxisBranch(registers, cpu, site, opcode, &tail_steps);
        break;
    case 0x85dd78u: case 0x85dd88u: case 0x85dd98u: case 0x85dda4u:
    case 0x85dd87u: case 0x85dd97u: case 0x85dda3u: case 0x85ddafu:
    case 0x85de1cu: case 0x85de1du:
        if (budget >= (opcode == 0x6bu || opcode == 0x7au ? 1u :
                site == 0x85dd78u || site == 0x85dd88u ? 8u : 6u))
            cycles = Lufia2DecompRunBattleVelocityAxisStore(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x81a6adu: case 0x81a6d9u:
        if (budget >= 11u)
            cycles = Lufia2DecompRunBattleEffectPosition(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    }
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static bool ResumeDirectBattleDecelerationVector(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t parent = cpu->S;
    if (*pc != 0x85dd63u || !cpu->ram || parent < 0x1f08u || parent > 0x1ffau ||
        cpu->ram[parent + 4u] != 0x17u || cpu->ram[parent + 5u] != 0x8bu ||
        cpu->PB != 0x85u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag)
        return false;
    const uint32_t return_site = Lufia2DecompStackLongReturn(cpu->ram + parent + 1u) + 1u;
    const BattleMotionCommand *motion = NULL;
    for (unsigned index = 0u; index < sizeof battle_motion_commands / sizeof battle_motion_commands[0]; ++index) {
        if (return_site == battle_motion_commands[index].vector_call + 4u) {
            motion = &battle_motion_commands[index];
            break;
        }
    }
    if (!motion)
        return false;
    const long cap = interp_step_cap();
    while ((*pc >= 0x85dd63u && *pc <= 0x85de6bu) ||
           (*pc >= return_site && *pc <= motion->return_site) ||
           (*pc >= 0x80834cu && *pc <= 0x808377u)) {
        const uint32_t site = *pc;
        if (site == 0x80834cu || site == 0x808377u) {
            if (cpu->S != parent - 6u)
                return false;
            const uint32_t multiplied = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
            if (multiplied != 0x85ddceu && multiplied != 0x85de04u)
                return false;
            if (site == 0x80834cu &&
                RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompBattleMultiplyHookOwned)) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
        }
        const uint16_t floor = site >> 16 == 0x81u ? parent + 3u : parent;
        if (cpu->S < parent - 10u || cpu->S > floor ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S + 2u > parent + 5u || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > parent + 3u || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectDecelerationSpan);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

static bool ResumeDirectBattleSwirlRows(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    const uint16_t stack = cpu->S;
    if (*pc != 0x848c95u || cpu->PB != 0x84u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->Y >= 0x40u || (cpu->Y & 1u))
        return false;
    while (*pc >= 0x848c91u && *pc < 0x848d3fu) {
        const uint32_t site = *pc;
        if (cpu->S != stack || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        if ((site == 0x848c91u &&
                RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSwirlRimHookOwned)) ||
            ((site == 0x848cddu || site == 0x848ce7u || site == 0x848cf3u) &&
                RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSwirlHdmaHookOwned))) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x6bu || opcode == 0x40u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x848d3fu || cpu->S != stack)
        return false;
    const DirectFieldCallFlow wait = RunDirectFieldCall(cpu, pc, 0x848d4du, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (wait == DIRECT_FIELD_CALL_FINISHED)
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (wait == DIRECT_FIELD_CALL_HANDOFF && cpu->S + 2u == stack) {
        while (*pc == 0x848d4du || *pc == 0x848d4fu || *pc == 0x848d51u) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
                continue;
            if (*pc != 0x848d4du || !cpu->m_flag || cpu->D ||
                !DirectFieldBoundaryReady(cpu, *pc, 2u, *steps, cap))
                break;
            Interp816 registers = DirectFieldRegisters(cpu, *pc);
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xa5u, 2u, &offset);
            if (!cart || cart->rom[offset + 1u] != 0x40u || BoundarySkipsInstruction(&registers))
                break;
            RunDirectFieldBoundary(cpu, &registers, *pc, 0xa5u, 3u, steps,
                write_epoch, dynamic_epoch, Lufia2DecompRunFrameWaitBoundary);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
        }
    }
#endif
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectMapGraphicsIndex(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x80efb3u || cpu->S != 0x1feeu || cpu->PB != 0x80u || cpu->DB != 0x80u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u) != 0x838648u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x80efb3u, 0x80f058u))
        return true;
    if (*pc != 0x80f058u || cpu->S != 0x1feeu || cpu->PB != 0x80u || cpu->DB != 0x80u)
        return false;
    const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x808e9du, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x808e9du || cpu->S != 0x1febu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x808e9du, 0x808eefu))
        return true;
    if (*pc >= 0x808eefu && *pc <= 0x808f92u &&
        ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return ResumeDirectMapTilesetUpload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectMapTilesetUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc < 0x80f05cu || *pc >= 0x80f081u ||
        cpu->PB != 0x80u || cpu->DB != 0x80u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    return RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, 0x80f05cu, 0x80f081u);
}

static bool ResumeDirectMapObjectTileBase(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc < 0x83abe9u || *pc > 0x83abf3u || cpu->PB != 0x83u || cpu->DB != 0x7eu ||
        !cpu->ram || cpu->S < 0x1f05u || cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x80f0e6u ||
        interp_owner_crossed(cpu->S + 3u))
        return false;
    while (*pc >= 0x83abe9u && *pc <= 0x83abf3u) {
        if (!DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, *pc);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, *pc, &opcode) ||
            (opcode == 0x6bu && *pc != 0x83abf3u))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunSpriteVramBase);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectMapObjectPass(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->PB != (uint8_t)(*pc >> 16) || cpu->S < 0x1f05u || cpu->S > 0x1ff9u ||
        !cpu->ram || cpu->D || cpu->_flag_D)
        return false;
    while (true) {
        if (ResumeDirectMapObjectTileBase(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc < 0x80f081u || *pc > 0x80f1eeu)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x80f081u, 0x80f1efu))
            return true;
        uint32_t target;
        unsigned frame_size = 3u;
        switch (*pc) {
        case 0x80f0d4u: target = 0x83ab7cu; break;
        case 0x80f0e3u: target = 0x83abe9u; break;
        case 0x80f105u: target = 0x83f9eeu; break;
        case 0x80f14au: target = 0x80f35bu; frame_size = 2u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT &&
            (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x83abe9u))
            return false;
    }
}

static int RunDirectScenePaletteSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    long tail_steps;
    int cycles;
    if (site == 0x80f351u)
        cycles = Lufia2DecompRunForwardBlockMove(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, &tail_steps);
    else if (site == 0x80f354u)
        cycles = Lufia2DecompRunFieldMetatile(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, &tail_steps);
    else
        return 0;
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static bool ResumeDirectScenePalette(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((!(*pc >= 0x80f1f0u && *pc <= 0x80f2f2u) &&
         !(*pc >= 0x80f338u && *pc <= 0x80f35au)) ||
        cpu->PB != 0x80u || !cpu->ram || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f05u || cpu->S > 0x1ffcu)
        return false;
    if (*pc < 0x80f2e5u &&
        RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x80f1f0u, 0x80f2e5u))
        return true;
    if (*pc == 0x80f24bu) {
        const uint16_t stack = cpu->S;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x808e9du, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x808e9du || cpu->S + 3u != stack)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x808e9du, 0x808eefu))
            return true;
        if (*pc >= 0x808eefu && *pc <= 0x808f92u &&
            ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x80f24fu || cpu->S != stack)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x80f24fu, 0x80f2e5u))
            return true;
    }
    if (*pc == 0x80f2e5u) {
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x80f338u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_HANDOFF && child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc >= 0x80f338u && *pc <= 0x80f35au &&
        (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u) ||
         Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x80f2e8u))
        return false;
    while (*pc >= 0x80f338u && *pc <= 0x80f35au) {
        if (!DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, *pc);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, *pc, &opcode) ||
            (opcode == 0x6bu && *pc != 0x80f35au))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectScenePaletteSpan);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x80f2e9u, 0x80f2f2u))
        return true;
    if (*pc != 0x80f2f2u || cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u) ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x6bu, 6u, steps,
        write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool IsDirectReloadActorSite(uint32_t pc) {
    return pc == 0x838649u || (pc >= 0x83a76du && pc <= 0x83a82du) ||
        (pc >= 0x83a9bau && pc <= 0x83ab60u) || (pc >= 0x83ab7cu && pc <= 0x83abf3u) ||
        (pc >= 0x83ac7au && pc <= 0x83acb6u) || (pc >= 0x848193u && pc <= 0x848203u);
}

static int RunDirectReloadActorSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if ((site == 0x83ac8cu && room >= 9u) || (site == 0x83aca1u && room >= 5u)) {
        long tail_steps;
        const int cycles = Lufia2DecompRunFieldOamReset(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, &tail_steps);
        if (cycles)
            *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
        return cycles;
    }
    if ((site >= 0x84819au && site <= 0x84819du) || (site >= 0x8481f6u && site <= 0x8481fbu)) {
        const int cycles = Lufia2DecompRunSpriteUploadScan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if (site >= 0x83ab8au && site <= 0x83aba3u) {
        const int cycles = Lufia2DecompRunSpriteAllocationScan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if (Lufia2DecompIsInventorySpritePc(site))
        return Lufia2DecompRunInventorySpriteSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
    return 0;
}

static bool ResumeDirectReloadActors(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || cpu->D || cpu->_flag_D || cpu->PB != (uint8_t)(*pc >> 16) ||
        cpu->S < 0x1fe6u || cpu->S > 0x1ffcu)
        return false;
    if (*pc == 0x838649u) {
        if (cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag)
            return false;
    } else if (cpu->S > 0x1ff8u || cpu->ram[0x1ff7u] != 0x4bu || cpu->ram[0x1ff8u] != 0x86u ||
               Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u) {
        return false;
    }
    while (IsDirectReloadActorSite(*pc)) {
        const uint32_t site = *pc;
        if (FinishDirectWait(cpu, site, *steps, cap, result))
            return true;
        if (site == 0x83a776u || site == 0x83a787u || site == 0x83a792u ||
            site == 0x83a7c2u || site == 0x83a7cau || site == 0x83a804u) {
            if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompFieldRebuildHookOwned))
                continue;
        }
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
        if (site >= 0x83ab4fu && site <= 0x83ab60u && cpu->S <= 0x1ffcu &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x83a786u) {
            if (ResumeDirectActorRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    cpu->S + 3u, 0x83a787u))
                continue;
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        }
#endif
        if (site == 0x83a783u) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x83ab4fu, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT &&
                (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x83ab4fu))
                return false;
            continue;
        }
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        if ((opcode == 0x20u || opcode == 0x22u) &&
            (site < 0x83a9bau || site > 0x83abf3u) &&
            site != 0x838649u && site != 0x83a770u && site != 0x83a78eu &&
            site != 0x83a7aeu && site != 0x83a7b1u)
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectReloadActorSpan);
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool IsDirectReloadRedrawSite(uint32_t pc) {
    return (pc >= 0x83864cu && pc < 0x838659u) ||
        (pc >= 0x8eb09cu && pc <= 0x8eb0d3u) ||
        (pc >= 0x838d42u && pc <= 0x838e31u) ||
        (pc >= 0x838e66u && pc <= 0x838e75u) ||
        (pc >= 0x80f47au && pc <= 0x80f4ecu) ||
        (pc >= 0x80f6aau && pc <= 0x80f820u);
}

static bool ReloadRedrawOwnsStack(const CpuState *cpu, uint32_t site) {
    if (!cpu->ram || cpu->D || cpu->_flag_D || cpu->PB != (uint8_t)(site >> 16) ||
        cpu->S < 0x1fe6u || cpu->S > 0x1ff8u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u)
        return false;
    if (site >= 0x83864cu && site < 0x838659u)
        return cpu->S == 0x1ff8u && cpu->DB == 0x83u;
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
    if ((site >> 16) == 0x8eu || (site >= 0x838d42u && site <= 0x838e31u))
        return cpu->S <= 0x1ff5u && parent == 0x838654u;
    if ((site >> 16) == 0x80u && cpu->S > 0x1ff1u)
        return false;
    return cpu->S <= 0x1ff5u && parent == 0x838658u;
}

static int RunDirectReloadRedrawSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if ((site >= 0x80f4ccu && site <= 0x80f4ecu) ||
        (site >= 0x80f81cu && site <= 0x80f820u))
        return Lufia2DecompRunFieldRedrawFrame(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
    if (site >= 0x80f734u && site < 0x80f81cu)
        return Lufia2DecompRunFieldLocate(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
    if (site >= 0x80f6aau && site < 0x80f6c6u)
        return Lufia2DecompRunFieldCellIndexSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
    if (site >= 0x80f6c6u && site < 0x80f6dfu)
        return Lufia2DecompRunFieldRowBufferSetup(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
    if (site < 0x80f6dfu || site > 0x80f72fu)
        return 0;
    long tail_steps;
    const int cycles = Lufia2DecompRunFieldMetatile(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, room, &tail_steps);
    if (cycles)
        *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
    return cycles;
}

static bool ResumeDirectReloadRedraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!ReloadRedrawOwnsStack(cpu, *pc))
        return false;
    while (IsDirectReloadRedrawSite(*pc)) {
        const uint32_t site = *pc;
        if (FinishDirectWait(cpu, site, *steps, cap, result))
            return true;
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u)
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            switch (site) {
            case 0x838651u: case 0x8eb0cdu: case 0x838655u: case 0x838e6cu:
            case 0x80f4d9u: case 0x80f4e0u: case 0x80f72cu:
            case 0x80f760u: case 0x80f778u: case 0x80f7abu: case 0x80f7c7u:
                break;
            default:
                return false;
            }
        }
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectReloadRedrawSpan);
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool IsDirectReloadTilemapSite(uint32_t pc) {
    return (pc >= 0x838659u && pc <= 0x838673u) ||
        (pc >= 0x808285u && pc <= 0x808298u) ||
        (pc >= 0x8087fcu && pc <= 0x80884eu) ||
        (pc >= 0x80ed9cu && pc <= 0x80ef8du) ||
        (pc >= 0x80bfaau && pc <= 0x80bfd8u) ||
        (pc >= 0x83f9a5u && pc <= 0x83f9a8u) ||
        (pc >= 0x83a21au && pc <= 0x83a685u);
}

static bool ReloadTilemapOwnsStack(const CpuState *cpu, uint32_t site) {
    if (cpu->ram && cpu->PB == (uint8_t)(site >> 16) && !cpu->D && !cpu->_flag_D &&
        cpu->S >= 0x1feau && cpu->S <= 0x1ff9u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) == 0x83806cu) {
        const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau);
        if ((site >= 0x808285u && site <= 0x808298u) ||
            (site >= 0x8087fcu && site <= 0x80884eu))
            return parent == 0x8eb2d1u;
        if (site >= 0x80ed9cu && site <= 0x80ef8du)
            return parent == 0x8eb2e5u;
        if (site >= 0x80bfaau && site <= 0x80bfd8u)
            return parent == 0x8eb2e5u && cpu->S <= 0x1fefu &&
                Lufia2DecompStackLongReturn(cpu->ram + 0x1ff0u) == 0x80ee9cu;
        if (site >= 0x83f9a5u && site <= 0x83f9a8u)
            return parent == 0x8eb2e5u &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x80eeb8u;
        return false;
    }
    if (!cpu->ram || cpu->D || cpu->_flag_D || cpu->PB != (uint8_t)(site >> 16) ||
        cpu->S < 0x1fe6u || cpu->S > 0x1ffau ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u)
        return false;
    if (site >= 0x838659u && site <= 0x838673u)
        return cpu->S >= 0x1ff8u && (site >= 0x838671u || cpu->DB == 0x83u);
    if (cpu->S > 0x1ff5u)
        return false;
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
    if (site >= 0x83a21au && site <= 0x83a685u)
        return parent == 0x838670u;
    if (site >= 0x80bfaau && site <= 0x80bfd8u)
        return parent == 0x838667u && cpu->S <= 0x1febu &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1fecu) == 0x80ee9cu;
    if (site >= 0x83f9a5u && site <= 0x83f9a8u)
        return parent == 0x838667u &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x80eeb8u;
    return parent == (site >= 0x80ed9cu ? 0x838667u : 0x838660u);
}

static int RunDirectReloadTilemapSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (site >= 0x83a21au && site <= 0x83a685u) {
        if ((site >= 0x83a29bu && site <= 0x83a2a0u) || (site >= 0x83a319u && site <= 0x83a31eu)) {
            const int cycles = Lufia2DecompRunFieldSpriteScan(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, room, steps);
            if (cycles)
                return cycles;
        }
        if (Lufia2DecompIsInventorySpritePc(site))
            return Lufia2DecompRunInventorySpriteSpan(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, room, steps);
    }
    if (site < 0x80ed9cu || site > 0x80ef8du)
        return 0;
    if ((site >= 0x80ee7bu && site <= 0x80ee82u) || (site >= 0x80eedeu && site <= 0x80eee3u)) {
        const int cycles = Lufia2DecompRunFieldPendingScan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if ((site >= 0x80ef34u && site <= 0x80ef39u) || site == 0x80ef8au || site == 0x80ef8bu) {
        const int cycles = Lufia2DecompRunFieldVisibleActorScan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if (site == 0x80edeau || site == 0x80edffu || site == 0x80ee05u ||
        site == 0x80ee17u || site == 0x80ee18u || site == 0x80ee2cu) {
        long tail_steps;
        const int cycles = Lufia2DecompRunFieldAttribute(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, &tail_steps);
        if (cycles) {
            *steps = tail_steps < 0 ? *steps - tail_steps : tail_steps;
            return cycles;
        }
    }
    return Lufia2DecompRunFieldAttributesSpan(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, room, steps);
}

static bool ReloadOamShapeCallMatches(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site != 0x83a461u || registers->x > 6u || (registers->x & 1u))
        return false;
    unsigned offset;
    const unsigned table = 0x83a48au - 0x83a461u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, site, opcode, table + 8u, &offset);
    static const uint16_t targets[] = {0xa4a2u, 0xa4bfu, 0xa501u, 0xa534u};
    if (!cart || cart->rom[offset + 1u] != 0x8au || cart->rom[offset + 2u] != 0xa4u)
        return false;
    const unsigned pointer = offset + table + registers->x;
    const uint16_t target = cart->rom[pointer] | (uint16_t)cart->rom[pointer + 1u] << 8;
    return target == targets[registers->x / 2u];
}

static bool ResumeDirectReloadTilemap(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!ReloadTilemapOwnsStack(cpu, *pc))
        return false;
    while (IsDirectReloadTilemapSite(*pc)) {
        const uint32_t site = *pc;
        if (FinishDirectWait(cpu, site, *steps, cap, result))
            return true;
        if (site == 0x808290u || site == 0x808808u || site == 0x808817u || site == 0x808826u ||
            site == 0x83f9a5u) {
            const uint32_t target = site == 0x83f9a5u ? 0x83f9adu :
                site == 0x808290u ? 0x8087fcu : 0x80882eu;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT &&
                (child != DIRECT_FIELD_CALL_HANDOFF || *pc != target))
                return false;
            continue;
        }
        if (!DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || (opcode == 0xfcu && !ReloadOamShapeCallMatches(&registers, site, opcode)))
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            switch (site) {
            case 0x83865du: case 0x838664u: case 0x83866du:
            case 0x80ee30u: case 0x80ee75u: case 0x80ee99u: case 0x80eeb5u:
            case 0x83a4fau: case 0x83a4fdu:
                break;
            default:
                return false;
            }
        }
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectReloadTilemapSpan);
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
static bool ResumeDirectReloadCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->D || cpu->_flag_D ||
        cpu->S != 0x1ffdu || !cpu->m_flag || cpu->ram[0x1ffeu] != 0x33u || cpu->ram[0x1fffu] != 0x80u)
        return false;
    while (*pc >= 0x83859au && *pc <= 0x8385cdu) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x83859au, 0x8385ceu))
            return true;
        const uint32_t site = *pc;
        uint32_t target;
        uint8_t frame_size = 3u;
        switch (site) {
#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
        case 0x8385afu:
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompMapTransitionPollHookOwned))
                return false;
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
#endif
        case 0x83859au: target = 0x83c0efu; frame_size = 2u; break;
        case 0x8385a5u: target = 0x80e722u; break;
        case 0x8385a9u: target = 0x80cbaeu; break;
        case 0x8385cdu: target = 0x838192u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (child != DIRECT_FIELD_CALL_HANDOFF)
            return false;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
        if (site == 0x83859au && *pc == 0x83c0efu) {
            Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
            if (*pc == 0x83859du)
                continue;
        }
#endif
        if (site == 0x8385a9u && SceneTransitionEventTimerFrame(cpu, cpu->S + (*pc != 0x80cbaeu ? 2u : 0u))) {
            if (*pc == 0x80cbaeu) {
                if (ResumeDirectFieldEventTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            } else if (*pc >= 0x80cbbdu && *pc <= 0x80cc25u &&
                RunDirectEventTimerBody(cpu, pc, steps, cap, write_epoch, dynamic_epoch, true, result)) {
                return true;
            }
            if (*pc == 0x8385adu)
                continue;
        }
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        if (site == 0x8385cdu)
            return ResumeDirectMapRecoveryWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                0x1ff7u, 0x8385d0u, result);
#endif
        return false;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

static bool ResumeDirectMapReloadGraphics(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x838645u || cpu->S != 0x1ff8u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x80ef8eu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x80ef8eu ||
        cpu->S != 0x1ff5u || Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u) != 0x838648u)
        return false;
    static const MapTailStep prologue[] = {
        {0x80ef8eu, 0x0u, 0x48u, 1u, 3u},
        {0x80ef8fu, 0x0u, 0xdau, 1u, 4u},
        {0x80ef90u, 0x0u, 0x5au, 1u, 4u},
        {0x80ef91u, 0x0u, 0x8bu, 1u, 3u},
        {0x80ef92u, 0x0u, 0x08u, 1u, 3u},
        {0x80ef93u, 0x0u, 0x4bu, 1u, 3u},
        {0x80ef94u, 0x0u, 0xabu, 1u, 4u},
        {0x80ef95u, 0x30u, 0xc2u, 2u, 3u},
        {0x80ef97u, 0x5acu, 0xadu, 3u, 5u},
        {0x80ef9au, 0x0u, 0x0au, 1u, 2u},
        {0x80ef9bu, 0x2au, 0x85u, 2u, 4u},
        {0x80ef9du, 0xffffu, 0xa9u, 3u, 3u},
        {0x80efa0u, 0x7fd0c9u, 0x8fu, 4u, 6u},
        {0x80efa4u, 0x20u, 0xe2u, 2u, 3u},
        {0x80efa6u, 0x0u, 0x7bu, 1u, 2u},
        {0x80efa7u, 0x7fd0f7u, 0x8fu, 4u, 5u},
        {0x80efabu, 0x9a9u, 0x8fu, 4u, 5u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            prologue, sizeof prologue / sizeof prologue[0]))
        return true;
    if (*pc != 0x80efafu || cpu->S != 0x1feeu || cpu->PB != 0x80u || cpu->DB != 0x80u)
        return false;
    child = RunDirectFieldCall(cpu, pc, 0x80f2f3u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x80f2f3u ||
        cpu->S != 0x1febu || !cpu->m_flag)
        return false;
    static const MapTailStep select[] = {
        {0x80f2f3u, 0x7f0001u, 0xafu, 4u, 5u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            select, sizeof select / sizeof select[0]))
        return true;
    if (*pc != 0x80f2f7u)
        return false;
    const MapTailStep branch = {0x80f2f7u, 0x28u, 0xf0u, 2u, cpu->_flag_Z ? 3u : 2u};
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &branch, 1u))
        return true;
    static const MapTailStep custom_display[] = {
        {0x80f2f9u, 0x212cu, 0x8du, 3u, 4u},
        {0x80f2fcu, 0x7f0002u, 0xafu, 4u, 5u},
        {0x80f300u, 0x212du, 0x8du, 3u, 4u},
        {0x80f303u, 0x7f0003u, 0xafu, 4u, 5u},
        {0x80f307u, 0x2130u, 0x8du, 3u, 4u},
        {0x80f30au, 0x7f0004u, 0xafu, 4u, 5u},
        {0x80f30eu, 0x2131u, 0x8du, 3u, 4u},
        {0x80f311u, 0xe0u, 0xa9u, 2u, 2u},
        {0x80f313u, 0x2132u, 0x8du, 3u, 4u},
        {0x80f316u, 0x7f0005u, 0xafu, 4u, 5u},
        {0x80f31au, 0x2132u, 0x8du, 3u, 4u},
        {0x80f31du, 0x2106u, 0x9cu, 3u, 4u},
        {0x80f320u, 0x0u, 0x6bu, 1u, 6u},
    };
    static const MapTailStep default_display[] = {
        {0x80f321u, 0x1fu, 0xa9u, 2u, 2u},
        {0x80f323u, 0x212cu, 0x8du, 3u, 4u},
        {0x80f326u, 0x212du, 0x9cu, 3u, 4u},
        {0x80f329u, 0x2131u, 0x9cu, 3u, 4u},
        {0x80f32cu, 0x2130u, 0x9cu, 3u, 4u},
        {0x80f32fu, 0x2106u, 0x9cu, 3u, 4u},
        {0x80f332u, 0xe0u, 0xa9u, 2u, 2u},
        {0x80f334u, 0x2132u, 0x8du, 3u, 4u},
        {0x80f337u, 0x0u, 0x6bu, 1u, 6u},
    };
    if (*pc == 0x80f2f9u &&
        RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            custom_display, sizeof custom_display / sizeof custom_display[0]))
        return true;
    if (*pc == 0x80f321u &&
        RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            default_display, sizeof default_display / sizeof default_display[0]))
        return true;
    return ResumeDirectMapGraphicsIndex(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectMapReloadClears(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83863eu || cpu->S != 0x1ff8u || !cpu->ram ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) != 0x838599u)
        return false;
    static const struct {
        uint32_t site, target, last;
        uint8_t frame_size;
        DirectAccountedSpan span;
    } calls[] = {
        {0x83863eu, 0x8eba81u, 0x8ebae6u, 3u, Lufia2DecompRunFieldRestoreSpan},
        {0x838642u, 0x83ab61u, 0x83ab7bu, 2u, Lufia2DecompRunWorkMemorySpan},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        const uint32_t site = calls[index].site;
        if (*pc != site || cpu->S != 0x1ff8u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
            !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
            return false;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, calls[index].target,
            calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != calls[index].target)
            return false;
        while (*pc >= calls[index].target && *pc <= calls[index].last) {
            if (!DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, *pc);
            registers.write_word = bridge_bus_write_word;
            uint8_t opcode;
            if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, *pc, &opcode))
                return false;
            RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, calls[index].span);
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
    }
    return ResumeDirectMapReloadGraphics(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static int RunDirectMenuMapReloadSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (Lufia2DecompIsInventorySpritePc(site)) {
        const int cycles = Lufia2DecompRunInventorySpriteSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    return Lufia2RunNativeContinuation(registers, cpu, site, dynamic_epoch, write_epoch,
        true, room, steps);
}

static bool ResumeDirectMenuMapReload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site >= 0x808eefu && site <= 0x808f92u)
            return ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (site == 0x80cbaeu) {
            if (ResumeDirectFieldEventTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x83b66bu)
                return false;
            continue;
        }
        const bool menu_exit = site == 0x8283b4u || site == 0x82a46cu ||
            (site >= 0x829a99u && site <= 0x829aa2u) ||
            (site >= 0x868dbbu && site <= 0x868dd6u) ||
            (site >= 0x8eb015u && site <= 0x8eb019u);
        const bool reload = (site >= 0x8385dcu && site <= 0x838645u) ||
            (site >= 0x83b007u && site <= 0x83b15du) ||
            (site >= 0x83b5d3u && site <= 0x83b66du) ||
            (site >= 0x80e722u && site <= 0x80e7deu) ||
            (site >= 0x80e8adu && site <= 0x80e911u) ||
            (site >= 0x80e844u && site <= 0x80e897u) ||
            (site >= 0x8eba81u && site <= 0x8ebae6u) ||
            (site >= 0x83ab61u && site <= 0x83ab7bu) ||
            site == 0x83057du || site == 0x830580u;
        const bool graphics = (site >= 0x80ef8eu && site <= 0x80f058u) ||
            (site >= 0x80f2f3u && site <= 0x80f337u) ||
            (site >= 0x808e9du && site < 0x808eefu);
        if ((!menu_exit && !reload && !graphics) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectMenuMapReloadSpan);
    }
    return true;
}

#if defined(LUFIA2_HAVE_DIRECT_SELECT_POLL_RETURN) && defined(LUFIA2_HAVE_DIRECT_MENU_INPUT_RESUME) && \
    defined(LUFIA2_HAVE_DIRECT_MENU_WAIT_SETUP)
static bool ResumeDirectSelectFieldReload(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || *pc != 0x868296u || cpu->S != 0x1fe9u ||
        cpu->PB != 0x86u || cpu->DB != 0x7eu || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1feau] != 0xe9u || cpu->ram[0x1febu] != 0x81u)
        return false;
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x86802eu || site == 0x80bbceu) {
            const uint32_t target = site == 0x86802eu ? 0x868dbbu : 0x8385dcu;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            cpu->PB = (uint8_t)(*pc >> 16);
            continue;
        }
        if (site >= 0x808eefu && site <= 0x808f92u)
            return ResumeMapReloadDecompression(cpu, pc, steps, write_epoch, dynamic_epoch, result);
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
        if (site == 0x80cbaeu) {
            if (ResumeDirectFieldEventTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x83b66bu)
                return false;
            continue;
        }
#endif
        const bool menu_exit = (site >= 0x868296u && site <= 0x868297u) ||
            (site >= 0x8681eau && site <= 0x8681fau) || site == 0x868032u ||
            (site >= 0x80bbb9u && site < 0x80bbceu);
        const bool reload = (site >= 0x8385dcu && site <= 0x838645u) ||
            (site >= 0x83b5d3u && site <= 0x83b66du) ||
            (site >= 0x80e722u && site <= 0x80e72fu) ||
            (site >= 0x80e844u && site <= 0x80e897u) ||
            (site >= 0x8eba81u && site <= 0x8ebae6u) ||
            (site >= 0x83ab61u && site <= 0x83ab7bu) ||
            site == 0x83057du || site == 0x830580u;
        const bool graphics = (site >= 0x80ef8eu && site <= 0x80f058u) ||
            (site >= 0x80f2f3u && site <= 0x80f337u) ||
            (site >= 0x808e9du && site < 0x808eefu);
        if ((!menu_exit && !reload && !graphics) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || interp_owner_crossed(cpu->S + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, menu_exit ? NULL : RunDirectMenuMapReloadSpan);
    }
    return true;
}
#endif

static bool ResumeDirectMapFadeComplete(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x838518u || cpu->S != 0x1ffdu)
        return false;

    static const struct {
        uint32_t site, operand;
        uint8_t opcode, length, cycles;
    } setup[] = {
        {0x838518u, 0u, 0x7bu, 1u, 2u},
        {0x838519u, 0x7fd0a1u, 0x8fu, 4u, 5u},
        {0x83851du, 8u, 0xa9u, 2u, 2u},
        {0x83851fu, 0x80953bu, 0x22u, 4u, 8u},
        {0x838523u, 0x83c0efu, 0x20u, 3u, 6u},
        {0x838526u, 0u, 0xa2u, 3u, 3u},
        {0x838529u, 0x20u, 0xa0u, 3u, 3u},
        {0x83852cu, 0x80e722u, 0x22u, 4u, 8u},
        {0x838530u, 0x80cbaeu, 0x22u, 4u, 8u},
        {0x838534u, 0x14u, 0xa9u, 2u, 2u},
        {0x838536u, 0x05b3u, 0x0cu, 3u, 6u},
        {0x838539u, 0xffu, 0xa9u, 2u, 2u},
        {0x83853bu, 0x7fd0fdu, 0x8fu, 4u, 5u},
        {0x83853fu, 0x83b5d3u, 0x22u, 4u, 8u},
        {0x838543u, 0x83a998u, 0x20u, 3u, 6u},
        {0x838546u, 0x83b512u, 0x20u, 3u, 6u},
        {0x838549u, 0x80beafu, 0x22u, 4u, 8u},
        {0x83854du, 0x80be4du, 0x22u, 4u, 8u},
        {0x838551u, 0x83b53bu, 0x22u, 4u, 8u},
        {0x838555u, 0x80be75u, 0x22u, 4u, 8u},
        {0x838559u, 0x1cu, 0xa9u, 2u, 2u},
        {0x83855bu, 0x05b3u, 0x1cu, 3u, 6u},
        {0x83855eu, 0x83a82eu, 0x22u, 4u, 8u},
        {0x838562u, 0x83b52eu, 0x20u, 3u, 6u},
        {0x838565u, 0xa7u, 0x64u, 2u, 3u},
        {0x838567u, 0x83ab4fu, 0x22u, 4u, 8u},
        {0x83856bu, 0x05bdu, 0xadu, 3u, 4u},
        {0x83856eu, 0x06bau, 0x8du, 3u, 4u},
        {0x838571u, 0x05beu, 0xadu, 3u, 4u},
        {0x838574u, 0x06e2u, 0x8du, 3u, 4u},
        {0x838577u, 0x05bfu, 0xadu, 3u, 4u},
        {0x83857au, 0x0692u, 0x8du, 3u, 4u},
        {0x83857du, 0x066au, 0x8du, 3u, 4u},
        {0x838580u, 0x83a746u, 0x22u, 4u, 8u},
        {0x838592u, 0x80f821u, 0x22u, 4u, 8u},
        {0x838596u, 0x8385dcu, 0x22u, 4u, 8u},
    };
    for (unsigned index = 0u; index < sizeof setup / sizeof setup[0]; ++index) {
        const uint32_t site = setup[index].site;
        const uint8_t opcode = setup[index].opcode;
        const unsigned length = setup[index].length;
        if (site == 0x838592u && *pc == 0x838584u &&
            ResumeDirectMapTransitionActorFlags(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        /* Paired long calls can leave PB set to the child bank until the next boundary. */
        const uint8_t return_bank = index && setup[index - 1u].opcode == 0x22u
            ? (uint8_t)(setup[index - 1u].operand >> 16) : 0x83u;
        if (*pc != site || cpu->S != 0x1ffdu || cpu->DB != 0x83u ||
            !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
            (cpu->PB != 0x83u && cpu->PB != return_bank) ||
            !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, setup[index].operand,
                length - 1u, steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
            if (site == 0x838523u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83c0efu) {
                Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (*pc == 0x838526u)
                    continue;
            }
#endif
            if (site == 0x838530u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu &&
                cpu->PB == 0x80u && cpu->S == 0x1ffau &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x838533u) {
                if (ResumeDirectFieldEventTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838534u)
                    continue;
            }
            if (site == 0x83853fu && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu) {
                if (ResumeDirectMapHeaderTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838543u)
                    continue;
            }
            if (site == 0x838549u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x809db0u) {
                if (ResumeDirectMapTextReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x83854du)
                    continue;
            }
            if (site == 0x83854du && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x809db0u) {
                if (ResumeDirectMapInitialSceneRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838551u)
                    continue;
            }
            if (site == 0x838551u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu) {
                if (ResumeDirectMapInstallTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838555u)
                    continue;
            }
            if (site == 0x83855eu && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83ab4fu &&
                cpu->S == 0x1ff6u &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 5u) == 0x838561u) {
                const bool returned = ResumeDirectActorRecord(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x1ff9u, 0x83a852u);
#if defined(LUFIA2_HAVE_DIRECT_SCENE_REBUILD_FLAGS)
                if (returned && ResumeDirectSceneActorRebuild(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838562u)
                    continue;
#else
                (void)returned;
#endif
                return FinishDirectWait(cpu, *pc, *steps, cap, result);
            }
            if (site == 0x838567u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83ab4fu &&
                cpu->S == 0x1ffau &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x83856au) {
                const bool returned = ResumeDirectActorRecord(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x1ffdu, 0x83856bu);
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (returned)
                    continue;
            }
#if defined(LUFIA2_HAVE_DIRECT_SCENE_REBUILD_FLAGS)
            if (site == 0x838580u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83a746u) {
                if (ResumeDirectSceneFinePosition(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838584u)
                    continue;
                return false;
            }
#endif
            if (site == 0x838596u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu &&
                cpu->S == 0x1ff0u) {
                if (ResumeDirectMapHeaderTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                return ResumeDirectMapReloadClears(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            }
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(setup[index].operand >> (8u * (byte - 1u))))
                return false;
        RunDirectFieldBoundary(cpu, &registers, site, opcode, setup[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectMapLateFadeReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8385d6u || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ffdu ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ffeu] != 0x33u || cpu->ram[0x1fffu] != 0x80u)
        return false;
    static const MapTailStep tail[] = {
        {0x8385d6u, 1u, 0xa9u, 2u, 2u},
        {0x8385d8u, 0x0622u, 0x1cu, 3u, 6u},
        {0x8385dbu, 0u, 0x60u, 1u, 6u},
        {0x838034u, 0xceu, 0x80u, 2u, 3u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            tail, sizeof tail / sizeof tail[0]))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (*pc == 0x838004u && cpu->S == 0x1fffu)
        return RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
    return false;
}

static bool ResumeDirectRecoveryActorSlotStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x83bb93u;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x008381a7u)
        return false;
    if (RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompActorSlotPhaseHookOwned)) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == 0x83bba1u) {
            const DirectFieldCallFlow flow = RunDirectActorSlotCalls(
                cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (flow == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t service = 0x008381a8u;
            if (flow != DIRECT_FIELD_CALL_NEXT || *pc != service || cpu->PB != 0x83u ||
                !cpu->m_flag || !cpu->x_flag)
                return false;
            const DirectFieldCallFlow next = RunDirectFieldCall(cpu, pc, 0x0083e03eu, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryFieldService);
            if (next == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t resource = 0x008381abu;
            if (next != DIRECT_FIELD_CALL_NEXT || *pc != resource || cpu->PB != 0x83u ||
                !cpu->m_flag || !cpu->x_flag)
                return false;
            const DirectFieldCallFlow loaded = RunDirectFieldCall(cpu, pc, 0x008ebd77u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryFieldService);
            if (loaded == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t field_actor = 0x008381afu;
            /* The paired resource call can leave its mirrored bank in PB. */
            if (loaded != DIRECT_FIELD_CALL_NEXT || *pc != field_actor ||
                (cpu->PB != 0x83u && cpu->PB != 0x8eu) || !cpu->m_flag || !cpu->x_flag)
                return false;
            const DirectFieldCallFlow updated = RunDirectFieldCall(cpu, pc, 0x0083a21au, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryFieldService);
            if (updated == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t trigger = 0x008381b3u;
            if (updated == DIRECT_FIELD_CALL_NEXT && *pc == trigger &&
                cpu->PB == 0x83u && cpu->DB == 0x83u &&
                cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D) {
                const DirectFieldCallFlow checked = RunDirectFieldCall(cpu, pc, 0x008381c6u, 2u,
                    steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryTriggerCall);
                if (checked == DIRECT_FIELD_CALL_FINISHED)
                    return true;
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
                if (checked == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x8381c6u &&
                    RunDirectFieldTriggerFront(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                        0x81b5u, result) == DIRECT_FIELD_CALL_FINISHED)
                    return true;
#endif
            }
            if (ResumeDirectRecoveryTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (ResumeDirectMapRecoveryLoop(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (ResumeDirectMapFadeComplete(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (ResumeDirectMapLateFadeReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            return FinishDirectWait(cpu, *pc, *steps, cap, result);
        }
        return false;
    }
    static const struct {
        uint8_t offset;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } preparation[] = {
        {0u, 0x007fd0feu, 0xafu, 4u, 5u},
        {4u, 6u, 0xf0u, 2u, 2u},
        {6u, 1u, 0xa9u, 2u, 2u},
        {8u, 0x007fe216u, 0x8fu, 4u, 5u},
        {12u, 0xa7u, 0x64u, 2u, 3u},
    };
    for (unsigned index = 0u; index < sizeof preparation / sizeof preparation[0]; ++index) {
        const uint32_t site = entry + preparation[index].offset;
        if (*pc != site)
            continue;
        const unsigned length = preparation[index].length;
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = preparation[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(preparation[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned clocks = preparation[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

static int RunDirectRecoveryActorSlotCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83bb93u, true, true, true);
}

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static DirectFieldCallFlow ResumeDirectIdleScreenEffects(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const uint32_t exit = 0x8480bfu;
    if (*pc != 0x848000u || !cpu->ram || cpu->PB != 0x84u || cpu->DB != 0x83u ||
        !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1261u] || cpu->ram[0x1262u] || stack < 0x1f08u || stack > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x809c75u ||
        interp_owner_crossed(stack + 3u))
        return DIRECT_FIELD_CALL_HANDOFF;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, *pc, exit))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != exit || cpu->S != stack ||
        !DirectFieldBoundaryReady(cpu, exit, 1u, *steps, cap))
        return DIRECT_FIELD_CALL_HANDOFF;
    Interp816 registers = DirectFieldRegisters(cpu, exit);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, exit, 0x6bu, 1u, &offset))
        return DIRECT_FIELD_CALL_HANDOFF;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x6bu, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    return *pc == 0x809c76u && cpu->S == stack + 3u ?
        DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}

static int RunDirectFieldRaiseBrightnessCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x8480e6u, false, true, true);
}

static DirectFieldCallFlow RunDirectFieldBrightness(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t call = 0x809c72u;
    const uint32_t entry = 0x848000u;
    const uint32_t raise = 0x848011u;
    const uint32_t tail = 0x848014u;
    const uint32_t return_site = 0x8480bfu;
    if (*pc != call || cpu->DB != 0x83u || !cpu->x_flag ||
        cpu->ram[0x1261u] != 0x02u || cpu->ram[0x1262u] ||
        lle_bounce_target_excluded(entry) ||
        !DirectFieldBoundaryReady(cpu, call, 4u, *steps, cap))
        return DIRECT_FIELD_CALL_DECLINED;
    Interp816 registers = DirectFieldRegisters(cpu, call);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, call, 0x22u, 4u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x00u ||
        cart->rom[offset + 2u] != 0x80u || cart->rom[offset + 3u] != 0x84u)
        return DIRECT_FIELD_CALL_DECLINED;

    const uint16_t stack = cpu->S;
    RunDirectFieldBoundary(cpu, &registers, call, 0x22u, 8u,
        steps, write_epoch, dynamic_epoch, RunDirectTextOpcode);
    *pc = entry;
    ++*steps;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, entry, raise))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != raise)
        return DIRECT_FIELD_CALL_HANDOFF;
    const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, 0x8480e6u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectFieldRaiseBrightnessCall);
    if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != tail || cpu->S + 3u != stack)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, tail, return_site))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != return_site || !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return DIRECT_FIELD_CALL_HANDOFF;
    registers = DirectFieldRegisters(cpu, *pc);
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset))
        return DIRECT_FIELD_CALL_HANDOFF;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x6bu, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    return *pc == 0x809c76u && cpu->S == stack ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}
#endif

static bool RunDirectFieldTickEntry(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x809c72u && *pc != 0x809c76u) || cpu->PB != 0x80u || !cpu->ram ||
        cpu->S < 0x1f08u || cpu->S > 0x1ffcu ||
        !cpu->m_flag || cpu->D || cpu->_flag_D)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
    if (caller != 0x838076u && caller != 0x8381a0u)
        return false;

    const long step_cap = interp_step_cap();
    DirectFieldCallFlow effects = DIRECT_FIELD_CALL_NEXT;
    if (*pc == 0x809c72u) {
        effects = DIRECT_FIELD_CALL_DECLINED;
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
        effects = RunDirectFieldBrightness(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
#endif
        if (effects == DIRECT_FIELD_CALL_DECLINED)
            effects = RunDirectFieldCall(cpu, pc, 0x848000u, 3u,
                steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectTextOpcode);
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
        if (effects == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x848000u)
            effects = ResumeDirectIdleScreenEffects(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
#endif
    }
    if (effects == DIRECT_FIELD_CALL_FINISHED ||
        FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (effects != DIRECT_FIELD_CALL_NEXT || *pc != 0x809c76u)
        return false;

    DirectFieldCallFlow timers = RunDirectFieldCall(cpu, pc, 0x80c21au, 2u,
        steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectTextOpcode);
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
    if (timers == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80c21au)
        timers = ResumeDirectFieldWindowTimer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#endif
    if (timers == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (timers != DIRECT_FIELD_CALL_NEXT || *pc != 0x809c79u)
        return false;
    const DirectFieldCallFlow text = RunDirectFieldText(cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
    return text == DIRECT_FIELD_CALL_FINISHED ||
        FinishDirectWait(cpu, *pc, *steps, step_cap, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
static int RunDirectPlayerCellTailOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (opcode == 0x6bu)
        return Lufia2DecompRunReturn(registers, site, opcode, true, true, false);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static bool RunDirectPlayerCellTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83fb74u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffcu || cpu->X == 0xffffu ||
        interp_owner_crossed(cpu->S + 3u) ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x0083bda5u)
        return false;
    static const struct {
        uint32_t site;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } cell[] = {
        {0x83fb74u, 0x20u, 0xc2u, 2u, 3u},
        {0x83fb76u, 0x007f0000u, 0xbfu, 4u, 6u},
        {0x83fb7au, 0x03ffu, 0x29u, 3u, 3u},
        {0x83fb7du, 0u, 0x18u, 1u, 2u},
        {0x83fb7eu, 0x007fd03eu, 0x6fu, 4u, 6u},
        {0x83fb82u, 0u, 0xaau, 1u, 2u},
        {0x83fb83u, 0x20u, 0xe2u, 2u, 3u},
        {0x83fb85u, 0u, 0x7bu, 1u, 2u},
        {0x83fb86u, 0x007f0000u, 0xbfu, 4u, 5u},
        {0x83fb8au, 0u, 0x6bu, 1u, 6u},
    };
    for (unsigned index = 0u; index < sizeof cell / sizeof cell[0]; ++index) {
        const uint32_t site = cell[index].site;
        const unsigned length = cell[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, cell[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(cell[index].operand >> (8u * (byte - 1u))))
                return false;
        RunDirectFieldBoundary(cpu, &registers, site, cell[index].opcode, cell[index].cycles,
            steps, write_epoch, dynamic_epoch, RunDirectPlayerCellTailOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
static bool ResumeDirectPlayerMovementCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const uint16_t actor_stack = stack + 4u;
    if (*pc != 0x83bcbbu || !cpu->ram || stack != 0x1ff8u ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x1fu ||
        cpu->ram[stack + 2u] != 0xbcu || cpu->ram[stack + 3u] != 0xbbu ||
        cpu->ram[stack + 4u] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + actor_stack + 1u) != 0x838080u)
        return false;
    static const MapTailStep clear_slot = {0x83bcbbu, 0xa7u, 0x64u, 2u, 3u};
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &clear_slot, 1u))
        return true;
    if (*pc != 0x83bcbdu)
        return false;
    const DirectFieldCallFlow record = RunDirectFieldCall(cpu, pc, 0x83ab4fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (record == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (record != DIRECT_FIELD_CALL_NEXT &&
        (record != DIRECT_FIELD_CALL_HANDOFF ||
            !ResumeDirectActorRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch, stack, 0x83bcc1u)))
        return false;
    RunDirectActorRecordCallerTail(cpu, pc, steps, write_epoch, dynamic_epoch);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83bc20u)
        return false;
    const DirectFieldCallFlow player = RunDirectPlayerSlotContinuation(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, actor_stack, result);
    if (player == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (player != DIRECT_FIELD_CALL_NEXT)
        return false;
    const DirectFieldCallFlow actors = RunDirectActorSlotCalls(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
    if (actors == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return actors == DIRECT_FIELD_CALL_NEXT && *pc == 0x838081u &&
        Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectPlayerMovementTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (!cpu->ram || stack != 0x1ff6u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0xbau || cpu->ram[stack + 2u] != 0xbcu)
        return false;
    while (*pc >= 0x83bdcau && *pc <= 0x83bdfbu) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x83bdcau, 0x83bdfcu))
            return true;
        const uint32_t site = *pc;
        uint32_t target;
        uint8_t frame_size = 3u;
        switch (site) {
        case 0x83bdd8u: case 0x83bdf1u: target = 0x83ab4fu; break;
        case 0x83bde8u: target = 0x83d350u; break;
        case 0x83bdecu: target = 0x83c7c7u; frame_size = 2u; break;
        case 0x83bdfbu: {
            static const MapTailStep tail = {0x83bdfbu, 0u, 0x60u, 1u, 6u};
            if (interp_owner_crossed(stack + 2u))
                return false;
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u))
                return true;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
            return ResumeDirectPlayerMovementCaller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
            return false;
#endif
        }
        default: return false;
        }
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (child != DIRECT_FIELD_CALL_HANDOFF || target != 0x83ab4fu ||
            !ResumeDirectActorRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch, stack,
                site + 4u))
            return false;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectPlayerMovementCommit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ff6u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const MapTailStep facing[] = {
        {0x83bdbau, 8u, 0xa9u, 2u, 2u},
        {0x83bdbcu, 0x05b5u, 0x0cu, 3u, 6u},
        {0x83bdbfu, 0xffu, 0xa9u, 2u, 2u},
        {0x83bdc1u, 0x1272u, 0x8du, 3u, 4u},
    };
    if (*pc == 0x83bdb6u) {
        const DirectFieldCallFlow action = RunDirectFieldCall(cpu, pc, 0x83d350u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (action == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (action != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    for (unsigned index = 0u; index < sizeof facing / sizeof facing[0]; ++index) {
        if (*pc != facing[index].site)
            continue;
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                facing + index, sizeof facing / sizeof facing[0] - index))
            return true;
        break;
    }
    if (*pc == 0x83bdc4u) {
        const DirectFieldCallFlow step = RunDirectFieldCall(cpu, pc, 0x83c180u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (step == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (step != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc != 0x83bdc7u)
        return false;
    const DirectFieldCallFlow acknowledge = RunDirectFieldCall(cpu, pc, 0x83c0fau, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (acknowledge == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return acknowledge == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectPlayerMovementTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool RunDirectPlayerCellDirection(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83bda6u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint8_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } direction[] = {
        {0x83bda6u, 5u, 0xc9u, 2u, 2u},
        {0x83bda8u, 0x0au, 0xd0u, 2u, 2u},
        {0x83bdaau, 0x22u, 0xa5u, 2u, 3u},
        {0x83bdacu, 1u, 0xc9u, 2u, 2u},
        {0x83bdaeu, 4u, 0xd0u, 2u, 2u},
        {0x83bdb0u, 8u, 0xa9u, 2u, 2u},
        {0x83bdb2u, 2u, 0x80u, 2u, 3u},
        {0x83bdb4u, 0x22u, 0xa5u, 2u, 3u},
    };
    for (unsigned index = 0u; index < sizeof direction / sizeof direction[0]; ++index) {
        const uint32_t site = direction[index].site;
        if (*pc != site)
            continue;
        const unsigned length = direction[index].length;
        if (!DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = direction[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart || cart->rom[offset + 1u] != direction[index].operand)
            return false;
        const unsigned clocks = direction[index].cycles + (opcode == 0xd0u && !cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return ResumeDirectPlayerMovementCommit(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static int RunDirectPlayerFacingCellCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83fb12u, true, true, registers->xf);
}

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
static bool ResumeDirectPlayerLeaderAction(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83be9au || stack != 0x1ff6u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x7au || cpu->ram[stack + 2u] != 0xbcu)
        return false;

    while (*pc >= 0x83be9au && *pc < 0x83bf13u) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x83be9au, 0x83bf13u))
            return true;
        const uint32_t site = *pc;
        uint32_t target;
        unsigned width = 2u;
        switch (site) {
        case 0x83be9au: target = 0x80e817u; width = 3u; break;
        case 0x83bea0u: target = 0x83c32du; break;
        case 0x83bea6u: target = 0x83d3a1u; width = 3u; break;
        case 0x83beb0u: target = 0x8ec05fu; width = 3u; break;
        case 0x83bebdu: target = 0x83ba06u; break;
        case 0x83becbu: target = 0x83bb08u; break;
        case 0x83bed3u: target = 0x83bf33u; break;
        case 0x83bedcu: target = 0x83fb8bu; break;
        case 0x83beeau: target = 0x83bfb4u; break;
        case 0x83beffu: target = 0x83c40eu; break;
        default: return false;
        }
        if (cpu->S != stack)
            return false;
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, width,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (child != DIRECT_FIELD_CALL_HANDOFF || site != 0x83bed3u)
            return false;

        if (*pc == 0x83c0efu && cpu->S == stack - 4u)
            Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
        if (*pc == 0x83c0f9u && cpu->S == stack - 4u &&
            cpu->ram[stack - 3u] == 0x35u && cpu->ram[stack - 2u] == 0xbfu) {
            static const MapTailStep probe_return = {0x83c0f9u, 0u, 0x60u, 1u, 6u};
            if (interp_owner_crossed(stack - 2u))
                return false;
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &probe_return, 1u))
                return true;
        }
        if (*pc != 0x83bf36u || cpu->S != stack - 2u ||
            cpu->ram[stack - 1u] != 0xd5u || cpu->ram[stack] != 0xbeu)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x83bf36u, 0x83bf39u))
            return true;
        if (*pc != 0x83bf39u)
            return false;
        const DirectFieldCallFlow cell = RunDirectFieldCall(cpu, pc, 0x83fb12u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerFacingCellCall);
        if (cell == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cell != DIRECT_FIELD_CALL_NEXT || *pc != 0x83bf3du || cpu->S != stack - 2u ||
            interp_owner_crossed(stack))
            return false;
        static const MapTailStep cell_return = {0x83bf3du, 0u, 0x60u, 1u, 6u};
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &cell_return, 1u))
            return true;
        if (*pc != 0x83bed6u)
            return false;
    }
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectPlayerFacingCellReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83bf3du || stack != 0x1ff4u || !cpu->ram || cpu->PB != 0x83u ||
        cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff5u] != 0x92u || cpu->ram[0x1ff6u] != 0xbeu ||
        cpu->ram[0x1ff7u] != 0x7au || cpu->ram[0x1ff8u] != 0xbcu ||
        cpu->ram[0x1ff9u] != 0x1fu || cpu->ram[0x1ffau] != 0xbcu ||
        cpu->ram[0x1ffbu] != 0xbbu || cpu->ram[0x1ffcu] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838080u)
        return false;
    static const uint32_t returns[] = {0x83bf3du, 0x83bf13u};
    for (unsigned index = 0u; index < sizeof returns / sizeof returns[0]; ++index) {
        const uint32_t site = returns[index];
        if (*pc != site || cpu->S != stack + 2u * index ||
            interp_owner_crossed(cpu->S + 2u) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, site, 0x60u, 1u, &offset))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (index != 0u)
            break;

        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x83be93u, 0x83be95u))
            return true;
        if (*pc != 0x83be95u)
            return false;
        const DirectFieldCallFlow buttons = RunDirectFieldCall(cpu, pc, 0x83867bu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (buttons == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (buttons != DIRECT_FIELD_CALL_NEXT || *pc != 0x83be98u)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x83be98u, 0x83be9au))
            return true;
        if (*pc == 0x83be9au &&
            ResumeDirectPlayerLeaderAction(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }

    if (*pc != 0x83bc7bu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x83bc7bu, 0x83bcb8u))
        return true;
    if (*pc != 0x83bcb8u)
        return false;
    const DirectFieldCallFlow movement = RunDirectFieldCall(cpu, pc, 0x83bcc8u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (movement == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return movement == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectPlayerMovementCaller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool RunDirectPlayerFacingCellProbe(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x83bf36u;
    const long cap = interp_step_cap();
    if (*pc != site || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->D || !DirectFieldBoundaryReady(cpu, site, 3u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xadu, 3u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x92u || cart->rom[offset + 2u] != 0x06u)
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0xadu, 4u, steps, write_epoch, dynamic_epoch,
        Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83bf39u)
        return false;
    const DirectFieldCallFlow cell = RunDirectFieldCall(cpu, pc, 0x83fb12u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerFacingCellCall);
    if (cell == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    return cell == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectPlayerFacingCellReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
}

static int RunDirectPlayerCellProbeCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site == 0x83fb71u)
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83f9d4u, false, true, registers->xf);
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83fb71u, true, true, registers->xf);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
static bool ResumeDirectPlayerMapCell(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83fb71u || !cpu->ram || (stack != 0x1ff3u && stack != 0x1ff1u))
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 1u);
    if ((stack != 0x1ff3u ||
            (caller != 0x83bd0au && caller != 0x83bd2eu && caller != 0x83bda5u)) &&
        (stack != 0x1ff1u || (caller != 0x83be07u && caller != 0x83c423u && caller != 0x83c255u)))
        return false;
    const DirectFieldCallFlow offset = RunDirectFieldCall(cpu, pc, 0x83f9d4u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerCellProbeCall);
    if (offset == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (offset != DIRECT_FIELD_CALL_NEXT)
        return false;
    while (*pc >= 0x83fb74u && *pc <= 0x83fb8au) {
        const uint32_t site = *pc;
        if (cpu->S > stack || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x40u ||
            (opcode == 0x6bu && (site != 0x83fb8au || cpu->S != stack || interp_owner_crossed(stack + 3u))))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectPlayerItemRegion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8eb653u || cpu->S != 0x1ff2u || !cpu->ram ||
        cpu->PB != 0x8eu || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag || cpu->ram[0x1ff3u] != 0x83u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff4u) != 0x83bd61u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x8eb653u, 0x8eb739u))
        return true;
    const uint32_t site = 0x8eb739u;
    if (*pc != site || cpu->S != 0x1ff3u || cpu->DB != 0x83u ||
        interp_owner_crossed(0x1ff6u) || !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x6bu, steps, cap, write_epoch, dynamic_epoch, NULL);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectPlayerMovementCellExit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83be04u || cpu->S != 0x1ff4u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const DirectFieldCallFlow cell = RunDirectFieldCall(cpu, pc, 0x83fb71u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (cell == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (cell == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x83be08u || cpu->S != 0x1ff4u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x83be08u, 0x83be32u))
        return true;
    const MapTailStep return_to_movement = {0x83be32u, 0u, 0x60u, 1u, 6u};
    if (*pc != return_to_movement.site || cpu->S != 0x1ff4u ||
        interp_owner_crossed(0x1ff6u) || cpu->ram[0x1ff5u] != 0x76u ||
        cpu->ram[0x1ff6u] != 0xbdu)
        return false;
    return RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, &return_to_movement, 1u);
}

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
static bool ResumeDirectTerrainActor(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x83ddcau && *pc != 0x83dde9u) || !cpu->ram || cpu->S != 0x1ff9u ||
        cpu->PB != 0x83u || cpu->DB != 0x91u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ffau] != 0x83u ||
        cpu->ram[0x1ffbu] != 0xceu || cpu->ram[0x1ffcu] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838080u)
        return false;

    static const struct { uint32_t start, end; } regions[] = {
        {0x83d5c3u, 0x83d5e0u}, {0x83d5fdu, 0x83d60fu},
        {0x83da71u, 0x83da9au}, {0x83dde9u, 0x83de11u},
        {0x83f9b6u, 0x83f9d0u}, {0x83fa12u, 0x83fa3fu},
        {0x83d9c6u, 0x83dab3u}, {0x83dc45u, 0x83dd44u},
        {0x83ddcau, 0x83ddd0u}, {0x83fb12u, 0x83fb28u},
    };
    for (;;) {
        const uint32_t site = *pc;
        if (site == 0x83bbcfu) {
            if (cpu->S != 0x1ffcu)
                return false;
            const DirectFieldCallFlow actors = RunDirectActorSlotCalls(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
            return actors == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result) ||
                (actors == DIRECT_FIELD_CALL_NEXT && *pc == 0x838081u &&
                    Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result));
        }

        uint32_t target = 0u;
        uint8_t frame_size = 2u;
        uint8_t opcode = 0u;
        switch (site) {
        case 0x83ddfbu: target = 0x83fa12u; frame_size = 3u; break;
        case 0x83fa1bu: target = 0x83f9b6u; break;
        case 0x83d5fdu: target = 0x83da8au; break;
        case 0x83d600u: target = 0x83da71u; break;
        case 0x83dc75u: target = 0x83d9c6u; break;
        case 0x83da4du: target = 0x83da5bu; break;
        case 0x83da6au: target = 0x83fb12u; frame_size = 3u; break;
        case 0x83dccdu:
            if (cpu->S != 0x1ff9u || cpu->X != 2u)
                return false;
            opcode = 0xfcu;
            break;
        case 0x83f9cfu: case 0x83fa3eu: case 0x83da99u: case 0x83da89u:
        case 0x83da5au: case 0x83da70u: case 0x83dd43u: case 0x83d60eu: case 0x83fb27u: {
            const bool long_return = site == 0x83fb27u || site == 0x83fa3eu;
            if (interp_owner_crossed(cpu->S + (long_return ? 3u : 2u)))
                return false;
            const MapTailStep tail = {site, 0u, long_return ? 0x6bu : 0x60u, 1u, 6u};
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        default:
            for (unsigned index = 0u; index < sizeof regions / sizeof regions[0]; ++index) {
                if (site < regions[index].start || site >= regions[index].end)
                    continue;
                if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                        result, regions[index].start, regions[index].end))
                    return true;
                break;
            }
            if (*pc == site)
                return false;
            continue;
        }

        if (target) {
            const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (flow == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (flow != DIRECT_FIELD_CALL_DECLINED) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                if (*pc == site)
                    return false;
                continue;
            }
            opcode = frame_size == 2u ? 0x20u : 0x22u;
        }
        const unsigned length = frame_size + 1u;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        uint8_t native_opcode;
        if (!cart || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap) ||
            BoundarySkipsInstruction(&registers) ||
            !Lufia2FindNativeOpcode(cpu, site, &native_opcode) || native_opcode != opcode)
            return false;
        if (target) {
            if (cart->rom[offset + 1u] != (uint8_t)target ||
                cart->rom[offset + 2u] != (uint8_t)(target >> 8) ||
                (frame_size == 3u && cart->rom[offset + 3u] != (uint8_t)(target >> 16)))
                return false;
        } else {
            const unsigned index_address = 0xdd18u + cpu->X;
            const unsigned target_offset = (offset & ~0x7fffu) | (index_address & 0x7fffu);
            if (cart->rom[offset + 1u] != 0x18u || cart->rom[offset + 2u] != 0xddu ||
                target_offset + 1u >= cart->romSize ||
                cart->rom[target_offset] != 0x32u || cart->rom[target_offset + 1u] != 0xddu)
                return false;
        }
        registers.write_word = bridge_bus_write_word;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == site)
            return false;
    }
}
#endif

static bool ResumeDirectPlayerTerrainOffset(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83f9d4u || !cpu->ram || cpu->PB != 0x83u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838080u)
        return false;
    const bool terrain_script = cpu->S == 0x1ff1u && cpu->DB == 0x91u &&
        cpu->ram[0x1ff2u] == 0x55u && cpu->ram[0x1ff3u] == 0xf7u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff4u) == 0x83f696u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff7u) == 0x83ddc9u;
    const bool object_tiles = cpu->S == 0x1ff0u && cpu->DB == 0x7fu &&
        cpu->ram[0x1ff1u] == 0xd6u && cpu->ram[0x1ff2u] == 0xf8u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff5u) == 0x83f7c8u &&
        cpu->ram[0x1ff8u] == 0xe8u && cpu->ram[0x1ff9u] == 0xddu;
    if (!terrain_script && !object_tiles)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const uint64_t before = cpu->master_cycles;
        uint32_t target;
        uint8_t frame_size = 2u;
        switch (site) {
        case 0x83f8e1u: target = 0x83f9d9u; break;
        case 0x83f8ffu: case 0x83f919u: target = 0x83f91fu; break;
        case 0x83f7c9u: target = 0x83f933u; break;
        case 0x83f7ccu: target = 0x83f7dfu; break;
        case 0x83f7cfu: target = 0x83f7d4u; frame_size = 3u; break;
        case 0x83f7f2u: target = 0x80e722u; frame_size = 3u; break;
        case 0x83f933u: target = 0x83f611u; break;
        case 0x83f936u: target = 0x838e85u; frame_size = 3u; break;
        case 0x83f9d9u: target = 0x83f9f7u; break;
        case 0x83f760u: case 0x83f77du: target = 0x83f784u; break;
        case 0x83f697u: target = 0x83f933u; break;
        case 0x83f6acu: target = 0x83f6cau; break;
        case 0x83f91eu: case 0x83f932u: case 0x83f7d3u: case 0x83f7f7u:
        case 0x83f7deu: case 0x83f97bu:
        case 0x83f9edu: case 0x83fa11u: case 0x83f783u: case 0x83f6afu: {
            const bool long_return = site == 0x83f783u || site == 0x83f6afu ||
                site == 0x83f91eu || site == 0x83f7deu;
            if (interp_owner_crossed(cpu->S + (long_return ? 3u : 2u)))
                return false;
            const MapTailStep tail = {site, 0u, long_return ? 0x6bu : 0x60u, 1u, 6u};
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u))
                return true;
            if (cpu->master_cycles == before)
                return false;
            continue;
        }
        default: {
            uint32_t first, end;
            if (site >= 0x83f9d4u && site < 0x83fa12u) {
                first = 0x83f9d4u; end = 0x83fa12u;
            } else if (site >= 0x83f756u && site < 0x83f784u) {
                first = 0x83f756u; end = 0x83f784u;
            } else if (site >= 0x83f697u && site < 0x83f6b0u) {
                first = 0x83f697u; end = 0x83f6b0u;
            } else if (object_tiles && site >= 0x83f8d7u && site < 0x83f97cu) {
                first = 0x83f8d7u; end = 0x83f97cu;
            } else if (object_tiles && site >= 0x83f7c9u && site < 0x83f7f8u) {
                first = 0x83f7c9u; end = 0x83f7f8u;
            } else {
                return false;
            }
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, first, end))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        }
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED ||
            FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_DECLINED || cpu->master_cycles == before)
            return false;
    }
}

static bool ResumeDirectPlayerSecondaryProbe(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83c0efu || !cpu->ram || cpu->S != 0x1ff2u ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff5u] != 0x84u ||
        cpu->ram[0x1ff6u] != 0xbdu || cpu->ram[0x1ff7u] != 0xbau ||
        cpu->ram[0x1ff8u] != 0xbcu)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const uint64_t before = cpu->master_cycles;
        if (site == 0x83c0efu && cpu->S == 0x1ff2u) {
            Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
        } else if (site == 0x83ab4fu) {
            if (cpu->S != 0x1ff1u ||
                Lufia2DecompStackLongReturn(cpu->ram + 0x1ff2u) != 0x83c068u ||
                !ResumeDirectActorRecord(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x1ff4u, 0x83c069u))
                return false;
        } else if (site == 0x83c078u) {
            if (cpu->S != 0x1ff4u || interp_owner_crossed(0x1ff6u))
                return false;
            static const MapTailStep tail = {0x83c078u, 0u, 0x60u, 1u, 6u};
            return RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u);
        } else if (site >= 0x83c01fu && site < 0x83c078u) {
            uint32_t target;
            unsigned frame_size = 3u;
            switch (site) {
            case 0x83c021u: case 0x83c035u: target = 0x83fb12u; break;
            case 0x83c027u: target = 0x83c079u; break;
            case 0x83c030u: target = 0x83c0efu; frame_size = 2u; break;
            case 0x83c039u: target = 0x83fb9fu; frame_size = 2u; break;
            case 0x83c04fu: target = 0x80dcdau; break;
            case 0x83c065u: target = 0x83ab4fu; break;
            case 0x83c06du: target = 0x83d350u; break;
            case 0x83c073u: target = 0x848766u; break;
            default:
                if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                        write_epoch, dynamic_epoch, result, 0x83c01fu, 0x83c078u))
                    return true;
                if (*pc == site)
                    return false;
                continue;
            }
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (child == DIRECT_FIELD_CALL_DECLINED)
                return false;
        } else {
            return false;
        }
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->master_cycles == before)
            return false;
    }
}

static bool ResumeDirectPlayerMovementRegionTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    while (*pc >= 0x83bd6bu && *pc < 0x83bd96u && cpu->S == 0x1ff6u) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x83bd6bu, 0x83bd96u))
            return true;
        uint32_t target;
        unsigned frame_size = 2u;
        switch (*pc) {
        case 0x83bd74u: target = 0x83bdfcu; break;
        case 0x83bd82u: target = 0x83c01cu; break;
        case 0x83bd8fu: target = 0x83d350u; frame_size = 3u; break;
        default:
            return ResumeDirectPlayerMovementTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        }
        const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && target == 0x83bdfcu &&
            *pc == 0x83c0efu && cpu->S == 0x1ff2u &&
            cpu->ram[0x1ff3u] == 0x03u && cpu->ram[0x1ff4u] == 0xbeu) {
            Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
            if (ResumeDirectPlayerMovementCellExit(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x83bd77u && cpu->S == 0x1ff6u)
                continue;
        }
        if (child == DIRECT_FIELD_CALL_HANDOFF && target == 0x83c01cu) {
            if (ResumeDirectPlayerSecondaryProbe(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x83bd85u && cpu->S == 0x1ff6u)
                continue;
        }
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    return ResumeDirectPlayerMovementTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectPlayerMovementRegion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc == 0x83fb71u && ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x83bd2fu || cpu->S != 0x1ff6u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x83bd2fu, 0x83bd45u))
        return true;
    if (*pc != 0x83bd44u)
        return false;
    const DirectFieldCallFlow movement = RunDirectFieldCall(cpu, pc, 0x83fb12u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerFacingCellCall);
    if (movement == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (movement != DIRECT_FIELD_CALL_NEXT || *pc != 0x83bd48u)
        return false;
    const DirectFieldCallFlow probe = RunDirectFieldCall(cpu, pc, 0x83fb8bu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (probe == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (probe != DIRECT_FIELD_CALL_NEXT || *pc != 0x83bd4bu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x83bd4bu, 0x83bd5bu))
        return true;
    if (*pc != 0x83bd5au)
        return false;
    const DirectFieldCallFlow action = RunDirectFieldCall(cpu, pc, 0x83d350u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (action == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (action != DIRECT_FIELD_CALL_NEXT || *pc != 0x83bd5eu)
        return false;
    const DirectFieldCallFlow vehicle = RunDirectFieldCall(cpu, pc, 0x8eb63bu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (vehicle == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (vehicle == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeDirectPlayerItemRegion(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x83bd62u)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x83bd62u, 0x83bd68u))
        return true;
    if (*pc != 0x83bd67u)
        return false;
    const DirectFieldCallFlow terrain = RunDirectFieldCall(cpu, pc, 0x8ebbafu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (terrain == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (terrain != DIRECT_FIELD_CALL_NEXT)
        return false;
    return ResumeDirectPlayerMovementRegionTail(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectPlayerMovementProbe(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    const DirectFieldCallFlow cell = RunDirectFieldCall(cpu, pc, 0x83fb71u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerCellProbeCall);
    if (cell == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return ResumeDirectPlayerMovementRegion(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE) && defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
static bool ResumeDirectNestedFacingField(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    if (!cpu->ram || cpu->S != 0x1ff2u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff7u] != 0x7au || cpu->ram[0x1ff8u] != 0xbcu ||
        cpu->ram[0x1ff9u] != 0x1fu || cpu->ram[0x1ffau] != 0xbcu ||
        cpu->ram[0x1ffbu] != 0xbbu || cpu->ram[0x1ffcu] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838080u)
        return false;
    const uint16_t inner = cpu->ram[0x1ff3u] | (uint16_t)cpu->ram[0x1ff4u] << 8;
    const uint16_t outer = cpu->ram[0x1ff5u] | (uint16_t)cpu->ram[0x1ff6u] << 8;
    if ((inner != 0xc410u || outer != 0xbf01u) && (inner != 0xc3f9u || outer != 0xbf06u))
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const uint64_t before = cpu->master_cycles;
        if (site == 0x83c0efu) {
            Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
        } else if (site == 0x83bf3du || site == 0x83bf13u || site == 0x83c3f6u ||
                   site == 0x83c40du || site == 0x83c43fu || site == 0x83c441u ||
                   site == 0x83c2fdu || site == 0x83c32cu || site == 0x83c33cu) {
            if (interp_owner_crossed(cpu->S + 2u))
                return false;
            const MapTailStep tail = {site, 0u, 0x60u, 1u, 6u};
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u))
                return true;
        } else if (site == 0x83ab4fu) {
            if (cpu->S != 0x1fecu ||
                Lufia2DecompStackLongReturn(cpu->ram + 0x1fedu) != 0x83c333u ||
                !ResumeDirectActorRecord(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x1fefu, 0x83c334u))
                return false;
        } else if (site == 0x83fb71u) {
            if (ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
        } else if (site == 0x83bc7bu && cpu->S == 0x1ff8u) {
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x83bc7bu, 0x83bcbbu))
                return true;
            return ResumeDirectPlayerMovementCaller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        } else {
            uint32_t target;
            uint8_t frame_size = 2u;
            switch (site) {
            case 0x83bf04u: target = 0x83c3dcu; break;
            case 0x83bf09u: target = 0x83c375u; break;
            case 0x83bf0fu: target = 0x83c24fu; break;
            case 0x83bf33u: case 0x83c3e3u: case 0x83c417u: target = 0x83c0efu; break;
            case 0x83bf39u: target = 0x83fb12u; frame_size = 3u; break;
            case 0x83c3e6u: case 0x83c3eeu: case 0x83c411u: case 0x83c41au: target = 0x83f988u; break;
            case 0x83c3ebu: case 0x83c3f7u: case 0x83c40eu: target = 0x83bf33u; break;
            case 0x83c407u: target = 0x83fb51u; frame_size = 3u; break;
            case 0x83c252u: case 0x83c420u: target = 0x83fb71u; frame_size = 3u; break;
            case 0x83c270u: target = 0x83c692u; break;
            case 0x83c29du: target = 0x83c311u; break;
            case 0x83c2fau: target = 0x83c7c7u; break;
            case 0x83c312u: target = 0x83c32du; break;
            case 0x83c318u: target = 0x83d3a1u; frame_size = 3u; break;
            case 0x83c31du: target = 0x83df87u; frame_size = 3u; break;
            case 0x83c330u: target = 0x83ab4fu; frame_size = 3u; break;
            default:
                if ((site >= 0x83bf02u && site <= 0x83bf13u) ||
                    (site >= 0x83bf33u && site <= 0x83bf3du)) {
                    const uint32_t start = site < 0x83bf33u ? 0x83bf02u : 0x83bf33u;
                    const uint32_t end = site < 0x83bf33u ? 0x83bf14u : 0x83bf3eu;
                    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, start, end))
                        return true;
                } else if (site >= 0x83c3dcu && site < 0x83c442u) {
                    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, 0x83c3dcu, 0x83c442u))
                        return true;
                } else if (site >= 0x83c252u && site <= 0x83c2fdu) {
                    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, 0x83c252u, 0x83c2feu))
                        return true;
                } else if (site >= 0x83c311u && site <= 0x83c33cu) {
                    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, 0x83c311u, 0x83c33du))
                        return true;
                } else {
                    return false;
                }
                if (*pc == site)
                    return false;
                continue;
            }
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (child == DIRECT_FIELD_CALL_DECLINED)
                return false;
        }
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->master_cycles == before)
            return false;
    }
}
#endif

static int RunDirectStatusItemNearReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, false, true, true);
}

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
static bool ResumeDirectPlayerCellFollowup(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x83bcf2u, 0x83f988u, 2u}, {0x83bcf9u, 0x83fb12u, 3u},
        {0x83bcfdu, 0x83f988u, 2u}, {0x83bd07u, 0x83fb71u, 3u},
        {0x83bd1bu, 0x83d87du, 2u}, {0x83bd28u, 0x83c0efu, 2u},
        {0x83bd2bu, 0x83fb71u, 3u}, {0x83bd9cu, 0x83fc69u, 2u},
        {0x83bd9fu, 0x83c0efu, 2u}, {0x83bda2u, 0x83fb71u, 3u},
    };
    if (!cpu->ram || *pc != 0x83bcf2u || cpu->S != 0x1ff6u ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff7u] != 0xbau || cpu->ram[0x1ff8u] != 0xbcu)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        if (cpu->S != 0x1ff6u || cpu->PB != 0x83u || cpu->DB != 0x83u)
            return false;
        if (site == 0x83bd2fu)
            return ResumeDirectPlayerMovementRegion(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (site == 0x83bda6u)
            return RunDirectPlayerCellDirection(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (site >= 0x83bdb6u && site <= 0x83bdc7u)
            return ResumeDirectPlayerMovementCommit(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (site >= 0x83bdcau && site <= 0x83bdfbu)
            return ResumeDirectPlayerMovementTail(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        unsigned index = 0u;
        while (index < sizeof calls / sizeof calls[0] && calls[index].site != site)
            ++index;
        if (index < sizeof calls / sizeof calls[0]) {
            const uint32_t target = calls[index].target;
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, target,
                calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch,
                result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
            if (child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            if (*pc == 0x83fb71u && target == 0x83fb71u) {
                if (ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            } else if (*pc == 0x83c0efu && target == 0x83c0efu) {
                Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
            }
            if (*pc == site + calls[index].frame_size + 1u)
                continue;
            return false;
        }
        const uint64_t before = cpu->master_cycles;
        if (site > 0x83bcf2u && site < 0x83bd2bu) {
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x83bcf2u, 0x83bd2bu))
                return true;
        } else if (site >= 0x83bd96u && site < 0x83bdb6u) {
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x83bd96u, 0x83bdb6u))
                return true;
        }
        if (cpu->master_cycles == before)
            return false;
    }
}
#endif

static bool ResumeDirectFieldStatusRequest(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool setup = *pc == 0x838103u;
    const bool hp = *pc == 0x838113u;
    const bool mp = *pc == 0x83811du;
    if ((!setup && !hp && !mp) || cpu->S != 0x1ffdu || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag != setup || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ffeu] != 0x91u || cpu->ram[0x1fffu] != 0x80u)
        return false;
    if (setup && RunDirectMapGraphicsInstructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x838103u, 0x83812du))
        return true;
    while ((*pc == 0x838113u || *pc == 0x83811du) && !cpu->x_flag && cpu->S == 0x1ffdu) {
        const uint32_t return_site = *pc + 3u;
        const uint32_t target = *pc == 0x838113u ? 0x83812eu : 0x838160u;
        const DirectFieldCallFlow recovery = RunDirectFieldCall(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (recovery == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (recovery != DIRECT_FIELD_CALL_NEXT || *pc != return_site ||
            cpu->S != 0x1ffdu || cpu->DB != 0x83u)
            return false;
        cpu->PB = 0x83u;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, return_site, 0x83812du))
            return true;
    }
    if (*pc != 0x83812du || cpu->S != 0x1ffdu || !cpu->m_flag || !cpu->x_flag ||
        interp_owner_crossed(cpu->S + 2u) || !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectStatusItemNearReturn);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectStatusItemRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    /* The paired return can leave the child's program bank cached. */
    const uint32_t site = 0x0083812bu;
    if (*pc != site || (cpu->PB != 0x83u && cpu->PB != 0x84u) ||
        cpu->DB != 0x83u || !cpu->ram ||
        !cpu->m_flag || cpu->S > 0x1ffdu ||
        cpu->ram[cpu->S + 1u] != 0x91u || cpu->ram[cpu->S + 2u] != 0x80u ||
        !DirectFieldBoundaryReady(cpu, site, 2u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xe2u, 2u, &offset);
    if (!cart || cart->rom[offset + 1u] != 0x10u)
        return false;
    RunDirectFieldBoundary(cpu, &registers, site, 0xe2u, 3u, steps, write_epoch, dynamic_epoch,
        Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83812du || interp_owner_crossed(cpu->S + 2u) ||
        !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, *pc);
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x60u, 6u, steps, write_epoch, dynamic_epoch,
        RunDirectStatusItemNearReturn);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return *pc == 0x838092u &&
        ResumeDirectFieldFrameTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static int RunDirectStatusItemCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x84836au, true, true, false);
}

static bool RunDirectFieldFadeDecision(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    if (cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag || cpu->D ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x0581u))
        return false;
    const uint8_t signature[] = {0xadu, 0x81u, 5u, 0xd0u, 0xf5u};
    static const uint8_t lengths[] = {3u, 2u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;

    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        const unsigned clocks = index == 0u ? 4u : 2u + !cpu->_flag_Z;
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, signature[position], clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool ResumeDirectFieldColourFade(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83aeb5u || !cpu->ram || stack != 0x1ff6u ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || !cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x09a9u] != 1u ||
        cpu->ram[stack + 1u] != 0xdfu || cpu->ram[stack + 2u] != 0xafu ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != 0x8eb032u)
        return false;

    while (*pc >= 0x83aeb5u && *pc <= 0x83afccu) {
        const uint32_t site = *pc;
        if (cpu->PB != 0x83u || cpu->S < stack - 12u || cpu->S > stack ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x22u || opcode == 0x40u || opcode == 0x6bu || opcode == 0xfcu)
            return false;
        if (opcode == 0x20u) {
            const uint16_t child = site == 0x83aee4u ? 0xaeedu : site == 0x83aee7u ? 0xaf54u : 0u;
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, 3u, &offset);
            if (!child || cpu->S != stack - 2u || !cart ||
                cart->rom[offset + 1u] != (uint8_t)child || cart->rom[offset + 2u] != child >> 8)
                return false;
        }
        if (opcode == 0x60u) {
            const uint16_t target = site == 0x83aeecu ? 0xafdfu :
                site == 0x83af53u ? 0xaee6u : site == 0x83afccu ? 0xaee9u : 0u;
            const unsigned frame = site == 0x83aeecu ? 0u : 4u;
            if (!target || cpu->S != stack - frame || interp_owner_crossed(cpu->S + 2u) ||
                cpu->ram[cpu->S + 1u] != (uint8_t)target || cpu->ram[cpu->S + 2u] != target >> 8)
                return false;
        }
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }

    return *pc == 0x83afe0u && cpu->S == stack + 2u &&
        RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool ResumeDirectBootstrapFadeTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x80a364u || cpu->S != 0x1ff8u || cpu->PB != 0x80u ||
        cpu->DB != 0x80u || !cpu->m_flag || cpu->x_flag)
        return false;
    const DirectFieldCallFlow text = RunDirectFieldCall(cpu, pc, 0x80a368u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (text == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (text != DIRECT_FIELD_CALL_NEXT || *pc != 0x80a367u || cpu->S != 0x1ff8u ||
        interp_owner_crossed(0x1ffau) || !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x80a348u || cpu->S != 0x1ffau || !cpu->m_flag ||
        interp_owner_crossed(0x1fffu))
        return false;
    static const MapTailStep tail[] = {
        {0x80a348u, 0x0001u, 0xa9u, 2u, 2u},
        {0x80a34au, 0x0622u, 0x1cu, 3u, 6u},
        {0x80a34du, 0xfa60u, 0x82u, 3u, 4u},
        {0x809db0u, 0x0000u, 0x28u, 1u, 4u},
        {0x809db1u, 0x0000u, 0xabu, 1u, 4u},
        {0x809db2u, 0x0000u, 0x6bu, 1u, 6u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            tail, sizeof tail / sizeof tail[0]))
        return true;
    return *pc == 0x838077u && cpu->S == 0x1fffu &&
        Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
static bool ResumeDirectFieldRegionTail(CpuState *, uint32_t *, long *,
    long, uint64_t *, uint64_t *, int *);
#endif

static bool ResumeDirectFieldMenuRefresh(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8eb04fu || cpu->S != 0x1ffcu || cpu->DB != 0x83u ||
        cpu->PB != 0x8eu || !cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x8380c9u)
        return false;
    while (!FinishDirectWait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        const bool menu = site >= 0x8eb04fu && site <= 0x8eb09bu;
        const bool actor = (site >= 0x83b82fu && site <= 0x83b850u) ||
            (site >= 0x80b404u && site <= 0x80b46au) ||
            (site >= 0x8482d5u && site <= 0x8482e6u);
        const bool occupancy = (site >= 0x83fa12u && site <= 0x83fa3eu) ||
            (site >= 0x83f9b6u && site <= 0x83f9cfu);
        if ((!menu && !actor && !occupancy) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (site != 0x83f9cfu || interp_owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && interp_owner_crossed(cpu->S + 3u)))
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            switch (site) {
            case 0x8eb07cu: case 0x8eb097u: case 0x83b847u:
            case 0x80b417u: case 0x80b41cu: case 0x83fa1bu:
                break;
            default:
                return false;
            }
        }
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
    }
    return true;
}

static bool ResumeDirectFieldFadeEpilogue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83afe8u || !cpu->ram || cpu->PB != 0x83u ||
        !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        interp_owner_crossed(0x1fffu))
        return false;
    const bool menu = stack == 0x1ff8u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau) == 0x8eb032u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) == 0x8380c9u;
    const bool bootstrap = stack == 0x1ff4u && cpu->DB == 0x80u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u) == 0x80a363u &&
        cpu->ram[0x1ff9u] == 0x47u && cpu->ram[0x1ffau] == 0xa3u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) == 0x838076u;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    const bool nested = stack == 0x1ff6u && cpu->DB == 0x83u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff8u) == 0x83839eu &&
        cpu->ram[0x1ffbu] == 0x9du && cpu->ram[0x1ffcu] == 0x82u &&
        cpu->ram[0x1ffeu] == 0x8eu && cpu->ram[0x1fffu] == 0x80u;
#else
    const bool nested = false;
#endif
    if (!menu && !bootstrap && !nested && (stack != 0x1ffbu ||
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x83b4ffu))
        return false;

    static const struct { uint32_t site; uint16_t stack; uint8_t opcode, length; } tail[] = {
        {0x83afe8u, 0x1ffbu, 0x28u, 1u},
        {0x83afe9u, 0x1ffcu, 0x6bu, 1u},
        {0x83b500u, 0x1fffu, 0x4cu, 3u},
        {0x838000u, 0x1fffu, 0xe2u, 2u},
        {0x838002u, 0x1fffu, 0x4bu, 1u},
        {0x838003u, 0x1ffeu, 0xabu, 1u},
    };
    const unsigned count = (menu || bootstrap || nested) ? 2u : sizeof tail / sizeof tail[0];
    for (unsigned index = 0u; index < count; ++index) {
        const uint32_t site = tail[index].site;
        const uint8_t opcode = tail[index].opcode;
        const unsigned length = tail[index].length;
        const uint16_t expected_stack = (menu || bootstrap || nested) ? stack + index : tail[index].stack;
        if (*pc != site || cpu->S != expected_stack || cpu->PB != 0x83u ||
            !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) && \
    defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    if (nested) {
        if (*pc != 0x83839fu || cpu->S != 0x1ffau ||
            interp_owner_crossed(0x1ffcu) || !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, *pc);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
            return false;
        RunDirectAccountedSpan(cpu, &registers, pc, 0x60u, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        return *pc == 0x83829eu &&
            ResumeDirectFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
#endif
    if (bootstrap)
        return ResumeDirectBootstrapFadeTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (menu) {
        if (*pc != 0x8eb033u || cpu->S != 0x1ffcu)
            return false;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x8eb033u, 0x8eb04eu))
            return true;
        if (*pc == 0x8eb04fu) {
            if (ResumeDirectFieldMenuRefresh(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
        } else {
            if (*pc != 0x8eb04eu || cpu->PB != 0x8eu || cpu->S != 0x1ffcu ||
                !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, *pc);
            unsigned offset;
            if (BoundarySkipsInstruction(&registers) ||
                !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset))
                return false;
            RunDirectAccountedSpan(cpu, &registers, pc, 0x6bu, steps, cap,
                write_epoch, dynamic_epoch, NULL);
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
        }
        if (*pc != 0x8380cau || cpu->S != 0x1fffu)
            return false;
        static const MapTailStep branch = {0x8380cau, 0xff37u, 0x82u, 3u, 4u};
        if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &branch, 1u))
            return true;
    }
    return *pc == 0x838004u && cpu->S == 0x1fffu &&
        RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool ResumeDirectFieldMapFadeOut(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83b005u || !cpu->ram || cpu->S != 0x1ffbu || cpu->PB != 0x83u ||
        cpu->DB != 0x83u || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        (cpu->ram[0x1ffcu] & 0x38u) != 0x30u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838052u ||
        interp_owner_crossed(0x1fffu))
        return false;

    static const MapTailStep tail[] = {
        {0x83b005u, 0u, 0x28u, 1u, 4u}, {0x83b006u, 0u, 0x6bu, 1u, 6u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            tail, sizeof tail / sizeof tail[0]))
        return true;
    if (*pc != 0x838053u || cpu->S != 0x1fffu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x838053u, 0x838062u))
        return true;
    if (*pc != 0x83b18eu)
        return false;
    if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x83b18eu, 0x83b1a4u))
        return true;
    return *pc == 0x83b1a4u && cpu->S == 0x1fffu &&
        RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static int RunDirectFieldFadeFrameCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83aeb5u, false, true, true);
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
static int RunDirectFieldEventStart(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site == 0x83b722u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x83b727u, true);
    return Lufia2DecompRunReturn(registers, site, opcode, false, registers->mf, registers->xf);
}

static bool ResumeDirectFieldEventStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83b722u || cpu->S != 0x1ff9u ||
        cpu->ram[0x1ffau] != 0x7cu || cpu->ram[0x1ffbu] != 0x82u)
        return false;
    const DirectFieldCallFlow event = RunDirectFieldCall(cpu, pc, 0x83b727u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectFieldEventStart);
    if (event == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (event != DIRECT_FIELD_CALL_NEXT || *pc != 0x83b726u || cpu->S != 0x1ff9u ||
        interp_owner_crossed(cpu->S + 2u) || !DirectFieldBoundaryReady(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, *pc);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, *pc, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectFieldEventStart);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectFieldRegionTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || cpu->PB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ffeu] != 0x8eu || cpu->ram[0x1fffu] != 0x80u)
        return false;
    const bool recovery_return = *pc == 0x83828cu || *pc == 0x838295u;
    if (*pc == 0x838281u || *pc == 0x838285u || *pc == 0x83829bu ||
        *pc == 0x83829eu || recovery_return) {
        if (cpu->S != 0x1ffcu || cpu->DB != 0x83u)
            return false;
    } else if (!Lufia2DecompFieldRegionEntry(*pc) || *pc > 0x83827du ||
        cpu->S != 0x1ffbu || cpu->DB != 0x7eu || cpu->ram[0x1ffcu] != 0x83u) {
        return false;
    }
    for (unsigned boundary = 0u; boundary < 8u && Lufia2DecompFieldRegionEntry(*pc); ++boundary) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t selector = *pc;
        const bool at_selector = selector == 0x83826bu || selector == 0x838285u;
        /* The frame scheduler gives the selector hook the first chance to run. */
        if (at_selector && RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompFieldRegionHookOwned))
            continue;
        const FieldRegionOwnerFlow owner = RunNativeFieldRegionOwner(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, false, false, result);
        if (owner == FIELD_REGION_OWNER_FINISHED)
            return true;
        if (owner == FIELD_REGION_OWNER_CONTINUE) {
            if (*pc == 0x83b722u &&
                ResumeDirectFieldEventStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            continue;
        }
        if (*pc != selector)
            break;
        if (at_selector) {
            const uint32_t end = selector == 0x83826bu ? 0x83827au : 0x83829eu;
            if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, selector, end))
                return true;
            if (*pc != selector)
                continue;
            return false;
        }
        if (*pc == 0x83827du) {
            static const MapTailStep bank = {0x83827du, 0u, 0xabu, 1u, 4u};
            if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &bank, 1u))
                return true;
            if (*pc == 0x83827eu)
                continue;
            return false;
        }
        uint32_t target;
        uint8_t frame_size = 2u;
        switch (*pc) {
        case 0x838265u: target = 0x83b66eu; break;
        case 0x838268u: target = 0x83b747u; break;
        case 0x83827au: target = 0x83b711u; break;
        case 0x83827eu: target = 0x83c0efu; break;
        case 0x838281u: target = 0x83fb71u; frame_size = 3u; break;
        case 0x83829bu: target = 0x838386u; break;
        default: return false;
        }
        const DirectFieldCallFlow cell = RunDirectFieldCall(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (cell == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cell == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83b722u) {
            if (ResumeDirectFieldEventStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x83827du)
                continue;
        }
        if (cell != DIRECT_FIELD_CALL_NEXT)
            break;
    }
    if (*pc == 0x83828cu || *pc == 0x838295u) {
        const uint32_t branch = *pc;
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, branch, branch + 2u))
            return true;
    }
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
    if (cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->S == 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0xffu && cpu->ram[0x1ff6u] == 0xafu &&
        cpu->ram[0x1ff8u] == 0x89u && cpu->ram[0x1ff9u] == 0x83u) {
        while (*pc == 0x83900eu || *pc == 0x839010u) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
                break;
        }
    }
#endif
    if (*pc != 0x83829eu || cpu->S != 0x1ffcu ||
        !RunDirectFieldTriggerExitStep(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83829fu || cpu->S != 0x1ffdu ||
        !RunDirectFieldTriggerExitStep(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return *pc == 0x83808fu &&
        ResumeDirectFieldFrameTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool RunDirectFieldRegionScriptCall(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    if (*pc == 0x838268u || *pc == 0x83826bu || *pc == 0x83827du || *pc == 0x83829eu)
        return ResumeDirectFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
    const uint32_t call = 0x0083827au;
    if (*pc != call || cpu->PB != 0x83u || cpu->DB != 0x7eu || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || !cpu->ram || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
        cpu->ram[cpu->S + 1u] != 0x83u)
        return false;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
    const FieldRegionOwnerFlow owner = RunNativeFieldRegionOwner(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, false, false, result);
    if (owner != FIELD_REGION_OWNER_DECLINED) {
        if (owner == FIELD_REGION_OWNER_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
        return ResumeDirectFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
        return false;
#endif
    }
#endif
    const DirectFieldCallFlow selected = RunDirectFieldCall(cpu, pc, 0x83b711u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (selected == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    if (selected == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83b722u) {
        if (ResumeDirectFieldEventStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        return *pc == 0x83827du &&
            ResumeDirectFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    return selected == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
}
#endif

static int RunDirectFieldIdleReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, false, true, true);
}

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
static bool RunDirectFieldContactBranch(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x008381dbu;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        !DirectFieldBoundaryReady(cpu, entry, 2u, *steps, cap))
        return false;
    static const uint8_t signature[] = {0xc2u, 0x10u, 0xd0u, 0x1bu};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    RunDirectFieldBoundary(cpu, &registers, entry, signature[0], 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t branch = 0x008381ddu;
    if (*pc != branch || !DirectFieldBoundaryReady(cpu, branch, 2u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, branch);
    RunDirectFieldBoundary(cpu, &registers, branch, signature[2], 2u + !cpu->_flag_Z,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectFieldPendingBranch(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x008381fau;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {
        0xadu, 0x22u, 0x06u, 0x89u, 0x40u, 0xf0u, 0x3au,
        0x89u, 0x80u, 0xd0u, 0x36u,
    };
    static const struct { uint8_t offset, length, cycles; } timing[] = {
        {0u, 3u, 4u}, {3u, 2u, 2u}, {5u, 2u, 2u}, {7u, 2u, 2u}, {9u, 2u, 2u}
    };
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    for (unsigned index = 0u; index < sizeof timing / sizeof timing[0]; ++index) {
        const unsigned position = timing[index].offset;
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, timing[index].length, *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        registers = DirectFieldRegisters(cpu, site);
        const bool taken = (opcode == 0xf0u && cpu->_flag_Z) || (opcode == 0xd0u && !cpu->_flag_Z);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, timing[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
static bool ResumeDirectFieldContact(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc == 0x8381dbu) {
        if (!RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompFieldTriggerFrontHookOwned) &&
            RunDirectFieldContactBranch(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    } else if (*pc != 0x8381dfu) {
        return false;
    }
    if (*pc == 0x8381dfu && cpu->ram && cpu->S == 0x1ffcu &&
        cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->x_flag &&
        !cpu->D && !cpu->_flag_D && cpu->ram[0x1ffeu] == 0x8eu &&
        cpu->ram[0x1fffu] == 0x80u) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x8381dfu, 0x8381f6u))
            return true;
        if (*pc == 0x8381f6u && cpu->S == 0x1ffbu && cpu->DB == 0x7eu) {
            const DirectFieldCallFlow contact = RunDirectFieldContactTail(cpu, pc, steps,
                cap, write_epoch, dynamic_epoch, 0x1ffdu, 0x808eu, result);
            if (contact == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
                cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D)
                return ResumeDirectFieldFrameTail(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
        }
    }
    const uint32_t pending_event = 0x008381fau;
    if (*pc == pending_event && !RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned) &&
        RunDirectFieldPendingBranch(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x838205u && cpu->ram && cpu->S == 0x1ffcu &&
        cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->x_flag &&
        !cpu->D && !cpu->_flag_D && cpu->ram[0x1ffeu] == 0x8eu &&
        cpu->ram[0x1fffu] == 0x80u) {
        if (RunDirectMapGraphicsInstructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x838205u, 0x83822au))
            return true;
        if (*pc == 0x83822au || *pc == 0x83823bu) {
            const DirectFieldCallFlow contact = RunDirectFieldContactTail(cpu, pc, steps,
                cap, write_epoch, dynamic_epoch, 0x1ffdu, 0x808eu, result);
            if (contact == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
                cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D)
                return ResumeDirectFieldFrameTail(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
        }
    }
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    if ((*pc == 0x838265u || *pc == 0x838268u) &&
        ResumeDirectFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
    const uint32_t region = 0x0083823bu;
    if (*pc == region && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        cpu->S >= 0x1f1fu && cpu->S <= 0x1ffcu &&
        cpu->ram[cpu->S + 2u] == 0x8eu && cpu->ram[cpu->S + 3u] == 0x80u) {
        if (ResumeDirectFieldRegionTrigger(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
            cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D)
            return ResumeDirectFieldFrameTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
#endif
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}
#endif

static bool RunDirectFieldIdleBody(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x008380cdu;
    const uint32_t stop = 0x00838102u;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->emulation ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f20u || cpu->S > 0x1ffdu || cpu->ram[cpu->S + 1u] != 0xdau ||
        cpu->ram[cpu->S + 2u] != 0x81u)
        return false;

    static const uint8_t signature[] = {
        0xadu, 0xa8u, 0x09u, 0x89u, 0x08u, 0xd0u, 0x2eu,
        0xadu, 0x22u, 0x06u, 0x89u, 0x88u, 0xd0u, 0x27u,
        0xadu, 0xb7u, 0x05u, 0x89u, 0x07u, 0xd0u, 0x20u,
        0xadu, 0xb5u, 0x05u, 0x89u, 0xa2u, 0xd0u, 0x19u,
        0xadu, 0xaau, 0x17u, 0xd0u, 0x14u,
        0xadu, 0x9bu, 0x09u, 0x89u, 0x80u, 0xd0u, 0x0du,
        0xa2u, 0u, 0xbfu, 0x57u, 0xd0u, 0x7fu, 0x30u, 0x05u,
        0xe8u, 0xe0u, 0x08u, 0xd0u, 0xf5u,
    };
    static const uint8_t lengths[sizeof signature] = {
        [0x00] = 3u, [0x03] = 2u, [0x05] = 2u,
        [0x07] = 3u, [0x0a] = 2u, [0x0c] = 2u,
        [0x0e] = 3u, [0x11] = 2u, [0x13] = 2u,
        [0x15] = 3u, [0x18] = 2u, [0x1a] = 2u,
        [0x1c] = 3u, [0x1f] = 2u, [0x21] = 3u,
        [0x24] = 2u, [0x26] = 2u, [0x28] = 2u,
        [0x2a] = 4u, [0x2e] = 2u, [0x30] = 1u,
        [0x31] = 2u, [0x33] = 2u,
    };
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;

    for (unsigned index = 0u; index < 58u && *pc != stop; ++index) {
        const uint32_t site = *pc;
        if (site < entry || site >= stop)
            return false;
        const unsigned position = site - entry;
        const unsigned length = lengths[position];
        if (!length || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        const bool taken = (opcode == 0xd0u && !cpu->_flag_Z) || (opcode == 0x30u && cpu->_flag_N);
        const unsigned cycles = opcode == 0xadu ? 4u : opcode == 0xbfu ? 5u : 2u + taken;
        registers = DirectFieldRegisters(cpu, site);
        RunDirectFieldBoundary(cpu, &registers, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != stop || interp_owner_crossed(cpu->S + 2u) ||
        !DirectFieldBoundaryReady(cpu, stop, 1u, *steps, cap))
        return false;
    registers = DirectFieldRegisters(cpu, stop);
    if (!Lufia2DecompPlainRomOpcode(&registers, stop, 0x60u, 1u, &offset))
        return false;
    RunDirectFieldBoundary(cpu, &registers, stop, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectFieldIdleReturn);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
    return ResumeDirectFieldContact(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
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
    static const MapTailStep counter[] = {
        {0x8ec2aeu, 0x42u, 0xa5u, 2u, 3u},
        {0x8ec2b0u, 0xc8u, 0xc9u, 2u, 2u},
    };
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            counter, sizeof counter / sizeof counter[0]))
        return true;
    if (*pc != 0x8ec2b2u)
        return false;
    const MapTailStep repeat = {0x8ec2b2u, 0xf6u, 0x90u, 2u, 2u + !cpu->_flag_C};
    if (RunDirectMapTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &repeat, 1u))
        return true;
    if (*pc != 0x8ec2aau)
        return false;
    const DirectFieldCallFlow recovery = RunDirectFieldCall(cpu, pc, 0x838192u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (recovery == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    return recovery == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeDirectMapRecoveryWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            0x1feau, 0x8ec2adu, result);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
static bool ResumeDirectFieldTextExpiry(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    if (!cpu->ram || cpu->S != 0x1ffau || cpu->PB != 0x80u || cpu->DB != 0x87u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838076u)
        return false;

    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x809d2eu, 0x80c1fdu, 2u}, {0x809d32u, 0x80c0b7u, 2u},
        {0x809dacu, 0x80ef2fu, 3u},
        {0x80a27cu, 0x80c0b7u, 2u}, {0x80a27fu, 0x80c0b7u, 2u},
        {0x80a288u, 0x80c0b7u, 2u}, {0x80a28bu, 0x80be1eu, 2u},
        {0x80a293u, 0x80c0b7u, 2u}, {0x80a296u, 0x80c0b7u, 2u},
        {0x80a077u, 0x80c0b7u, 2u}, {0x80a0afu, 0x80c0b7u, 2u},
        {0x80a0b2u, 0x80be1eu, 2u}, {0x80a0c1u, 0x80c0b7u, 2u},
        {0x80a0c4u, 0x80be1eu, 2u}, {0x80a3c6u, 0x80c0d0u, 2u},
        {0x80a3d7u, 0x80c102u, 2u}, {0x809d43u, 0x80c652u, 2u},
        {0x809d46u, 0x80c23du, 2u},
        {0x80a834u, 0x80c195u, 3u}, {0x80a838u, 0x80c0b7u, 2u},
        {0x80a83du, 0x80c0b7u, 2u}, {0x80a842u, 0x80bf6fu, 3u},
        {0x80bfe0u, 0x80bfaau, 3u}, {0x80a880u, 0x80bf6fu, 3u},
        {0x80a898u, 0x83fa12u, 3u}, {0x80b887u, 0x80c0b7u, 2u},
        {0x80b892u, 0x80969fu, 3u}, {0x80b896u, 0x848311u, 3u},
        {0x80a946u, 0x83d350u, 3u}, {0x80a986u, 0x80c0b7u, 2u},
        {0x80a989u, 0x80bf6fu, 3u}, {0x80a98du, 0x80c0b7u, 2u},
        {0x80afe7u, 0x80c0b7u, 2u}, {0x80afeau, 0x80bf6fu, 3u},
    };
    for (;;) {
        const uint32_t site = *pc;
        if ((site == 0x809d00u || site == 0x809d35u) &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTextStepHookOwned)) {
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        const bool prefix = site >= 0x809d00u && site < 0x809db0u;
        const bool glyph_check = site >= 0x80b5e6u && site <= 0x80b62au;
        const bool page_copy = site >= 0x80c11cu && site <= 0x80c12du;
        const bool refresh_page = (site >= 0x80a277u && site <= 0x80a299u) ||
            (site >= 0x80a074u && site < 0x80a126u) ||
            (site >= 0x80a3c6u && site <= 0x80a3dcu);
        const bool command = (site >= 0x80a80fu && site <= 0x80a8f2u) ||
            (site >= 0x80b887u && site <= 0x80b89cu);
        const bool position_actor = (site >= 0x80a936u && site <= 0x80a950u);
        const bool position_arguments = site >= 0x80a986u && site <= 0x80a99cu;
        if (position_arguments && (cpu->S != 0x1ff8u ||
                cpu->ram[0x1ff9u] != 0x38u || cpu->ram[0x1ffau] != 0xa9u))
            break;
        const bool request_actor = site >= 0x80afe7u && site <= 0x80b002u;
        const bool number = site >= 0x80bfd9u && site <= 0x80bfe6u;
        const bool scroll = site >= 0x80c0ecu && site <= 0x80c101u;
        const bool restore = site >= 0x809db0u && site <= 0x809db2u;
        if ((!prefix && !refresh_page && !glyph_check && !page_copy && !command && !position_actor &&
            !position_arguments && !request_actor && !number && !scroll && !restore) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            break;
        if (glyph_check || page_copy) {
            const bool saved_status = page_copy && site > 0x80c11cu && site < 0x80c12du;
            if (cpu->S + saved_status != 0x1ff8u ||
                (cpu->ram[0x1ff9u] | (uint16_t)cpu->ram[0x1ffau] << 8) !=
                    (glyph_check ? 0x9d97u : 0x9da8u))
                break;
        }
        if (number || scroll) {
            if (cpu->S != 0x1ff8u)
                break;
            const uint16_t caller = cpu->ram[0x1ff9u] | (uint16_t)cpu->ram[0x1ffau] << 8;
            if ((number && caller != 0xa864u) ||
                (scroll && caller != 0xa822u && caller != 0xa8eeu && caller != 0xa8f1u && caller != 0xb001u))
                break;
        }
        if (restore && cpu->S != 0x1ffau + (site - 0x809db0u))
            break;

        unsigned index = 0u;
        for (; index < sizeof calls / sizeof calls[0] && calls[index].site != site; ++index) {}
        if (index < sizeof calls / sizeof calls[0]) {
            const DirectFieldCallFlow child = RunDirectFieldCall(cpu, pc, calls[index].target,
                calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
                Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        if (site == 0x809d3bu) {
            static const DirectFieldTextStep dispatch = {0x809d3bu, 0xca14u, 0x7cu, 3u, 6u};
            if (!RunDirectTextStep(cpu, &dispatch, pc, steps, cap, write_epoch, dynamic_epoch) ||
                (*pc != 0x809d4cu && *pc != 0x80a277u && *pc != 0x80a074u && *pc != 0x80a3c6u &&
                 *pc != 0x809d3eu && *pc != 0x80a80fu && *pc != 0x80b887u && *pc != 0x80afe7u && *pc != 0x80a936u))
                return false;
        } else {
            Interp816 registers = DirectFieldRegisters(cpu, site);
            registers.write_word = bridge_bus_write_word;
            uint8_t opcode;
            if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
                (opcode == 0x20u && site != 0x80a936u && site != 0x809d95u && site != 0x809da6u &&
                    site != 0x80a820u && site != 0x80a862u &&
                    site != 0x80a8ecu && site != 0x80a8efu && site != 0x80afffu) ||
                (opcode == 0x60u && (interp_owner_crossed(cpu->S + 2u) ||
                    (site != 0x80a99cu && site != 0x80bfe6u && site != 0x80c101u && site != 0x80b62au && site != 0x80c12du))) ||
                (opcode == 0x6bu && site != 0x809db2u) ||
                opcode == 0x22u || opcode == 0xfcu || opcode == 0x40u)
                break;
            RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, page_copy ? RunDirectTextSpan : NULL);
        }
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return *pc == 0x838077u && cpu->S == 0x1fffu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectFieldTextCountdown(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = interp_step_cap();
    if (!cpu->ram || cpu->S != 0x1ffau || cpu->PB != 0x80u || cpu->DB != 0x87u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838076u)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const bool subroutine = site >= 0x80c0ecu && site <= 0x80c101u;
        const bool restore = site >= 0x809db0u && site <= 0x809db2u;
        if ((!subroutine && !restore && (site < 0x80b89du || site > 0x80b8aeu)) ||
            (subroutine && (cpu->S != 0x1ff8u ||
                cpu->ram[0x1ff9u] != 0xadu || cpu->ram[0x1ffau] != 0xb8u)) ||
            (restore && cpu->S != 0x1ffau + (site - 0x809db0u)) ||
            !DirectFieldBoundaryReady(cpu, site, 1u, *steps, cap))
            break;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        registers.write_word = bridge_bus_write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            (opcode == 0x20u && site != 0x80b8abu) ||
            (opcode == 0x60u && site != 0x80c101u) ||
            (opcode == 0x6bu && site != 0x809db2u) ||
            opcode == 0x22u || opcode == 0xfcu || opcode == 0x40u)
            break;
        RunDirectAccountedSpan(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }

    return *pc == 0x838077u && cpu->S == 0x1fffu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
static bool IsDirectFieldFadeWaitCaller(const CpuState *cpu) {
    if (!cpu->ram || cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (cpu->DB == 0x83u) {
        if (cpu->S == 0x1ffbu)
            return true;
        if (cpu->S == 0x1ff8u)
            return cpu->ram[0x1ffau] == 0x03u && cpu->ram[0x1ffbu] == 0xb0u &&
                Lufia2DecompStackLongReturn(cpu->ram + 0x1ffcu) == 0x80c98eu;
        return cpu->S == 0x1ff6u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff7u) == 0x838927u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau) == 0x829d83u;
    }
    return cpu->S == 0x1ff6u && cpu->DB == 0x87u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff7u) == 0xa339a4u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau) == 0x833780u;
}
#endif

static bool Lufia2DecompRunDirectFieldContinuation(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    if (*pc == 0x838113u || *pc == 0x83811du) {
        const long cap = interp_step_cap();
        if (ResumeDirectFieldStatusRequest(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x838092u && cpu->S == 0x1fffu) {
            if (RunDirectFieldFrameEnd(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
            if (*pc == 0x838004u)
                return RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
        }
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS) && defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
    if (*pc == 0x838069u && ResumeDirectFieldSceneEntry(cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT) && defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
    if (*pc == 0x80b89du && ResumeDirectFieldTextCountdown(cpu, pc, steps,
            write_epoch, dynamic_epoch, result))
        return true;
    if ((*pc == 0x809d00u || *pc == 0x809d3bu || *pc == 0x80a936u || *pc == 0x80a288u || *pc == 0x80afe7u || (*pc == 0x80a812u && cpu->_flag_N)) &&
        ResumeDirectFieldTextExpiry(cpu, pc, steps,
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
        return ResumeDirectFieldRegionTail(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
#endif
    const uint32_t script_select = 0x0083826bu;
    if (*pc == script_select &&
        RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFieldRegionHookOwned))
        return RunDirectFieldRegionScriptCall(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result);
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
        return RunDirectFieldRegionScriptCall(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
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
                ResumeDirectFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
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
        ResumeDirectFieldColourFade(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x83afe8u &&
        ResumeDirectFieldFadeEpilogue(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x83b005u &&
        ResumeDirectFieldMapFadeOut(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x83affdu && IsDirectFieldFadeWaitCaller(cpu))
        return RunDirectFieldWait(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result);
#endif
    if (*pc == 0x83afe3u || *pc == 0x83b000u) {
        const long cap = interp_step_cap();
        if (RunDirectFieldFadeDecision(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        if (*pc == 0x83b005u &&
            ResumeDirectFieldMapFadeOut(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        if (*pc == 0x83afe8u &&
            ResumeDirectFieldFadeEpilogue(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
#endif
        if ((*pc != 0x83afddu && *pc != 0x83affau) || cpu->PB != 0x83u ||
            !cpu->m_flag || !cpu->x_flag || cpu->D)
            return false;
        const DirectFieldCallFlow frame = RunDirectFieldCall(cpu, pc, 0x83aeb5u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectFieldFadeFrameCall);
        if (frame == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        if (frame == DIRECT_FIELD_CALL_HANDOFF &&
            ResumeDirectFieldColourFade(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (frame == DIRECT_FIELD_CALL_NEXT &&
            (*pc == 0x83afe0u || (*pc == 0x83affdu &&
                (cpu->S == 0x1ffbu || IsDirectFieldFadeWaitCaller(cpu)))))
            return RunDirectFieldWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
        return false;
    }
    if (*pc == 0x838127u && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
        const long cap = interp_step_cap();
        const DirectFieldCallFlow selected = RunDirectFieldCall(cpu, pc, 0x84836au, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectStatusItemCall);
        if (selected == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        return selected == DIRECT_FIELD_CALL_NEXT &&
            ResumeDirectStatusItemRequestReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    if (*pc == 0x83ab4fu)
        Lufia2DecompResumeNestedActorRecord(cpu, pc, steps, write_epoch, dynamic_epoch);
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    if ((*pc == 0x83ddcau || *pc == 0x83dde9u) && ResumeDirectTerrainActor(cpu, pc, steps,
            interp_step_cap(), write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (*pc == 0x83f9d4u && ResumeDirectPlayerTerrainOffset(cpu, pc, steps,
            interp_step_cap(), write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x83bd7cu && cpu->ram && cpu->S == 0x1ff6u &&
        cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->x_flag &&
        !cpu->D && !cpu->_flag_D && cpu->ram[0x1ff7u] == 0xbau &&
        cpu->ram[0x1ff8u] == 0xbcu && cpu->ram[0x1ff9u] == 0x1fu &&
        cpu->ram[0x1ffau] == 0xbcu)
        return ResumeDirectPlayerMovementRegionTail(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x83bcf2u)
        return ResumeDirectPlayerCellFollowup(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc >= 0x83bdb6u && *pc <= 0x83bdc7u)
        return ResumeDirectPlayerMovementCommit(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc >= 0x83bdcau && *pc <= 0x83bdfbu)
        return ResumeDirectPlayerMovementTail(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    if (*pc == 0x83bf3du &&
        ResumeDirectNestedFacingField(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#endif
    if (*pc == 0x83c0efu) {
        Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
        if (*pc == 0x83be04u) {
            const long cap = interp_step_cap();
            if (ResumeDirectPlayerMovementCellExit(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            return *pc == 0x83bd77u && cpu->S == 0x1ff6u &&
                ResumeDirectPlayerMovementRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        }
        if (*pc == 0x83bf36u)
            return RunDirectPlayerFacingCellProbe(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (*pc == 0x83bcf2u)
            return ResumeDirectPlayerCellFollowup(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result);
        if (*pc == 0x83bd2bu && cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->D)
            return ResumeDirectPlayerMovementProbe(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (*pc == 0x83bda2u && cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->D) {
            const long step_cap = interp_step_cap();
            const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x83fb71u, 3u,
                steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectPlayerCellProbeCall);
            if (flow == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                return true;
            if (flow == DIRECT_FIELD_CALL_NEXT && *pc == 0x83bda6u)
                return RunDirectPlayerCellDirection(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result);
            if (flow != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x83fb71u)
                return false;
            const DirectFieldCallFlow offset = RunDirectFieldCall(cpu, pc, 0x83f9d4u, 2u,
                steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectPlayerCellProbeCall);
            if (offset == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                return true;
            if (offset != DIRECT_FIELD_CALL_NEXT)
                return false;
            if (RunDirectPlayerCellTail(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            return RunDirectPlayerCellDirection(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        }
    }
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    if (*pc == 0x83bc20u && ResumeActorSlotEpilogue(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x838081u &&
        Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
#else
    (void)result;
#endif
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_FRONT)
#if defined(LUFIA2_HAVE_DIRECT_FIELD_TEXT)
    if (*pc == 0x838198u && cpu->PB == 0x83u && cpu->m_flag && cpu->x_flag &&
        Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x17acu)) {
        static const DirectFieldTextStep prefix[] = {
            {0x838198u, 0x00ffu, 0xa9u, 2u, 2u},
            {0x83819au, 0x17acu, 0x8du, 3u, 4u},
        };
        const long step_cap = interp_step_cap();
        for (unsigned index = 0u; index < sizeof prefix / sizeof prefix[0]; ++index) {
            if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
                return true;
            if (*pc != prefix[index].site ||
                !RunDirectTextStep(cpu, &prefix[index], pc, steps, step_cap, write_epoch, dynamic_epoch))
                break;
        }
        if (FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc != 0x83819du)
            return false;
        const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, 0x809c72u, 3u,
            steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectTextOpcode);
        if (flow == DIRECT_FIELD_CALL_FINISHED ||
            FinishDirectWait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    const bool field_tick_entry = *pc == 0x809c72u;
    if (field_tick_entry && RunDirectFieldTickEntry(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x838077u && cpu->S == 0x1fffu && cpu->PB == 0x83u && cpu->DB == 0x83u) {
        if (Lufia2DecompRunDirectFieldServices(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
        if ((*pc == 0x838265u || *pc == 0x838268u) &&
            ResumeDirectFieldRegionTail(cpu, pc, steps, interp_step_cap(),
                write_epoch, dynamic_epoch, result))
            return true;
#endif
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
        if (*pc == 0x83c0efu && cpu->S == 0x1ff4u && cpu->ram &&
            cpu->ram[0x1ff5u] == 0x2au && cpu->ram[0x1ff6u] == 0xbdu) {
            Lufia2DecompResumeFieldPlayerProbe(cpu, pc, steps, write_epoch, dynamic_epoch);
            if (*pc == 0x83bd2bu && cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->D)
                return ResumeDirectPlayerMovementProbe(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        }
#endif
        return false;
    }
    if (field_tick_entry && *pc != 0x8381a1u)
        return false;
    if (*pc == 0x8381a1u && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D) {
        const long cap = interp_step_cap();
        const DirectFieldCallFlow animated = RunDirectFieldCall(cpu, pc, 0x838682u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryAnimationCall);
        if (animated == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc == 0x8381a4u && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D) {
        const long cap = interp_step_cap();
        const DirectFieldCallFlow actors = RunDirectFieldCall(cpu, pc, 0x83bb93u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryActorSlotCall);
        if (actors == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
#if defined(LUFIA2_HAVE_DIRECT_ACTOR_SLOT_CALLS)
        if (actors == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83bb93u) {
            if (ResumeDirectRecoveryActorSlotStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
            if (*pc == 0x8ec2aeu)
                return ResumeDirectRewardRecovery(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#endif
        }
#endif
        return false;
    }
#endif
    if (*pc == 0x80cbccu)
        return RunDirectDueEventTimerSlot(cpu, pc, steps, interp_step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x80cbaeu && cpu->PB == 0x80u && cpu->ram &&
        cpu->S >= 0x1f03u && cpu->S <= 0x1ffcu) {
        const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
        if (caller != 0x8381ceu && caller != 0x0083823au)
            return false;
        const long step_cap = interp_step_cap();
        if (ResumeDirectFieldEventTimer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
            cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D)
            return ResumeDirectFieldFrameTail(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME) && defined(LUFIA2_HAVE_DIRECT_FIELD_TRIGGER_RETURN)
        if ((*pc == 0x838265u || *pc == 0x838268u || *pc == 0x83827du) &&
            ResumeDirectFieldRegionTail(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
#endif
        if (*pc == script_select &&
            RunDirectFieldHook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompFieldRegionHookOwned))
            return RunDirectFieldRegionScriptCall(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
#endif
    }
    if (*pc == 0x8381cfu) {
        const long cap = interp_step_cap();
        RunDirectFieldContactSelection(cpu, pc, steps, cap, write_epoch, dynamic_epoch);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == 0x8381fau && cpu->ram && cpu->S == 0x1ffcu &&
            cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->x_flag &&
            !cpu->D && !cpu->_flag_D && cpu->ram[0x1ffeu] == 0x8eu &&
            cpu->ram[0x1fffu] == 0x80u) {
            const DirectFieldCallFlow contact = RunDirectFieldContactTail(cpu, pc, steps,
                cap, write_epoch, dynamic_epoch, 0x1ffdu, 0x808eu, result);
            if (contact == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
                cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D)
                return ResumeDirectFieldFrameTail(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
        }
    }
    if (*pc == 0x8381dfu &&
        ResumeDirectFieldContact(cpu, pc, steps, interp_step_cap(), write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x8381d8u && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->ram && cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        cpu->S >= 0x1f1fu && cpu->S <= 0x1ffcu &&
        cpu->ram[cpu->S + 2u] == 0x8eu && cpu->ram[cpu->S + 3u] == 0x80u) {
        const long cap = interp_step_cap();
        const DirectFieldCallFlow idle = RunDirectFieldCall(cpu, pc, 0x8380cdu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectFieldContactBoundary);
        if (idle == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (idle == DIRECT_FIELD_CALL_HANDOFF &&
            RunDirectFieldIdleBody(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (idle == DIRECT_FIELD_CALL_NEXT &&
            ResumeDirectFieldContact(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        return *pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
            cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D &&
            ResumeDirectFieldFrameTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
#endif
    return false;
}
#endif
#endif
