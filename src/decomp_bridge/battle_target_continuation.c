#include "battle_target_continuation.h"
#include "battle_target_input.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_counter_continuation.h"
#include "battle_target_name_clock.h"
#include "battle_result_continuation.h"
#include "direct_field_call.h"
#include "direct_rom_tail.h"
#include "native_rom_control.h"

static bool RunTargetRecordInstruction(const DirectContinuationRuntime *timing, BattleTargetHookOwner owns,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (!Lufia2DirectFieldBoundaryReadyWithHook(cpu, *pc, 1u, *steps, cap, owns))
        return false;
    Interp816 registers;
    uint8_t opcode;
    if (!timing->read_accounted_opcode(cpu, *pc, &registers, &opcode) ||
        opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
        opcode == 0x40u || opcode == 0x60u || opcode == 0x6bu)
        return false;
    timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
    return true;
}

bool Lufia2ResumeBattleTargetRecords(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, BattleTargetHookOwner owns) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x81d4e5u || !cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        (stack != 0x1fd3u && stack != 0x1fd6u && stack != 0x1fd7u))
        return false;
    const uint8_t *saved = cpu->ram + stack;
    const uint16_t caller = saved[2] | (uint16_t)saved[3] << 8;
    if ((!Lufia2BattleTargetNameReturnSupported(caller) && caller != 0xcf2au) ||
        saved[6] != 0xbfu || saved[7] != 0xcau ||
        timing->owner_crossed(stack + 7u))
        return false;
    const long cap = timing->step_cap();
    while (*pc >= 0x81d4e5u && *pc < 0x81d54du) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == 0x81d52eu) {
            const DirectFieldCallFlow coordinate = timing->run_call(cpu, pc, 0x81b8b1u, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (coordinate == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (coordinate != DIRECT_FIELD_CALL_NEXT)
                return false;
        } else if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns) &&
            !RunTargetRecordInstruction(timing, owns, cpu, pc, steps, cap, write_epoch, dynamic_epoch)) {
            return false;
        }
    }
    if (*pc != 0x81d54du || cpu->S != stack - 2u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x81d54du, 0x81d581u))
        return true;
    if (*pc != 0x81d581u)
        return false;
    const DirectFieldCallFlow draw = timing->run_call(cpu, pc, 0x81bebcu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (draw == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return draw == DIRECT_FIELD_CALL_NEXT && timing->run_instructions(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, 0x81d585u, 0x81d589u);
}

static bool BattleTargetFrameStackSupported(const CpuState *cpu, uint16_t stack) {
    if (stack == 0x1fd4u || stack == 0x1fd8u)
        return true;
    if (stack != 0x1fd7u)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    const uint16_t caller = saved[0] | (uint16_t)saved[1] << 8;
    return (caller == 0xce2bu || caller == 0xcfccu) &&
        saved[2] == 3u && !saved[3] && saved[4] == 0xbfu && saved[5] == 0xcau &&
        !lufia2_direct_continuation_runtime.owner_crossed(stack + 6u);
}

bool Lufia2ResumeBattleTargetFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleTargetFrameHost *host) {
    const uint16_t stack = cpu->S;
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !BattleTargetFrameStackSupported(cpu, stack) || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag)
        return false;

    while (*pc == 0x81d466u && cpu->S == stack) {
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d466u, 0x81d472u))
            return true;
        if (*pc != 0x81d237u && *pc != 0x81d34bu)
            return false;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d237u, 0x81d444u))
            return true;
        if (*pc != 0x81d444u || cpu->S != stack)
            return false;
        const DirectFieldCallFlow queue = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x859ca9u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (queue == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (queue == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ecdbu &&
            cpu->S == stack - 6u && cpu->PB == 0x85u && cpu->DB == 0x97u &&
            !cpu->m_flag && !cpu->x_flag &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x859cacu &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) == 0x81d447u) {
            if (host->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x85ecefu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u))
                return false;
            static const DirectRomStep queue_return = {0x85ecefu, 0u, 0x6bu, 1u, 6u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &queue_return, 1u))
                return true;
            if (*pc != 0x859cadu || cpu->S != stack - 3u || cpu->Y > 0x5au || cpu->Y % 6u)
                return false;
            if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->display_hook) &&
                lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x859cadu, 0x859cbfu))
                return true;
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x859cbfu || cpu->S != stack - 3u || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u))
                return false;
            static const DirectRomStep staging_return = {0x859cbfu, 0u, 0x6bu, 1u, 6u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &staging_return, 1u))
                return true;
        } else if (queue != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
        if (*pc != 0x81d448u || cpu->S != stack)
            return false;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d448u, 0x81d459u))
            return true;
        if (*pc != 0x81d459u || cpu->S != stack)
            return false;
        const DirectFieldCallFlow draw = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x81d9d0u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (draw == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (draw != DIRECT_FIELD_CALL_NEXT || *pc != 0x81d45cu)
            return false;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d45cu, 0x81d462u))
            return true;
        if (*pc != 0x81d462u || cpu->S != stack)
            return false;
        const DirectFieldCallFlow frame = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x85ec81u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (frame == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (frame == DIRECT_FIELD_CALL_HANDOFF) {
            if (host->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 3u, 0x81d465u, 0x97u))
                return true;
            if (RunBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                    host->counter_hook))
                return true;
            if (*pc == 0x85ec9au && host->battle_input(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
        } else if (frame != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
    }
    return false;
}

