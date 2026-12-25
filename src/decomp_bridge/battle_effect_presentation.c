#include "battle_effect_presentation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_script_steps.h"
#include "inventory_span_dispatch.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static bool BattleEffectCallerMatches(const uint8_t *ram, uint16_t stack) {
    return ram[stack + 1u] == 0xa6u && ram[stack + 2u] == 0x8au &&
        ram[stack + 3u] == 0xa8u && ram[stack + 4u] == 0x8au;
}

bool Lufia2BattleRefreshTurnSite(uint32_t site) {
    return (site >= 0x819968u && site <= 0x819975u) ||
        (site >= 0x81dee9u && site <= 0x81def3u) ||
        (site >= 0x81e2afu && site <= 0x81e2c6u) ||
        (site >= 0x81e308u && site <= 0x81e38eu) ||
        (site >= 0x81e593u && site <= 0x81e807u) ||
        (site >= 0x81e835u && site <= 0x81e847u) ||
        (site >= 0x80834cu && site <= 0x80844fu) ||
        (site >= 0x8591a1u && site <= 0x8591dfu) ||
        (site >= 0x859dd4u && site <= 0x859e04u) ||
        (site >= 0x85ecdbu && site <= 0x85ecefu);
}

static bool DirectBattleRefreshTurnCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    static const struct {
        uint32_t site;
        uint32_t target;
    } calls[] = {
        {0x819969u, 0x81dee9u}, {0x81996cu, 0x859dd4u}, {0x819970u, 0x8591a1u},
        {0x81deecu, 0x81e593u}, {0x81deefu, 0x81e63au},
        {0x81e318u, 0x80834cu}, {0x81e32au, 0x808378u},
        {0x81e5a1u, 0x81e5c1u}, {0x81e5aau, 0x81e604u}, {0x81e5bbu, 0x81e5c1u},
        {0x81e63du, 0x81e645u}, {0x81e674u, 0x81e7d2u}, {0x81e687u, 0x81e835u},
        {0x81e6eeu, 0x81e2afu}, {0x81e711u, 0x81e2afu}, {0x81e735u, 0x81e2afu},
        {0x859dd6u, 0x85ecdbu}, {0x859decu, 0x85ecdbu},
    };
    unsigned offset;
    const unsigned length = opcode == 0x20u ? 3u : 4u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, site, opcode, length, &offset);
    if (!cart)
        return false;
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (calls[index].site != site)
            continue;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(calls[index].target >> (8u * (byte - 1u)))))
                return false;
        return length == 4u || (site & 0xff0000u) == (calls[index].target & 0xff0000u);
    }
    return false;
}

