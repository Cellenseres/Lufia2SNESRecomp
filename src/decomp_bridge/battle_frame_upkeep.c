#include "battle_frame_upkeep.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_upkeep_owner.h"
#include "battle_result_continuation.h"
#include "boundary_opcode.h"
#include "native_rom_control.h"

bool Lufia2ResumeBattleFrameUpkeep(const BattleFrameUpkeepHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address, uint8_t data_bank) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!cpu->ram || *pc < 0x85ec81u || *pc > 0x85ec8fu || cpu->S != stack ||
        cpu->PB != 0x85u || cpu->DB != data_bank || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != return_address)
        return false;
    while (*pc >= 0x85ec81u && *pc <= 0x85ec8fu) {
        const uint32_t site = *pc;
        if (host->resume_owner && Lufia2DecompBattleUpkeepEntry(site)) {
            if (host->resume_owner(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != site)
                continue;
        }
        if (host->resume_status_icons && site == 0x85ec81u && data_bank == 0x81u &&
            (return_address == 0x8195c1u || return_address == 0x8195f5u ||
             return_address == 0x819601u || return_address == 0x819633u)) {
            if (host->resume_status_icons(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x85ec85u)
                continue;
            if (*pc != site)
                return false;
        }
        if (site == 0x85ec81u || site == 0x85ec8bu) {
            const uint32_t target = site == 0x85ec81u ? 0x85919cu : 0x81b5c4u;
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
        } else {
            if (host->decision_owned && (site == 0x85ec85u || site == 0x85ec8fu) &&
                timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->decision_owned)) {
                if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
            const uint32_t end = site < 0x85ec8bu ? 0x85ec8bu : 0x85ec94u;
            if (timing->run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, site, end))
                return true;
            if (*pc == site)
                return false;
        }
    }
    return false;
}

static bool ResumeBattleLoopWait(const BattleFrameLoopHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address, uint8_t data_bank) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack, return_address, data_bank))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->counter_owned))
            break;
    }
    return *pc == 0x85ec9au && host->resume_scheduler(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeBattlePartyFrameWait(const BattleFrameLoopHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x85ec81u || stack != 0x1fd5u || !cpu->ram || cpu->DB != 0x97u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81ccebu ||
        cpu->ram[stack + 4u] != 0xbfu || cpu->ram[stack + 5u] != 0xcau ||
        timing->owner_crossed(stack + 5u))
        return false;
    return ResumeBattleLoopWait(host, cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch,
        result, stack, 0x81ccebu, 0x97u);
}

static bool ResumeBattleEnemyInsertionQueue(const BattleFrameLoopHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t action_stack) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x85ecdbu || !host->queue_rows || cpu->S + 20u != action_stack ||
        cpu->PB != 0x85u || cpu->DB != 0x97u || cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859d92u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != 0x85e4eau)
        return false;
    if (host->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x85ecefu || !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x859d93u, 0x859da5u))
        return true;
    if (*pc != 0x859da5u || !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x85e4ebu, 0x85e4edu))
        return true;
    if (*pc != 0x85e4edu)
        return false;
    const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return frame == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeBattleLoopWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, action_stack - 17u, 0x85e4f0u, 0x97u);
}

