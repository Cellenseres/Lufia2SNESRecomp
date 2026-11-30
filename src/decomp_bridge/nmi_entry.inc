static InterpPreOpcodeHook NativeNmiEntryHook(uint32_t pc) {
    const uint32_t key = pc & 0x7fffffu;
    for (unsigned link = s_pre_opcode_hook_heads[key >> 8]; link;
         link = s_pre_opcode_hook_next[link - 1u]) {
        const unsigned slot = link - 1u;
        if (s_pre_opcode_hooks[slot].pc24 == key) {
            const InterpPreOpcodeHook hook = s_pre_opcode_hooks[slot].hook;
            return Lufia2DecompNmiResumeHookOwned(pc, hook) ? hook : NULL;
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

    const InterpPreOpcodeHook entry = NativeNmiEntryHook(*pc);
    const InterpPreOpcodeHook prepare = NativeNmiEntryHook(0x808638u);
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
