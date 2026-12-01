if (Lufia2DecompBattleUpkeepEntry(pc_before) && auto_quiescent && !stop_on_rti && !n_stop &&
    s_interp_bridge_depth == 1 && !trace && !dtrace && !wlog_state_sync &&
    !s_interp_pctrace && !g_interp_bridge_pc_hook && !s_interp_bus_timing_active &&
    !Lufia2NativeObserversActive() &&
    steps >= 0 && step_cap > steps && step_cap - steps >= 32) {
    uint32_t owner_pc = pc_before;
    int exit_result;
    const BattleUpkeepOwnerFlow flow = RunNativeBattleUpkeepOwner(cpu, &in, &owner_pc,
        &steps, &progress_write_epoch, &progress_dynamic_epoch, step_cap,
        reset_cap_on_bounce, yield_pc != 0, &exit_result);
    if (flow == BATTLE_UPKEEP_OWNER_FINISHED)
        return exit_result;
    if (flow == BATTLE_UPKEEP_OWNER_CONTINUE)
        continue;
}
