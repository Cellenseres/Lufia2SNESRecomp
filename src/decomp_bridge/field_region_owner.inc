if (Lufia2DecompFieldRegionEntry(pc_before) && auto_quiescent && !stop_on_rti && !n_stop &&
    s_interp_bridge_depth == 1 && !trace && !dtrace && !wlog_state_sync &&
    !s_interp_pctrace && !g_interp_bridge_pc_hook && !s_interp_bus_timing_active &&
    !Lufia2NativeObserversActive() &&
    steps >= 0 && step_cap > steps && step_cap - steps >= 32) {
    sync_interp_to_cpu(&in, cpu);
    uint32_t region_pc = pc_before;
    int exit_result;
    const FieldRegionOwnerFlow flow = RunNativeFieldRegionOwner(cpu, &region_pc, &steps,
        step_cap, &progress_write_epoch, &progress_dynamic_epoch,
        in.waiting || in.stopped || in.nmiWanted || in.irqWanted,
        reset_cap_on_bounce, &exit_result);
    if (flow == FIELD_REGION_OWNER_FINISHED)
        return exit_result;
    if (flow == FIELD_REGION_OWNER_CONTINUE) {
        sync_cpu_to_interp(cpu, &in);
        in.k = (uint8_t)(region_pc >> 16);
        in.pc = (uint16_t)region_pc;
        /* The shared runner already accounts for the loop increment. */
        --steps;
        continue;
    }
}
