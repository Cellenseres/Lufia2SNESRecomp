if (Lufia2DecompWorldFrameEntry(pc_before) && auto_quiescent && !stop_on_rti && !n_stop &&
    s_interp_bridge_depth == 1 && !trace && !dtrace && !wlog_state_sync &&
    !s_interp_pctrace && !g_interp_bridge_pc_hook && !s_interp_bus_timing_active &&
    !Lufia2NativeObserversActive() &&
    steps >= 0 && step_cap > steps && step_cap - steps >= 32) {
    uint32_t owner_pc = pc_before;
    int exit_result;
    const WorldFrameOwnerFlow flow = RunNativeWorldFrameOwner(
        cpu, &in, &owner_pc, &steps, reset_cap_on_bounce, yield_pc != 0, &exit_result);
    if (flow == WORLD_FRAME_OWNER_FINISHED)
        return exit_result;
    if (flow == WORLD_FRAME_OWNER_CONTINUE) {
        --steps;
        continue;
    }
}
