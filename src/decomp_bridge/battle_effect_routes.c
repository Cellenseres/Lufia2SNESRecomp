#include "battle_effect_routes.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_script_steps.h"
#include "direct_continuation_runtime.h"
#include "patches/native_patches.h"

bool Lufia2BattleEffectFrameReady(const CpuState *cpu, uint32_t site) {
    return site == 0x818b2au && cpu->PB == 0x81u && cpu->DB == 0x7eu &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        !g_interp_bridge_pc_hook && !Lufia2NativeObserversActive();
}

static bool IsEffectSlotEntry(uint32_t site) {
    switch (site) {
    case 0x818a7eu: case 0x818a83u: case 0x818aaau: case 0x818ab4u: case 0x818ab9u:
    case 0x818ac1u: case 0x818ac6u: case 0x818acfu: case 0x818b1bu: case 0x818b25u:
        return true;
    default:
        return false;
    }
}

static bool IsScriptYield(uint32_t site) {
    return site == 0x81915bu || site == 0x819169u;
}

static bool ScriptYieldCallerMatches(const CpuState *cpu) {
    const uint16_t stack = cpu->S;
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u || stack < 0x1f00u || stack > 0x1ffbu)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    return ((saved[0] == 0xa6u && saved[1] == 0x8au && saved[2] == 0xa8u && saved[3] == 0x8au) ||
        (saved[0] == 0x17u && saved[1] == 0x8bu && saved[2] == 0x19u && saved[3] == 0x8bu)) &&
        !lufia2_direct_continuation_runtime.owner_crossed(stack + 4u);
}

static bool ResumeEffectCommands(const BattleEffectRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    bool timed_multiply = false;
    for (;;) {
        const uint64_t before = cpu->master_cycles;
        if (*pc == 0x818aa7u &&
            (host->resume_command(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
             host->command_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)))
            return true;

        if (host->resume_yield && IsScriptYield(*pc) && ScriptYieldCallerMatches(cpu)) {
            if (host->resume_yield(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (cpu->master_cycles != before && IsScriptYield(*pc))
                continue;
        }
        if (host->resume_actor_commands && *pc == 0x818b08u && host->slot_command_matches(cpu, *pc) &&
            host->resume_actor_commands(cpu, pc, steps, write_epoch, dynamic_epoch, result,
                timed_multiply))
            return true;
        if (host->resume_target_status && *pc == 0x819c76u &&
            host->resume_target_status(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (host->resume_spawn && *pc == 0x81929eu) {
            if (host->resume_spawn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818aa7u)
                continue;
        }
        if (host->resume_script_leaf) {
            const uint32_t leaf = *pc;
            const uint64_t leaf_start = cpu->master_cycles;
            if (host->resume_script_leaf(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            timed_multiply |= cpu->master_cycles != leaf_start && Lufia2EffectLeafUsesTimedMultiply(leaf);
        }
        if (host->frame_wait && *pc == 0x818b2au)
            return host->frame_wait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (*pc != 0x818aa7u || cpu->master_cycles == before)
            return false;
    }
}

bool Lufia2ResumeBattleEffectRoutes(const BattleEffectRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (host->setup_slot && *pc == 0x818a76u) {
        const long cap = timing->step_cap();
        if ((timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->frame_return_owned) ||
             host->setup_slot(cpu, pc, steps, cap, write_epoch, dynamic_epoch)) &&
            timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (host->resume_slots && IsEffectSlotEntry(*pc) &&
        host->resume_slots(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (host->start_slot && *pc == 0x818a8cu &&
        host->start_slot(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (host->frame_wait && Lufia2BattleEffectFrameReady(cpu, *pc))
        return host->frame_wait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
    if (!host->command_tail)
        return false;

    const long cap = timing->step_cap();
    if (host->command_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (host->resume_slot_command && host->slot_command_matches(cpu, *pc) &&
        (host->resume_slot_command(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
         host->command_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)))
        return true;
    return host->resume_command &&
        ResumeEffectCommands(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif
