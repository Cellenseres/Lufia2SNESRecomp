#include "battle_command_draw.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "direct_rom_tail.h"
#include "native_rom_control.h"

static bool RunBattleCommandGraphics(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    bool (*owns_hook)(uint32_t, InterpPreOpcodeHook), uint32_t begin, uint32_t end) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    return !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook) &&
        timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, begin, end);
}

bool Lufia2ResumeBattleCommandQueue(const BattleCommandQueueHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x85ecdbu || !cpu->ram ||
        (stack != 0x1fd4u && stack != 0x1fd6u && stack != 0x1fd7u && stack != 0x1fd8u) ||
        cpu->PB != 0x85u ||
        cpu->DB != 0x97u || cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x859dd9u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 4u);
    if (caller != (stack == 0x1fd6u ? 0x818913u : 0x81cbe3u))
        return false;
    if (host->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    host->queue_return(cpu, pc, steps, cap, write_epoch, dynamic_epoch);
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x859ddau || cpu->S != stack + 3u)
        return false;
    if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->turn_display_owned) &&
        host->first_upload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x859decu)
        return false;
    const DirectFieldCallFlow queued = timing->run_call(cpu, pc, 0x85ecdbu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, host->second_upload);
    if (queued == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (queued == DIRECT_FIELD_CALL_HANDOFF) {
        if (cpu->S != stack ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859defu)
            return false;
        if (host->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        static const DirectRomStep queue_return = {0x85ecefu, 0u, 0x6bu, 1u, 6u};
        if (*pc != queue_return.site || timing->owner_crossed(cpu->S + 3u))
            return false;
        if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &queue_return, 1u))
            return true;
    }
    if (*pc != 0x859df0u || cpu->S != stack + 3u || cpu->Y > 0x5au || cpu->Y % 6u)
        return false;
    if (RunBattleCommandGraphics(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, host->turn_display_owned, 0x859df0u, 0x859e04u))
        return true;
    static const DirectRomStep upload_return = {0x859e04u, 0u, 0x6bu, 1u, 6u};
    if (*pc != upload_return.site || timing->owner_crossed(cpu->S + 3u))
        return false;
    return Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &upload_return, 1u);
}

bool Lufia2ResumeBattleCommandDraw(const BattleCommandDrawHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x81cb99u || (stack != 0x1fdau && stack != 0x1fddu && stack != 0x1fdeu) ||
        cpu->PB != 0x81u ||
        cpu->DB != 0x97u || !cpu->ram || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->X)
        return false;
    for (unsigned tile = 0u; tile < 3u && *pc == 0x81cb99u; ++tile) {
        if (RunBattleCommandGraphics(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, host->tile_owned, 0x81cb99u, 0x81cbafu))
            return true;
        if (*pc != 0x81cbafu || cpu->S != stack - 2u)
            return false;
        const DirectFieldCallFlow drawn = timing->run_call(cpu, pc, 0x81be58u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (drawn == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != 0x81cbb2u || cpu->S != stack - 2u)
            return false;
        if (RunBattleCommandGraphics(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, host->loop_owned, 0x81cbb2u, 0x81cbb8u))
            return true;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x81cbb8u || cpu->S != stack || !cpu->m_flag || cpu->x_flag)
        return false;
    if (RunBattleCommandGraphics(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, host->tile_owned, 0x81cbb8u, 0x81cbddu))
        return true;
    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x81cbddu, 0x81be58u, 2u},
        {0x81cbe0u, 0x859dd4u, 3u},
        {0x81cbe4u, 0x81d9d0u, 2u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (*pc != calls[index].site)
            return false;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, calls[index].target,
            calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (host->resume_queue && child == DIRECT_FIELD_CALL_HANDOFF && calls[index].site == 0x81cbe0u) {
            if (host->resume_queue(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x81cbe4u)
                continue;
        }
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81cbe7u, 0x81cbedu))
        return true;
    if (*pc != 0x81cbedu || cpu->S != stack || !cpu->m_flag || cpu->x_flag)
        return false;
    const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (host->resume_upkeep && frame == DIRECT_FIELD_CALL_HANDOFF && host->resume_upkeep(cpu, pc,
            steps, cap, write_epoch, dynamic_epoch, result, stack - 3u, 0x81cbf0u, 0x97u))
        return true;
    if (host->counter_wait_owned && frame == DIRECT_FIELD_CALL_HANDOFF) {
        while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->counter_wait_owned))
                break;
        }
    }
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

#endif
