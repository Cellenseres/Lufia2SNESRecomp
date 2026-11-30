#include "decomp_bridge/nmi_owner.h"

static InterpPreOpcodeHook NativeNmiEntryHook(uint32_t pc, bool allow_timed) {
    const uint32_t key = pc & 0x7fffffu;
    for (unsigned link = s_pre_opcode_hook_heads[key >> 8]; link;
         link = s_pre_opcode_hook_next[link - 1u]) {
        const unsigned slot = link - 1u;
        if (s_pre_opcode_hooks[slot].pc24 == key) {
            const InterpPreOpcodeHook hook = s_pre_opcode_hooks[slot].hook;
            if (Lufia2DecompNmiResumeHookOwned(pc, hook) ||
                (allow_timed && (Lufia2DecompNmiTimedHookEnd(pc, hook) ||
                    Lufia2DecompNmiBattleHookOwned(pc, hook))))
                return hook;
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_PAIRS) && \
    defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK) && defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
            if (allow_timed && Lufia2DecompNmiScrollPairHookOwned(pc, hook))
                return hook;
#endif
            return NULL;
        }
    }
    return NULL;
}

static bool RunNmiEntryHook(CpuState *cpu, uint32_t *pc, InterpPreOpcodeHook hook) {
    const int blocked = s_frame_return_interrupt_blocked;
    const unsigned budget = s_frame_return_poll_opcode_budget;
    s_frame_return_interrupt_blocked = 0;
    s_frame_return_auto_quiescent = 0;
    s_frame_return_batch_allowed = 0;
    s_frame_return_poll_opcode_budget = 0u;
    hook(cpu, *pc);
    s_frame_return_interrupt_blocked = blocked;
    s_frame_return_poll_opcode_budget = budget;
    if (!s_pre_opcode_redirect_valid)
        return false;
    *pc = s_pre_opcode_redirect_pc24;
    s_pre_opcode_redirect_valid = 0;
    return true;
}

static long Lufia2DecompRunDirectNmiEntry(CpuState *cpu, uint32_t *pc) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    return 0;
#else
    static int trace_pc = -1;
    if (trace_pc < 0)
        trace_pc = getenv("SNESRECOMP_INTERP_PCTRACE") != NULL;
    if (cpu != &g_cpu || !cpu->ram || !g_snes || !g_snes->inNmi ||
        g_snes->inIrq || cpu->emulation || g_snes->ram != cpu->ram ||
        s_interp_bridge_depth != 1 || s_interp_bounce_owner_depth ||
        s_interp_bus_timing_active || s_pre_opcode_redirect_valid ||
        trace_pc || itrace_enabled() || interp_step_cap() < 3 ||
        !Lufia2DecompFrameRangeAllows(*pc, 0x808649u, Lufia2DecompNmiResumeHookOwned))
        return 0;

    const InterpPreOpcodeHook entry = NativeNmiEntryHook(*pc, false);
    const InterpPreOpcodeHook prepare = NativeNmiEntryHook(0x808638u, false);
    if (!entry || !prepare)
        return 0;

    const uint8_t saved_bank = cpu->PB;
    cpu->PB = (uint8_t)(*pc >> 16);
    cpu_mirrors_to_p(cpu);
    if (!RunNmiEntryHook(cpu, pc, entry)) {
        cpu->PB = saved_bank;
        return 0;
    }
    /* Keep the original vector as the interrupt owner, including on soft reset. */
    return *pc == 0x808638u && RunNmiEntryHook(cpu, pc, prepare) ? 2 : 1;
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_NMI_UPLOAD)
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static uint8_t BeginDirectNmiOpcode(CpuState *cpu, uint32_t site) {
    /* Match the untimed fetch before the timed opcode accesses. */
    const uint8_t opcode = bridge_bus_read(cpu, site);
    ITraceRecentEnt *recent = &g_itrace_recent[g_itrace_recent_n++ & (ITRACE_RECENT_LEN - 1)];
    *recent = (ITraceRecentEnt){.pc = site, .frame = snes_frame_counter, .sp = cpu->S, .op = opcode};
    s_interp_bus_master = 0;
    s_interp_bus_cycles = 0;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    return opcode;
}