bool Lufia2RunBattleRefreshTurnSpan(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t exit_site, uint32_t return_site) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    while (Lufia2BattleRefreshTurnSite(*pc)) {
        const uint32_t site = *pc;
        if (cpu->PB != site >> 16 || cpu->S > stack || cpu->S + 32u < stack)
            return false;
        bool (*owns_hook)(uint32_t, InterpPreOpcodeHook) = host->owns_turn_support;
        switch (site) {
        case 0x80834cu: owns_hook = host->owns_multiply; break;
        case 0x859ddau: case 0x859df0u:
            if (host->owns_turn_display)
                owns_hook = host->owns_turn_display;
            break;
        case 0x85ecdbu: case 0x85ecdeu: case 0x85ece3u:
            if (host->owns_queue)
                owns_hook = host->owns_queue;
            break;
        default: break;
        }
        if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        uint32_t paired_target = 0u;
        uint8_t call_frame = 3u;
        switch (site) {
        case 0x81e674u:
            if (exit_site == 0x81def3u) {
                paired_target = 0x81e7d2u;
                call_frame = 2u;
            }
            break;
        case 0x81e6eeu: case 0x81e711u: case 0x81e735u:
            paired_target = 0x81e2afu;
            call_frame = 2u;
            break;
        case 0x81e318u: paired_target = 0x80834cu; break;
        case 0x81e32au: paired_target = 0x808378u; break;
        default: break;
        }
        if (paired_target) {
            const DirectFieldCallFlow call = timing->run_call(cpu, pc, paired_target, call_frame,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (call == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (call != DIRECT_FIELD_CALL_DECLINED) {
                if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
        }
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            ((opcode == 0x20u || opcode == 0x22u) &&
             !DirectBattleRefreshTurnCall(&registers, site, opcode)))
            return false;
        if (opcode == 0x60u || opcode == 0x6bu) {
            const unsigned size = opcode == 0x60u ? 2u : 3u;
            if (cpu->S + size > 0x1fffu || timing->owner_crossed(cpu->S + size))
                return false;
            const uint8_t *frame = cpu->ram + cpu->S + 1u;
            const uint32_t bank = opcode == 0x60u ? site & 0xff0000u : (uint32_t)frame[2] << 16;
            const uint32_t landing = bank | (uint16_t)((frame[0] | (uint16_t)frame[1] << 8) + 1u);
            if (!Lufia2BattleRefreshTurnSite(landing) &&
                !(site == exit_site && cpu->S == stack && landing == return_site))
                return false;
        }
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeBattleRefreshTurn(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x819968u || !cpu->ram || stack < 0x1f20u || stack > 0x1ffbu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || !BattleEffectCallerMatches(cpu->ram, stack))
        return false;
    return Lufia2RunBattleRefreshTurnSpan(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, stack, 0x819975u, 0x818aa7u);
}

static bool ResumeBattleTargetToggleChild(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const bool special = *pc == 0x85922du;
    const uint32_t child_end = special ? 0x859235u : 0x85922cu;
    const uint32_t restore_bank = special ? 0x819d1cu : 0x819bbbu;
    if ((!special && *pc != 0x85920eu) || !cpu->ram || stack < 0x1f08u || stack > 0x1ff5u ||
        cpu->PB != 0x85u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 4u] != 0x81u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != restore_bank - 1u ||
        !BattleEffectCallerMatches(cpu->ram, stack + 6u))
        return false;

    const uint32_t child_begin = *pc;
    const uint32_t restore_target = restore_bank + 1u;
    const uint32_t command_return = restore_bank + 2u;
    while (*pc != 0x818aa7u) {
        const uint32_t site = *pc;
        const bool toggle = site >= child_begin && site <= child_end && cpu->S == stack;
        const bool restore = (site == restore_bank && cpu->S == stack + 3u) ||
            (site == restore_target && cpu->S == stack + 4u) ||
            (site == command_return && cpu->S == stack + 6u);
        if ((!toggle && !restore) ||
            (site == child_end && timing->owner_crossed(stack + 3u)) ||
            (site == command_return && timing->owner_crossed(stack + 8u)) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x6bu && site != child_end) || (opcode == 0x60u && site != command_return))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, restore ? host->run_effect_caller : NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeBattleSpecialTargetToggle(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x819d0bu || !cpu->ram || stack < 0x1f0eu || stack > 0x1ffbu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || timing->owner_crossed(stack + 2u) ||
        !BattleEffectCallerMatches(cpu->ram, stack))
        return false;

    while (*pc >= 0x819d0bu && *pc <= 0x819d1eu) {
        const uint32_t site = *pc;
        if ((site == 0x819d18u && cpu->S != stack - 3u) ||
            (site == 0x819d1eu && cpu->S != stack) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x22u && site != 0x819d18u) ||
            (opcode == 0x60u && site != 0x819d1eu) ||
            opcode == 0x20u || opcode == 0xfcu || opcode == 0x6bu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, host->run_effect_caller);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return *pc == 0x85922du &&
        ResumeBattleTargetToggleChild(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeBattleTargetRender(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if ((*pc != 0x819b7eu && *pc != 0x819bbeu) || !cpu->ram ||
        (stack != 0x1fc4u && stack != 0x1fc7u && stack != 0x1fc8u) ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || !BattleEffectCallerMatches(cpu->ram, stack))
        return false;
    if (stack != 0x1fc4u &&
        (Lufia2DecompStackLongReturn(cpu->ram + stack + 7u) != 0x81b15bu ||
         Lufia2DecompStackLongReturn(cpu->ram + stack + 10u) != 0x81b097u))
        return false;

    while (!timing->finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x818aa7u && cpu->S == stack + 2u) {
            if (host->resume_effect && host->resume_effect(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x819b7eu && cpu->S == stack)
                continue;
            return false;
        }
        if (host->resume_upkeep && site == 0x85ec81u && cpu->S == stack - 5u) {
            if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 5u, 0x819ba0u, cpu->DB))
                return true;
            if (*pc != site)
                continue;
            return false;
        }
        if (host->owns_counter_wait && (site == 0x85ec94u || site == 0x85ec96u || site == 0x85ec98u)) {
            if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    host->owns_counter_wait))
                continue;
            return false;
        }
        const bool command = (site >= 0x819b7eu && site <= 0x819b9du) ||
            (site >= 0x819bbeu && site <= 0x819c75u);
        const bool renderer = site >= 0x858a39u && site <= 0x858d2fu;
        const bool tile_draw = site >= 0x81bd47u && site <= 0x81be54u;
        const bool publish = site >= 0x81b9afu && site <= 0x81b9c6u;
        if ((!command && !renderer && !tile_draw && !publish) ||
            cpu->S > stack || cpu->S < stack - 32u ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S + 2u > (site == 0x819c75u ? stack + 2u : stack) ||
                timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > stack || timing->owner_crossed(cpu->S + 3u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunInventorySpriteSpan);
    }
    return true;
}

