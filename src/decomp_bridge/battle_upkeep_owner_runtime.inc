static BattleUpkeepOwnerFlow RunNativeBattleUpkeepOwner(CpuState *cpu, Interp816 *registers,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    long cap, bool reset_cap_on_bounce, bool yielding, int *exit_result) {
    sync_interp_to_cpu(registers, cpu);
    const int saved_blocked = s_frame_return_interrupt_blocked;
    const bool blocked = registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted;
    s_frame_return_interrupt_blocked = blocked;
    const bool supported = Lufia2DecompBattleUpkeepCanResume(cpu, *pc);
    s_frame_return_interrupt_blocked = saved_blocked;
    if (!supported)
        return BATTLE_UPKEEP_OWNER_DECLINED;

    if (s_apu_pending_master >= bridge_bounce_flush_thresh())
        bridge_apu_flush(cpu);
    const int saved_auto = s_frame_return_auto_quiescent;
    const int saved_apu = g_interp_apu_driving;
    const int saved_base = s_interp_bounce_recomp_base;
    const int saved_owner = s_interp_bounce_owner_depth;
    const NativeCallOwnerContext saved_call_owner = s_native_call_owner;
    s_frame_return_auto_quiescent = 1;
    g_interp_apu_driving = 0;
    s_interp_bounce_recomp_base = g_recomp_stack_top;
    s_interp_bounce_owner_depth = s_interp_bridge_depth;
    s_lle_next_unwind_is_deadline = 0;
    s_native_call_owner = (NativeCallOwnerContext){cpu, steps, write_epoch, dynamic_epoch, cap};
    s_frame_return_interrupt_blocked = blocked;
    uint32_t next_pc = *pc;
    const RecompReturn returned = Lufia2DecompBattleUpkeepResume(cpu, *pc, &next_pc);
    s_native_call_owner = saved_call_owner;
    s_frame_return_interrupt_blocked = saved_blocked;
    s_interp_bounce_owner_depth = saved_owner;
    s_interp_bounce_recomp_base = saved_base;
    g_interp_apu_driving = saved_apu;
    s_frame_return_auto_quiescent = saved_auto;
    sync_cpu_to_interp(cpu, registers);

    if (returned != RECOMP_RETURN_NORMAL && s_lle_unwind_active) {
        *exit_result = 1;
        if (s_lle_unwind_owner_depth != s_interp_bridge_depth) {
            sync_interp_to_cpu(registers, cpu);
            return BATTLE_UPKEEP_OWNER_FINISHED;
        }
        *pc = s_lle_unwind_pc24;
        const bool deadline = s_lle_unwind_is_deadline;
        s_lle_unwind_active = 0;
        s_lle_unwind_owner_depth = 0;
        s_lle_unwind_is_deadline = 0;
        registers->k = (uint8_t)(*pc >> 16);
        registers->pc = (uint16_t)*pc;
        if (deadline) {
            s_lle_resume_pc24 = *pc;
            sync_interp_to_cpu(registers, cpu);
            bridge_apu_flush(cpu);
            return BATTLE_UPKEEP_OWNER_FINISHED;
        }
        return BATTLE_UPKEEP_OWNER_CONTINUE;
    }
    if (returned != RECOMP_RETURN_NORMAL &&
        (returned != RECOMP_RETURN_SKIP_1 || interp_owner_crossed(registers->sp))) {
        sync_interp_to_cpu(registers, cpu);
        if (yielding)
            bridge_apu_flush(cpu);
        *exit_result = !yielding;
        return BATTLE_UPKEEP_OWNER_FINISHED;
    }
    *pc = next_pc;
    registers->k = (uint8_t)(next_pc >> 16);
    registers->pc = (uint16_t)next_pc;
    if (reset_cap_on_bounce)
        *steps = 0;
    return BATTLE_UPKEEP_OWNER_CONTINUE;
}