static void FinishDirectNmiOpcode(CpuState *cpu, Interp816 *registers, unsigned cycles) {
    s_interp_bus_timing_active = 0;
    const unsigned internal = cycles > s_interp_bus_cycles ? cycles - s_interp_bus_cycles : 0u;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, s_interp_bus_master + (uint64_t)internal * 6u);
    sync_interp_to_cpu(registers, cpu);
}

static void RunDirectNmiStackOpcode(CpuState *cpu, Interp816 *registers, uint32_t site) {
    const uint8_t opcode = BeginDirectNmiOpcode(cpu, site);
    const unsigned cycles = Lufia2DecompNmiRunCallBoundary(registers, site, opcode, 1, 0, 0);
    assert(cycles == (opcode == 0x22u ? 8u : opcode == 0x40u ? 7u : 6u));
    FinishDirectNmiOpcode(cpu, registers, cycles);
}
#endif

static int RunDirectNmiCall(CpuState *cpu, uint32_t *pc, long *steps, uint32_t target) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    (void)target;
    return 0;
#else
    const uint32_t site = *pc;
    const bool far = site == 0x800067u || site == 0x80006cu;
    const uint8_t frame_size = far ? 3u : 2u;
    const uint32_t return_pc = site + frame_size + 1u;
    static int traced = -1;
    if (traced < 0)
        traced = getenv("SNESRECOMP_IBRWATCH") || getenv("SNESRECOMP_CYC_WATCH") ||
            getenv("SNESRECOMP_INTERP_DTRACE") || getenv("SNESRECOMP_WLOG_STATE");
    if (traced || g_interp_bridge_bounce_hook || s_lle_sched_depth || s_lle_unwind_active ||
        cpu->PB != 0x80u || cpu->S < 0x1f02u || cpu->S >= 0x1ffcu ||
        !g_snes->inNmi || g_snes->inIrq ||
        !Lufia2DecompFrameRangeQuiet(site, return_pc) || *steps >= interp_step_cap())
        return 0;
    const bool compiled = cpu_dispatch_has_entry(cpu, target);
    const bool tracked = FramePairedCallTracks(target);
    if (far && (!compiled || tracked))
        return 0;
    if (compiled ? ((!far && !tracked) || lle_bounce_target_excluded(target) ||
                    FramePairedCallBlocked(target, true, false, false, interp_step_cap() - *steps) ||
                    cpu_dispatch_inline_arg_bytes(target))
                 : (target != 0x800067u && target != 0x80006cu))
        return 0;

    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    registers.pc = (uint16_t)site;
    registers.mem = cpu;
    registers.read = bridge_bus_read;
    registers.write = bridge_bus_write;
    if (compiled && Lufia2DecompNeedsTimedCall(site, target, &registers))
        return 0;
    if (!far) {
        unsigned rom_offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x20u, 3u, &rom_offset);
        if (!cart || cart->rom[rom_offset + 1u] != (uint8_t)target ||
            cart->rom[rom_offset + 2u] != (uint8_t)(target >> 8))
            return 0;
    }

#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
    if (site >= 0x8087ccu && site <= 0x808826u) {
        if (!registers.mf || registers.xf)
            return 0;
        const uint8_t opcode = BeginDirectNmiOpcode(cpu, site);
        const unsigned cycles = Lufia2DecompRunDirectCall(&registers, site, opcode, target, false);
        assert(cycles == 6u);
        FinishDirectNmiOpcode(cpu, &registers, cycles);
    } else