static bool ResumeBattleTargetConfirmation(const BattleTargetCursorHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if ((stack != 0x1fd1u && stack != 0x1fd4u && stack != 0x1fd5u) ||
        !Lufia2BattleTargetNameFrameCaller(cpu, stack))
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x81d7bbu, 0x81d7bdu))
        return true;
    if (*pc != 0x81d7bdu || cpu->S != stack)
        return false;
    const DirectFieldCallFlow sound = timing->run_call(cpu, pc, 0x80953bu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (sound == DIRECT_FIELD_CALL_NEXT)
        cpu->PB = 0x81u;
    if (sound == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (sound != DIRECT_FIELD_CALL_NEXT || *pc != 0x81d7c1u || cpu->S != stack)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x81d7c1u, 0x81d7c5u))
        return true;
    while (*pc == 0x81d7c5u) {
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompTargetNameHookOwned) &&
            !Lufia2RunDirectBattleTargetNameByte(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x81d7cbu)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x81d7cbu, 0x81d7cdu))
        return true;
    if (*pc != 0x81d7cdu || cpu->S != stack || !host->display_upload)
        return false;
    if (host->display_upload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x81d7d1u || cpu->S != stack)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x81d7d1u, 0x81d8c2u))
        return true;
    if ((*pc != 0x81d876u && *pc != 0x81d8c1u) || cpu->S != stack + 3u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleTargetCursorHost *host) {
    const bool resume_text = *pc == 0x81d5e3u;
    const bool resume_marker = *pc == 0x81d603u;
    const uint16_t stack = cpu->S;
    const bool party_name = *pc == 0x81d5b8u && stack == 0x1fd3u;
    if (!Lufia2BattleTargetCursorResumeSite(*pc) || !cpu->ram ||
        cpu->PB != 0x81u || cpu->DB != 0x7eu || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (*pc == 0x81d7bbu)
        return ResumeBattleTargetConfirmation(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (resume_text || party_name) {
        if (resume_text && stack != 0x1fd2u)
            return false;
        if (!Lufia2BattleTargetNameFrameCaller(cpu, stack + 2u))
            return false;
    }
    if (resume_marker) {
        const uint16_t caller = Lufia2BattleTargetCursorFrameCaller(cpu, stack);
        const bool shallow = stack == 0x1fd1u && (caller == 0xcf2au || caller == 0xce60u);
        const bool deep = stack == 0x1fd5u && (caller == 0xce60u || caller == 0xd003u);
        if (!shallow && !deep)
            return false;
    } else {
        if (!resume_text && !party_name && stack != 0x1fcfu)
            return false;
        if (!resume_text && lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81d5b8u, 0x81d5e3u))
            return true;
        if (*pc != 0x81d5e3u)
            return false;
        const DirectFieldCallFlow text = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x808878u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, host->frame_opcode);
        if (text == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (text != DIRECT_FIELD_CALL_NEXT || *pc != 0x81d5e7u)
            return false;
        if (resume_text)
            cpu->PB = (uint8_t)(*pc >> 16);
    }
    while (*pc >= 0x81d5e7u && *pc < 0x81d635u) {
        const uint32_t site = *pc;
        if ((site == 0x81d5e7u || site == 0x81d603u || site == 0x81d623u) &&
            lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->cursor_hook)) {
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (site == 0x81d60eu && host->marker_hook &&
            lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->marker_hook)) {
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        uint32_t end = 0x81d635u;
        if (site < 0x81d603u)
            end = 0x81d603u;
        else if (site < 0x81d60eu)
            end = 0x81d60eu;
        else if (site < 0x81d623u)
            end = 0x81d623u;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, site, end))
            return true;
        if (*pc == 0x81d618u) {
            const DirectFieldCallFlow marker = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x81d948u, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (marker == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (marker != DIRECT_FIELD_CALL_NEXT)
                return false;
        }
        if (*pc == site)
            return false;
    }
    if (*pc != 0x81d635u || cpu->S != stack + (resume_marker ? 0u : 2u))
        return false;
    const DirectFieldCallFlow draw = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x81d9d0u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, host->frame_opcode);
    if (draw == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (draw != DIRECT_FIELD_CALL_NEXT || *pc != 0x81d638u || !cpu->m_flag)
        return false;
    if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->input_hook)) {
        static const DirectRomStep prepare[] = {
            {0x81d638u, 0xffu, 0xa9u, 2u, 2u},
            {0x81d63au, 0x0012f3u, 0x8fu, 4u, 5u},
            {0x81d63eu, 0x20u, 0xc2u, 2u, 3u},
        };
        if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                prepare, sizeof prepare / sizeof prepare[0]))
            return true;
    }
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (!host->display_upload)
        return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
    if (*pc != 0x81d640u)
        return false;
    if (host->display_upload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x81d644u)
        return false;
    if (host->display_upload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x81d648u || cpu->m_flag || cpu->x_flag)
        return false;
    if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->input_hook)) {
        static const DirectRomStep narrow = {0x81d648u, 0x20u, 0xe2u, 2u, 3u};
        if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &narrow, 1u))
            return true;
    }
    if (*pc != 0x81d64au || cpu->S < 3u)
        return false;
    const uint16_t frame_stack = cpu->S - 3u;
    const DirectFieldCallFlow frame = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, host->frame_opcode);
    if (frame == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (frame == DIRECT_FIELD_CALL_HANDOFF &&
        host->frame_upkeep(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, frame_stack, 0x81d64du, 0x7eu))
        return true;
    if (frame == DIRECT_FIELD_CALL_HANDOFF && host->counter_hook &&
        RunBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, host->counter_hook))
        return true;
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}
#endif
