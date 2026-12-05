include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/Lufia2NativePatches.cmake")

function(lufia2_compose_frame_owner_boundary variable)
    set(_text "${${variable}}")
    set(_seam "        const uint8_t  op = bridge_bus_read(cpu, pc_before);")
    set(_dispatch [=[
        const NativeFrameOwner frame_owner = Lufia2FrameOwnerAt(pc_before);
        if (frame_owner != FRAME_OWNER_NONE && auto_quiescent && !stop_on_rti && !n_stop &&
            s_interp_bridge_depth == 1 && !trace && !dtrace && !wlog_state_sync &&
            !s_interp_pctrace && !g_interp_bridge_pc_hook && !s_interp_bus_timing_active &&
            !Lufia2NativeObserversActive() &&
            steps >= 0 && step_cap > steps && step_cap - steps >= 32) {
            switch (frame_owner) {
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
            case FRAME_OWNER_WORLD_FRAME: {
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
                break;
            }
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_OWNER_RUNTIME)
            case FRAME_OWNER_FIELD_REGION: {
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
                break;
            }
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
            case FRAME_OWNER_BATTLE_UPKEEP: {
                uint32_t owner_pc = pc_before;
                int exit_result;
                const BattleUpkeepOwnerFlow flow = RunNativeBattleUpkeepOwner(cpu, &in, &owner_pc,
                    &steps, &progress_write_epoch, &progress_dynamic_epoch, step_cap,
                    reset_cap_on_bounce, yield_pc != 0, &exit_result);
                if (flow == BATTLE_UPKEEP_OWNER_FINISHED)
                    return exit_result;
                if (flow == BATTLE_UPKEEP_OWNER_CONTINUE)
                    continue;
                break;
            }
#endif
            default:
                break;
            }
        }
]=])
    _lufia2_replace_native_seam(_text "${_seam}" "${_dispatch}${_seam}")
    string(PREPEND _text "#include \"decomp_bridge/frame_owner_boundary.h\"\n")
    set(${variable} "${_text}" PARENT_SCOPE)
endfunction()