#endif
        RunDirectNmiStackOpcode(cpu, &registers, site);
    assert(((uint32_t)registers.k << 16 | registers.pc) == target);
    if (!compiled) {
        tier2_record(site, target, tier2_entry_mx(cpu), TIER2_KIND_CALL_GAP, 1);
        *pc = target;
        ++*steps;
        return 0;
    }

    const int apu_driving = g_interp_apu_driving;
    const int bounce_base = s_interp_bounce_recomp_base;
    const int bounce_owner = s_interp_bounce_owner_depth;
    const int auto_quiescent = s_frame_return_auto_quiescent;
    const FramePairedCallContext previous = s_frame_paired_call;
    const uint32_t previous_return = s_frame_paired_return_pc;
    uint64_t write_epoch = g_interp_bridge_write_epoch;
    uint64_t dynamic_epoch = s_interp_dynamic_progress_epoch;
    if (s_apu_pending_master >= bridge_bounce_flush_thresh())
        bridge_apu_flush(cpu);
    g_interp_apu_driving = 0;
    s_interp_bounce_recomp_base = g_recomp_stack_top;
    s_interp_bounce_owner_depth = s_interp_bridge_depth;
    ++g_interp_bridge_bounces;
    if (tracked) {
        s_frame_return_auto_quiescent = 0;
        s_frame_paired_call = (FramePairedCallContext){cpu, target & 0x7fffffu, false,
            steps, &write_epoch, &dynamic_epoch};
        s_frame_paired_return_pc = UINT32_MAX;
    }
    s_lle_next_unwind_is_deadline = 0;
    const RecompReturn returned = cpu_dispatch_pc_paired(cpu, target, frame_size);
    if (tracked) {
        s_frame_paired_call = previous;
        s_frame_paired_return_pc = previous_return;
        s_frame_return_auto_quiescent = auto_quiescent;
    }
    s_interp_bounce_owner_depth = bounce_owner;
    s_interp_bounce_recomp_base = bounce_base;
    g_interp_apu_driving = apu_driving;
    *pc = return_pc;
    ++*steps;
    if (returned == RECOMP_RETURN_NORMAL)
        return 0;
    if (s_lle_unwind_active) {
        if (s_lle_unwind_owner_depth != s_interp_bridge_depth)
            return 1;
        *pc = s_lle_unwind_pc24;
        s_lle_unwind_active = 0;
        s_lle_unwind_owner_depth = 0;
        if (!s_lle_unwind_is_deadline)
            return 0;
        s_lle_unwind_is_deadline = 0;
        s_lle_resume_pc24 = *pc;
    } else if (returned == RECOMP_RETURN_SKIP_1 && !interp_owner_crossed(cpu->S)) {
        return 0;
    }
    bridge_apu_flush(cpu);
    return 1;
#endif
}

static int Lufia2DecompRunDirectNmiUpload(CpuState *cpu, uint32_t *pc, long *steps) {
    return RunDirectNmiCall(cpu, pc, steps, 0x808703u);
}

#if defined(LUFIA2_HAVE_DIRECT_NMI_CALLBACKS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectNmiOwnedHook(CpuState *cpu, uint32_t *pc, long *steps) {
    const InterpPreOpcodeHook hook = NativeNmiEntryHook(*pc, true);
    if (!hook)
        return false;
    const int blocked = s_frame_return_interrupt_blocked;
    const int interrupt_owner = s_native_hook_interrupt;
    s_frame_return_interrupt_blocked = 0;
    s_native_hook_interrupt = Lufia2DecompNmiHookHasOwner(
        *pc, 1, 0, interp_step_cap() - *steps);
    const bool advanced = s_native_hook_interrupt && RunNmiEntryHook(cpu, pc, hook);
    s_native_hook_interrupt = interrupt_owner;
    s_frame_return_interrupt_blocked = blocked;
    if (advanced) {
        Lufia2DecompFrameReturnContinue(steps, 0, NULL, NULL);
        ++*steps;
    }
    return advanced;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_NMI_CALLBACKS)