bool Lufia2ResumeBattleScriptTargetStatus(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x819c76u || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || timing->owner_crossed(stack + 2u) ||
        !BattleEffectCallerMatches(cpu->ram, stack))
        return false;
    while (*pc >= 0x819c76u && *pc <= 0x819ccbu) {
        const uint32_t site = *pc;
        if (cpu->S > stack || (site == 0x819ccbu && cpu->S != stack) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            (opcode == 0x60u && site != 0x819ccbu) || opcode == 0x6bu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, host->run_target_state);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool BattleActorLeafSite(uint32_t site) {
    return site >= 0x81a605u && site <= 0x81a655u && (site - 0x81a605u) % 10u == 0u;
}

bool Lufia2ResumeBattleActorScheduler(const BattleEffectSchedulerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc == 0x85dd63u &&
        Lufia2ResumeBattleDecelerationVector(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (!host->actors)
        return false;
    if (*pc == 0x81a12au &&
        Lufia2ResumeBattleActorPackedDraw(cpu, pc, steps, timing->step_cap(),
            write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x81a1ccu || *pc == 0x81a4f7u || *pc == 0x81a512u || *pc == 0x81a54au) {
        if (Lufia2ResumeBattleActorSpawn(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818b18u &&
            Lufia2ResumeBattleActorCommands(host->actors, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
    }
    if (*pc == 0x81a1ffu &&
        Lufia2ResumeBattleActorRandomParameter(cpu, pc, steps, timing->step_cap(),
            write_epoch, dynamic_epoch, result))
        return true;
    if ((*pc == 0x81a0f4u || (*pc >= 0x81a69au && *pc <= 0x81a770u)) &&
        Lufia2ResumeBattleActorMotion(host->actors, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    const uint32_t leaf_return = Lufia2BattleActorLeafReturnSite(*pc);
    if (leaf_return && cpu->ram && cpu->PB == 0x81u && cpu->DB == 0x81u &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        Lufia2ResumeBattleActorLeaf(host->actors, cpu, pc, steps, timing->step_cap(),
            write_epoch, dynamic_epoch, result, leaf_return))
        return true;
    return (*pc == 0x818b18u || *pc == 0x818b08u) &&
        Lufia2ResumeBattleActorCommands(host->actors, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

static bool BattleScriptSchedulerSite(uint32_t site) {
    switch (site) {
    case 0x81917fu: case 0x81918fu: case 0x819198u: case 0x8191adu:
    case 0x81920fu: case 0x8192e9u: case 0x819393u: case 0x81940eu:
    case 0x8194cau: case 0x8196feu:
    case 0x819853u: case 0x81986eu: case 0x819935u: case 0x819968u:
    case 0x819976u: case 0x819a54u:
    case 0x819af7u: case 0x819c76u: case 0x819cccu: case 0x819d0bu: case 0x819e13u:
    case 0x819e22u: case 0x819f8bu: case 0x81a3e9u: case 0x81a40bu: case 0x81a455u: case 0x81a4a6u:
    case 0x81a588u: case 0x81a598u: case 0x81a5d5u:
    case 0x81a5edu:
        return true;
    default:
        return BattleActorLeafSite(site) || Lufia2BattleEffectLoopStartSite(site);
    }
}

bool Lufia2RunBattleScriptScheduler(const BattleEffectSchedulerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    bool timed_multiply = false;
    while (*pc == 0x818aa7u || BattleScriptSchedulerSite(*pc)) {
        const long cap = timing->step_cap();
        const uint64_t before = cpu->master_cycles;
        if ((*pc == 0x819f8bu || *pc == 0x819e13u) &&
            Lufia2ResumeBattleActorSound(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x819c76u &&
            Lufia2ResumeBattleScriptTargetStatus(host->presentation, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x819d0bu && ResumeBattleSpecialTargetToggle(host->presentation,
                cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x819968u &&
            Lufia2ResumeBattleRefreshTurn(host->presentation, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        const bool diagonal_spawn = *pc == 0x81a4a6u;
        if (*pc == 0x81a455u || diagonal_spawn) {
            if (Lufia2ResumeBattleActorSpawn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            timed_multiply |= diagonal_spawn && cpu->master_cycles != before;
        }
        if (*pc == 0x81a598u && host->actors) {
            BattleActorEffectsHost actors = *host->actors;
            actors.timed_multiply = timed_multiply;
            if (Lufia2ResumeBattleActorMotion(&actors, cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
        }
        if (*pc != 0x818aa7u) {
            const uint32_t leaf = *pc;
            const uint64_t leaf_start = cpu->master_cycles;
            if (host->resume_script_leaf(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            timed_multiply |= cpu->master_cycles != leaf_start && Lufia2EffectLeafUsesTimedMultiply(leaf);
        }
        if (*pc == 0x818aa7u &&
            (host->resume_effect_command(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
             host->run_command_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)))
            return true;
        if (host->resume_script_actor_commands && (*pc == 0x818b08u || *pc == 0x818b18u)) {
            const BattleActorEffectsHost *actors = host->actors;
            BattleActorEffectsHost timed_actors;
            if (timed_multiply) {
                timed_actors = *actors;
                timed_actors.timed_multiply = true;
                actors = &timed_actors;
            }
            if (Lufia2ResumeBattleActorCommands(actors, cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
        }
        if (host->resume_actor_frame_wait && *pc == 0x818b2au &&
            host->resume_actor_frame_wait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (cpu->master_cycles == before)
            break;
    }
    return false;
}

bool Lufia2RunBattleTargetToggle(const BattleEffectSchedulerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (ResumeBattleTargetToggleChild(host->presentation, cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x818aa7u &&
        (host->resume_effect_command(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
         host->run_command_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)))
        return true;
    return Lufia2ResumeBattleTargetRender(host->presentation, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
#endif
