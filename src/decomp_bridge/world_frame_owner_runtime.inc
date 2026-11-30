static WorldFrameOwnerFlow RunNativeWorldFrameOwner(CpuState *cpu, Interp816 *registers,
    uint32_t *pc, long *steps, bool reset_cap_on_bounce, bool yielding, int *exit_result) {
    sync_interp_to_cpu(registers, cpu);
    const int saved_blocked = s_frame_return_interrupt_blocked;
    const bool blocked = registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted;
    s_frame_return_interrupt_blocked = blocked;
    const bool can_resume = Lufia2DecompWorldFrameCanResumeFrom(cpu, *pc);
    s_frame_return_interrupt_blocked = saved_blocked;
    if (!can_resume)
        return WORLD_FRAME_OWNER_DECLINED;

    if (s_apu_pending_master >= bridge_bounce_flush_thresh())
        bridge_apu_flush(cpu);
    const int saved_auto = s_frame_return_auto_quiescent;
    const int saved_apu = g_interp_apu_driving;
    const int saved_base = s_interp_bounce_recomp_base;
    const int saved_owner = s_interp_bounce_owner_depth;
    const uint8_t saved_host_return = cpu->host_return_valid;
    s_frame_return_auto_quiescent = 1;
    g_interp_apu_driving = 0;
    s_interp_bounce_recomp_base = g_recomp_stack_top;
    s_interp_bounce_owner_depth = s_interp_bridge_depth;
    s_lle_next_unwind_is_deadline = 0;
    cpu->host_return_valid = 0;
    uint32_t next_pc = *pc;
    s_frame_return_interrupt_blocked = blocked;
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL)
    const RecompReturn result = Lufia2DecompWorldFrameResumeFrom(cpu, *pc, &next_pc);
#else
    const RecompReturn result = Lufia2DecompWorldFrameResume(cpu, &next_pc);
#endif
    s_frame_return_interrupt_blocked = saved_blocked;
    cpu->host_return_valid = saved_host_return;
    s_interp_bounce_owner_depth = saved_owner;
    s_interp_bounce_recomp_base = saved_base;
    g_interp_apu_driving = saved_apu;
    s_frame_return_auto_quiescent = saved_auto;
    sync_cpu_to_interp(cpu, registers);

    if (result != RECOMP_RETURN_NORMAL && s_lle_unwind_active) {
        *exit_result = 1;
        if (s_lle_unwind_owner_depth != s_interp_bridge_depth) {
            sync_interp_to_cpu(registers, cpu);
            return WORLD_FRAME_OWNER_FINISHED;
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
            return WORLD_FRAME_OWNER_FINISHED;
        }
        ++*steps;
        return WORLD_FRAME_OWNER_CONTINUE;
    }
    if (result != RECOMP_RETURN_NORMAL &&
        (result != RECOMP_RETURN_SKIP_1 || interp_owner_crossed(registers->sp))) {
        sync_interp_to_cpu(registers, cpu);
        if (yielding)
            bridge_apu_flush(cpu);
        *exit_result = !yielding;
        return WORLD_FRAME_OWNER_FINISHED;
    }
    *pc = next_pc;
    registers->k = (uint8_t)(next_pc >> 16);
    registers->pc = (uint16_t)next_pc;
    if (reset_cap_on_bounce)
        *steps = 0;
    ++*steps;
    return WORLD_FRAME_OWNER_CONTINUE;
}