static bool Lufia2DecompDirectNmiContinuationAvailable(void) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    return false;
#else
    static int observed = -1;
    if (observed < 0)
        observed = getenv("SNESRECOMP_INTERP_PCTRACE") || getenv("SNESRECOMP_INTERP_DTRACE") ||
            getenv("SNESRECOMP_WLOG_STATE") || getenv("SNESRECOMP_CYC_WATCH") ||
            getenv("SNESRECOMP_IBRWATCH");
    return !observed && !itrace_enabled() && !g_interp_bridge_pc_hook &&
        !Lufia2NativeObserversActive() && !s_lle_sched_depth &&
        s_interp_bridge_depth == 1 && !s_interp_bounce_owner_depth &&
        !s_pre_opcode_redirect_valid && !s_interp_bus_timing_active;
#endif
}

#if (defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES) || \
     defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES) || \
     defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS) || \
     defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS) || \
     defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool DirectNmiStackReady(const CpuState *cpu) {
    return g_snes && g_snes->inNmi && !g_snes->inIrq &&
        cpu->ram && cpu->ram == g_snes->ram && !cpu->emulation;
}

#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
static bool RunDirectNmiBattleMessage(CpuState *cpu, uint32_t *pc, long *steps) {
    const uint32_t site = *pc;
    const uint16_t stack = cpu->S;
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x85u || stack < 0x1f02u || stack >= 0x1ffcu ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled || s_lle_master_deadline ||
        interp_step_cap() - *steps < 11 || cpu->ram[stack + 1u] != 0x3bu || cpu->ram[stack + 2u] != 0x8fu)
        return false;

    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    registers.pc = (uint16_t)site;
    registers.mem = cpu;
    registers.read = bridge_bus_read;
    registers.write = bridge_bus_write;
    registers.read_word = bridge_bus_read_word;
    registers.write_word = bridge_bus_write_word;

    const uint64_t instruction_start = g_interp_bridge_steps;
    const uint64_t previous_coprocessor_clock = cpu->coprocessor_master_cycles;
    const int frame = snes_frame_counter;
    const uint8_t opcode = Lufia2BattleMessageTickOpcode(site);
    s_interp_bus_master = 0;
    s_interp_bus_cycles = 0;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    long tail_steps;
    const int cycles = Lufia2DecompRunBattleMessageTick(&registers, cpu, site, opcode,
        s_interp_dynamic_progress_epoch, g_interp_bridge_write_epoch, &tail_steps, true);
    s_interp_bus_timing_active = 0;
    if (!cycles) {
        cpu->coprocessor_master_cycles = previous_coprocessor_clock;
        return false;
    }

    ITraceRecentEnt *recent = &g_itrace_recent[g_itrace_recent_n++ & (ITRACE_RECENT_LEN - 1)];
    *recent = (ITraceRecentEnt){.pc = site, .frame = frame, .sp = stack, .op = opcode};
    sync_interp_to_cpu(&registers, cpu);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    *steps += (long)(g_interp_bridge_steps - instruction_start);
    return true;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
static bool RunDirectNmiBattleReturn(CpuState *cpu, uint32_t *pc, long *steps) {
    const uint32_t site = *pc;
    const uint16_t stack = cpu->S;
    const bool far = site == 0x858e97u;
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x85u || stack < 0x1f02u || stack >= 0x1ffcu ||
        *steps >= interp_step_cap() || !Lufia2DecompFrameRangeQuiet(site, site + 1u))
        return false;
    const uint16_t stacked_return = cpu->ram[stack + 1u] | (uint16_t)(cpu->ram[stack + 2u] << 8);
    const uint16_t expected = site == 0x85aa7eu ? 0x8f3bu : 0x8e78u;
    if (far ? (cpu->ram[stack + 3u] != 0x80u ||
               (stacked_return != 0x006au && stacked_return != 0x006fu))
            : stacked_return != expected)
        return false;

    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    registers.pc = (uint16_t)site;
    registers.mem = cpu;
    registers.read = bridge_bus_read;
    registers.write = bridge_bus_write;
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, far ? 0x6bu : 0x60u, 1u, &rom_offset))
        return false;
    const uint8_t opcode = BeginDirectNmiOpcode(cpu, site);
    const unsigned cycles = Lufia2DecompRunFrameRegisterBoundary(&registers, site, opcode);
    assert(cycles == 6u);
    FinishDirectNmiOpcode(cpu, &registers, cycles);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return true;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES)
static uint32_t DirectNmiCallbackTarget(const CpuState *cpu, uint32_t pc) {
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x80u)
        return 0u;
    const uint8_t *code = cpu->ram + (uint16_t)pc;
    if (code[0] != 0x22u || code[4] != 0x60u)
        return 0u;
    const uint32_t target = (uint32_t)code[3] << 16 | (uint16_t)(code[2] << 8 | code[1]);
    switch (target) {
    case 0x8092a4u: case 0x82939cu: case 0x839fa9u:
    case 0x858dc5u: case 0x8681a9u: case 0x86cef6u:
        return target;
    default:
        return 0u;
    }
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES) || defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
static bool RunDirectNmiCallbackReturn(CpuState *cpu, uint32_t *pc, long *steps, uint16_t return_pc) {
    const uint16_t stack = cpu->S;
    if (!DirectNmiStackReady(cpu) || stack < 0x1f02u || stack >= 0x1ffcu ||
        *steps >= interp_step_cap() || !Lufia2DecompFrameRangeQuiet(*pc, *pc + 1u))
        return false;
    const uint16_t stacked_return = cpu->ram[stack + 1u] | (uint16_t)(cpu->ram[stack + 2u] << 8);
    if (stacked_return + 1u != return_pc)
        return false;

    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    /* A paired WRAM callback can leave the callee's bank in CpuState. */
    registers.k = 0x80u;
    registers.pc = (uint16_t)*pc;
    registers.mem = cpu;
    registers.read = bridge_bus_read;
    registers.write = bridge_bus_write;
    if (*pc >= 0x808000u) {
        unsigned rom_offset;
        if (cpu->PB != 0x80u ||
            !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &rom_offset))
            return false;
    } else if (cpu->ram[(uint16_t)*pc] != 0x60u) {
        return false;
    }
    RunDirectNmiStackOpcode(cpu, &registers, *pc);
    assert(registers.k == 0x80u && registers.pc == return_pc);
    *pc = 0x800000u | return_pc;
    ++*steps;
    return true;
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectNmiUploadRegister(CpuState *cpu, uint32_t *pc, long *steps) {
    static const struct {
        uint16_t site;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
        uint16_t operand;
    } controls[] = {
        {0x8703u, 0x08u, 1u, 3u, 0u},
        {0x8704u, 0xc2u, 2u, 3u, 0x10u},
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS)
        {0x8731u, 0xa9u, 2u, 2u, 0x40u},
        {0x8733u, 0x8du, 3u, 4u, 0x420bu},
        {0x8760u, 0xa9u, 2u, 2u, 0x40u},
        {0x8762u, 0x8du, 3u, 4u, 0x420bu},
#endif
        {0x876bu, 0xc2u, 2u, 3u, 0x20u},
        {0x876du, 0xa2u, 3u, 3u, 0x0002u},
        {0x87a5u, 0x28u, 1u, 4u, 0u},
        {0x87a6u, 0x60u, 1u, 6u, 0u},
    };
    const uint32_t site = *pc;
    unsigned index = 0u;
    while (index < sizeof controls / sizeof controls[0] &&
           site != (0x800000u | controls[index].site))
        ++index;
    if (index == sizeof controls / sizeof controls[0] ||
        !DirectNmiStackReady(cpu) || cpu->PB != 0x80u ||
        cpu->S < 0x1f02u || cpu->S >= 0x1ffcu || *steps >= interp_step_cap())
        return false;

    const uint8_t opcode = controls[index].opcode;
    const unsigned length = controls[index].length;
    if (((opcode == 0xa9u || opcode == 0x8du) && cpu->m_flag != 1u) ||
        (opcode == 0xa2u && cpu->x_flag) ||
        !Lufia2DecompFrameRangeQuiet(site, site + length))
        return false;
    if (site == 0x8087a6u &&
        (cpu->ram[cpu->S + 1u] != 0x4bu || cpu->ram[cpu->S + 2u] != 0x86u))
        return false;

    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    registers.pc = (uint16_t)site;
    registers.mem = cpu;
    registers.read = bridge_bus_read;
    registers.write = bridge_bus_write;
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &rom_offset);
    if (!cart)
        return false;
    for (unsigned byte = 1u; byte < length; ++byte)
        if (cart->rom[rom_offset + byte] != (uint8_t)(controls[index].operand >> (8u * (byte - 1u))))
            return false;

    const uint8_t fetched_opcode = BeginDirectNmiOpcode(cpu, site);
    const unsigned cycles = Lufia2DecompRunFrameRegisterBoundary(&registers, site, fetched_opcode);
    assert(cycles == controls[index].cycles);
    FinishDirectNmiOpcode(cpu, &registers, cycles);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return true;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunDirectNmiTilemapReadback(CpuState *cpu, uint32_t *pc, long *steps) {
    const uint32_t site = *pc;
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x80u || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->D || cpu->S < 0x1f02u || cpu->S > 0x1ffcu ||
        *steps >= interp_step_cap() || !Lufia2DecompFrameRangeQuiet(site, site + 2u))
        return false;

    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    registers.pc = (uint16_t)site;
    registers.mem = cpu;
    registers.read = bridge_bus_read;
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xa5u, 2u, &rom_offset);
    if (!cart || cart->rom[rom_offset + 1u] != 0x74u)
        return false;

    const uint8_t opcode = BeginDirectNmiOpcode(cpu, site);
    const unsigned cycles = Lufia2DecompRunNmiTilemapReadback(&registers, site, opcode);
    assert(cycles == 3u);
    FinishDirectNmiOpcode(cpu, &registers, cycles);
    *pc = 0x800000u | registers.pc;
    ++*steps;
    return true;
}
#endif

