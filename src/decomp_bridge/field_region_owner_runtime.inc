static FieldRegionOwnerFlow RunNativeFieldRegionOwner(CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    bool blocked, bool reset_cap_on_bounce, int *exit_result) {
    if (!Lufia2DecompFieldRegionEntry(*pc) || s_interp_bridge_depth != 1 ||
        g_interp_bridge_pc_hook || s_interp_bus_timing_active || Lufia2NativeObserversActive() ||
        *steps < 0 || step_cap <= *steps || step_cap - *steps < 32)
        return FIELD_REGION_OWNER_DECLINED;

    const int saved_blocked = s_frame_return_interrupt_blocked;
    s_frame_return_interrupt_blocked = blocked;
    const bool ready = Lufia2DecompFieldRegionCanResume(cpu, *pc);
    s_frame_return_interrupt_blocked = saved_blocked;
    if (!ready)
        return FIELD_REGION_OWNER_DECLINED;

    const bool selector_only = *pc == 0x838285u &&
        ((cpu->A & 0xffu) < 0x0bu || (cpu->A & 0xffu) > 0x0du);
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
    s_native_call_owner = (NativeCallOwnerContext){cpu, steps, write_epoch, dynamic_epoch, step_cap};
    s_frame_return_interrupt_blocked = blocked;
    uint32_t next_pc = *pc;
    const RecompReturn result = Lufia2DecompFieldRegionResume(cpu, *pc, &next_pc);
    s_native_call_owner = saved_call_owner;
    s_frame_return_interrupt_blocked = saved_blocked;
    s_interp_bounce_owner_depth = saved_owner;
    s_interp_bounce_recomp_base = saved_base;
    g_interp_apu_driving = saved_apu;
    s_frame_return_auto_quiescent = saved_auto;

    if (result != RECOMP_RETURN_NORMAL && s_lle_unwind_active) {
        *exit_result = 1;
        if (s_lle_unwind_owner_depth != s_interp_bridge_depth) {
            cpu_mirrors_to_p(cpu);
            return FIELD_REGION_OWNER_FINISHED;
        }
        *pc = s_lle_unwind_pc24;
        const bool deadline = s_lle_unwind_is_deadline;
        s_lle_unwind_active = 0;
        s_lle_unwind_owner_depth = 0;
        s_lle_unwind_is_deadline = 0;
        if (deadline) {
            s_lle_resume_pc24 = *pc;
            cpu->PB = (uint8_t)(*pc >> 16);
            cpu_mirrors_to_p(cpu);
            bridge_apu_flush(cpu);
            return FIELD_REGION_OWNER_FINISHED;
        }
        ++*steps;
        return FIELD_REGION_OWNER_CONTINUE;
    }
    if (result != RECOMP_RETURN_NORMAL &&
        (result != RECOMP_RETURN_SKIP_1 || interp_owner_crossed(cpu->S))) {
        *exit_result = 0;
        cpu_mirrors_to_p(cpu);
        bridge_apu_flush(cpu);
        return FIELD_REGION_OWNER_FINISHED;
    }
    *pc = next_pc;
    if (result != RECOMP_RETURN_NORMAL || !selector_only) {
        if (reset_cap_on_bounce)
            *steps = 0;
        ++*steps;
    }
    return FIELD_REGION_OWNER_CONTINUE;
}