static bool ResumeBattleEnemyInsertionAfterCountdown(const BattleFrameLoopHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t action_stack = cpu->S;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x81ace9u, 0x81acedu))
        return true;
    if (*pc != 0x81acedu)
        return false;
    const DirectFieldCallFlow insertion = timing->run_call(cpu, pc, 0x85e412u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (insertion == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (insertion != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (*pc == 0x85ec81u && cpu->S + 17u == action_stack)
        return ResumeBattleLoopWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, cpu->S, 0x85e4f0u, 0x97u);
    return ResumeBattleEnemyInsertionQueue(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, action_stack);
}

bool Lufia2ResumeBattlePreparedFrames(const BattleFrameLoopHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const bool animation_return = *pc == 0x81b001u;
    if (animation_return && (!cpu->ram || (cpu->S != 0x1fd4u && cpu->S != 0x1fd8u) ||
            cpu->ram[cpu->S + 1u] != 0xd3u || cpu->ram[cpu->S + 2u] != 0xacu))
        return false;
    const uint16_t stack = cpu->S + (animation_return ? 1u : 0u);
    const long cap = timing->step_cap();
    const uint32_t resume = animation_return ? 0x81ace5u : *pc;
    const uint32_t preload = resume - 15u;
    const uint32_t rebuild_call = preload + 1u;
    const uint32_t rebuild_return = rebuild_call + 4u;
    const uint32_t frame_call = resume - 4u;
    const bool standard_frame = resume == 0x81ac6bu || stack == 0x1fd5u;
    const bool nested_message_frame = stack == 0x1fd9u && cpu->ram &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 6u) == 0xc3892du;
    if (!Lufia2BattleRenderCountdownSite(resume) || (!standard_frame && !nested_message_frame) ||
        cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || timing->owner_crossed(stack + 1u) ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 2u) != 0x81a82fu)
        return false;
    if (animation_return) {
        if (!Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x81acd4u || cpu->S != stack + 1u)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x81acd4u, rebuild_call))
            return true;
    }
    while ((*pc == resume || *pc == rebuild_call) && cpu->S == stack) {
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, preload, resume + 4u))
            return true;
        if (*pc == 0x81ad3au && cpu->S == stack + 1u &&
            Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x6bu)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            return Lufia2ResumeBattleActionOwnerReturn(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        }
        if (*pc == 0x81ace9u && cpu->S == stack + 1u)
            return ResumeBattleEnemyInsertionAfterCountdown(host, cpu, pc, steps, cap, write_epoch,
                dynamic_epoch, result);
        if (*pc != rebuild_call || cpu->S != stack)
            return false;
        const DirectFieldCallFlow rebuild = timing->run_call(cpu, pc, 0x858a2fu, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (rebuild == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (rebuild != DIRECT_FIELD_CALL_NEXT || *pc != rebuild_return)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, rebuild_return, frame_call))
            return true;
        if (*pc != frame_call || cpu->S != stack)
            return false;
        const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x85ec81u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (frame == DIRECT_FIELD_CALL_HANDOFF)
            return ResumeBattleLoopWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, stack - 3u, resume - 1u, 0x97u);
        if (frame != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    return false;
}

bool Lufia2BattleFadeCallerMatches(const CpuState *cpu, uint16_t stack, bool dimming) {
    if (!cpu->ram || (stack != 0x1fdbu && stack != 0x1fdeu && stack != 0x1fdfu) ||
        (cpu->DB != 0x97u && (dimming || cpu->DB != 0x81u)))
        return false;
    const uint16_t caller = dimming ? 0x81d0u : 0x8795u;
    if (cpu->ram[stack + 2u] != (uint8_t)caller || cpu->ram[stack + 3u] != (uint8_t)(caller >> 8))
        return false;
    if (stack == 0x1fdbu && (dimming || cpu->DB == 0x81u))
        return true;
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + stack + 4u);
    const uint32_t expected = dimming ? 0x8851u : 0x8863u;
    return parent == expected || parent == (0xc10000u | expected);
}

bool Lufia2ResumeBattleFadeFrame(const BattleFrameLoopHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const bool dimming = *pc == 0x81c355u;
    const uint8_t data_bank = cpu->DB;
    const uint32_t begin = dimming ? 0x81c347u : 0x81c323u;
    const uint32_t continuation = *pc;
    const uint32_t draw_site = dimming ? 0x81c348u : 0x81c327u;
    const uint32_t wait_site = dimming ? 0x81c351u : 0x81c330u;
    const uint32_t return_site = dimming ? 0x81c35eu : 0x81c338u;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();

    while (*pc == continuation && cpu->PB == 0x81u && cpu->DB == data_bank &&
           cpu->S == stack && cpu->m_flag && !cpu->x_flag &&
           !cpu->D && !cpu->_flag_D && Lufia2BattleFadeCallerMatches(cpu, stack, dimming)) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, begin, return_site))
            return true;
        if (*pc == return_site && cpu->S == stack + 1u &&
            !timing->owner_crossed(cpu->S + 2u) &&
            timing->boundary_ready(cpu, return_site, 1u, *steps, cap)) {
            Interp816 registers = timing->make_registers(cpu, return_site);
            uint8_t opcode;
            if (BoundarySkipsInstruction(&registers) ||
                !timing->find_opcode(cpu, return_site, &opcode) || opcode != 0x60u)
                return false;
            timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, NULL);
            return timing->finish_wait(cpu, *pc, *steps, cap, result);
        }
        if (*pc != draw_site || cpu->S != stack)
            return false;
        const DirectFieldCallFlow drawn = timing->run_call(cpu, pc, 0x81d9d0u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (drawn == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != draw_site + 3u || !cpu->m_flag)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, draw_site + 3u, wait_site))
            return true;
        if (*pc != wait_site || cpu->S != stack)
            return false;
        const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x85ec81u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (frame == DIRECT_FIELD_CALL_HANDOFF) {
            if (ResumeBattleLoopWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 3u, wait_site + 3u, data_bank))
                return true;
        } else if (frame != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
    }
    return false;
}
#endif