static int Lufia2DecompRunDirectNmiCallbacks(CpuState *cpu, uint32_t *pc, long *steps) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    return 0;
#else
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target;
        switch (site) {
#if defined(LUFIA2_HAVE_NATIVE_RIPPLE_WORD_STEPS)
        case 0x85aa61u:
#if defined(LUFIA2_HAVE_NATIVE_RIPPLE_WORD_PHASES)
        case 0x85aa3du: case 0x85aa74u:
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_CALLS)
        case 0x858f1bu: case 0x858f3cu:
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_NMI_CALLBACKS)
        case 0x858e79u: case 0x858e7cu: case 0x858e8eu:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FRONTS)
        case 0x8087a7u: case 0x8087c4u: case 0x8087cfu: case 0x8087dau: case 0x8087e5u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_PAIRS) && \
    defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK) && defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
        case 0x8087b2u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
        case 0x8087c8u: case 0x8087d3u: case 0x8087deu: case 0x8087e9u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FINISH)
        case 0x8087f3u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_STEPS)
        case 0x8087fcu: case 0x80880du: case 0x80881cu: case 0x808829u:
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_LOADS)
        case 0x808802u: case 0x808811u: case 0x808820u:
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
        case 0x808706u: case 0x808736u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_DMA_SETUP)
        case 0x80870cu: case 0x80873cu:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_JOYPAD_GATE)
        case 0x808765u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
        case 0x808770u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_REQUEST)
        case 0x8086c1u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_STEPS)
        case 0x8086c6u: case 0x8086dbu: case 0x8086f2u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
        case 0x808664u:
#endif
        case 0x80864cu: case 0x808653u: case 0x80865au:
            if (RunDirectNmiOwnedHook(cpu, pc, steps))
                continue;
            return 0;
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        case 0x85ab28u: case 0x85ab2au: case 0x85ab2fu: case 0x85ab34u:
        case 0x85ab52u: case 0x85ab53u: case 0x85ab5au:
            if (RunDirectNmiBattleMessage(cpu, pc, steps))
                continue;
            return 0;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
        case 0x858e97u: case 0x858f49u: case 0x85aa7eu:
            if (RunDirectNmiBattleReturn(cpu, pc, steps))
                continue;
            return 0;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK)
        case 0x808699u:
            return Lufia2DecompRunDirectNmiReturn(cpu, pc, steps);
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES)
        case 0x800067u: case 0x80006cu:
            target = DirectNmiCallbackTarget(cpu, site);
            if (!target)
                return 0;
            break;
        case 0x80006bu: case 0x800070u:
            if (RunDirectNmiCallbackReturn(cpu, pc, steps, site == 0x80006bu ? 0x8653u : 0x865au))
                continue;
            return 0;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
        case 0x808702u:
            if (RunDirectNmiCallbackReturn(cpu, pc, steps, 0x8664u))
                continue;
            return 0;
        case 0x80882du:
            if (RunDirectNmiCallbackReturn(cpu, pc, steps, 0x87f3u))
                continue;
            return 0;
        case 0x80880bu: case 0x80881au:
            if (RunDirectNmiTilemapReadback(cpu, pc, steps))
                continue;
            return 0;
        case 0x8087ccu: case 0x8087d7u: case 0x8087e2u: case 0x8087edu:
            target = 0x80884fu;
            break;
        case 0x8087f0u: target = 0x8087fcu; break;
        case 0x808808u: case 0x808817u: case 0x808826u:
            target = 0x80882eu;
            break;
#endif
        case 0x808650u: target = 0x800067u; break;
        case 0x808657u: target = 0x80006cu; break;
        case 0x80865eu: target = 0x8087a7u; break;
        case 0x808661u: target = 0x8086c1u; break;
        default:
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
            if (RunDirectNmiUploadRegister(cpu, pc, steps))
                continue;
#endif
            return 0;
        }
        const int done = RunDirectNmiCall(cpu, pc, steps, target);
        if (done || *pc == site)
            return done;
    }
#endif
}
#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
static bool Lufia2DecompResumeDirectNmiDisplay(Interp816 *registers, CpuState *cpu, long *steps) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)registers;
    (void)cpu;
    (void)steps;
    return false;
#else
    uint32_t display_pc = 0x808664u;
    long display_steps = *steps + 1;
    sync_interp_to_cpu(registers, cpu);
    if (Lufia2DecompRunDirectNmiCallbacks(cpu, &display_pc, &display_steps))
        return true;
    if (display_pc != 0x808664u) {
        sync_cpu_to_interp(cpu, registers);
        registers->pc = (uint16_t)display_pc;
        *steps = display_steps - 1;
    }
    return false;
#endif
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK)
static bool Lufia2DecompRunDirectNmiReturn(CpuState *cpu, uint32_t *pc, long *steps) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    return false;
#else
    if (*pc == 0x808699u &&
        (*steps >= interp_step_cap() || !Lufia2DecompNmiTickReady(cpu) ||
         !Lufia2DecompFrameRangeAllows(*pc, 0x80869bu, Lufia2DecompNmiResumeHookOwned) ||
         !RunDirectNmiOwnedHook(cpu, pc, steps)))
        return false;
    if (*pc != 0x80869bu || !RunDirectNmiOwnedHook(cpu, pc, steps) || *pc != 0x8086bfu ||
        *steps >= interp_step_cap() || cpu->S < 0x1f02u || cpu->S > 0x1ffcu ||
        !Lufia2DecompFrameRangeQuiet(*pc, *pc + 1u))
        return false;

    Interp816 registers = {0};
    sync_cpu_to_interp(cpu, &registers);
    registers.pc = (uint16_t)*pc;
    registers.mem = cpu;
    registers.read = bridge_bus_read;
    registers.write = bridge_bus_write;
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x40u, 1u, &rom_offset))
        return false;
    RunDirectNmiStackOpcode(cpu, &registers, *pc);
    bridge_apu_flush(cpu);
    return true;
#endif
}
#endif
#endif
#endif
