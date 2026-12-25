#include "battle_result_continuation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_counter_continuation.h"
#include "boundary_opcode.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_wait.h"

bool Lufia2RunBattleResultReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t site = *pc;
    const unsigned frame_size = opcode == 0x6bu ? 3u : 2u;
    if (timing->owner_crossed(cpu->S + frame_size) ||
        !timing->boundary_ready(cpu, site, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, opcode, 1u, &offset))
        return false;
    timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return true;
}

static bool ResumeDirectBattleResultCycle(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool BattleAnimationBank84CallerMatches(const CpuState *cpu, uint16_t exit_stack) {
    if (cpu->DB != 0x84u || (exit_stack != 0x1fc4u && exit_stack != 0x1fc5u))
        return false;
    return cpu->ram[exit_stack + 9u] == 0x84u && cpu->ram[exit_stack + 10u] == 0x24u &&
        Lufia2DecompStackLongReturn(cpu->ram + exit_stack + 11u) == 0x81b000u &&
        !lufia2_direct_continuation_runtime.owner_crossed(exit_stack + 13u);
}

static bool ResumeBattleActionPresentationAfterAnimation(const BattleResultHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x81b001u ||
        cpu->ram[cpu->S + 1u] != 0x8cu || cpu->ram[cpu->S + 2u] != 0xb0u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81b08du, 0x81b094u))
        return true;
    if (*pc != 0x81b094u || cpu->S != stack + 2u)
        return false;
    const DirectFieldCallFlow action = timing->run_call(cpu, pc, 0x81b139u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (action == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (action != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ec81u || cpu->S != stack - 8u)
        return false;
    if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 8u, 0x818a5bu, 0x7eu))
        return true;
    return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        Lufia2NativeCounterWaitHookOwned);
}

static bool ResumeDirectBattleAnimationExit(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (!cpu->ram || cpu->PB != 0x85u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const bool standard = cpu->DB == 0x97u && (stack == 0x1fc1u || stack == 0x1fc5u);
    const bool in_bank_84 = BattleAnimationBank84CallerMatches(cpu, stack);
    if ((!standard && !in_bank_84) ||
        cpu->ram[stack + 1u] != 0x92u || cpu->ram[stack + 2u] != 0xe7u)
        return false;
    if (!Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x85e793u, 0x85e79au))
        return true;
    if (*pc != 0x85e79au || cpu->S != stack + 10u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x81b000u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return cpu->S == stack + 13u && ResumeBattleActionPresentationAfterAnimation(host, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectBattleAnimationInput(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (!cpu->ram || cpu->PB != 0x85u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const bool standard = cpu->DB == 0x97u && (stack == 0x1fbeu || stack == 0x1fc2u);
    bool in_bank_84 = false;
    if (BattleAnimationBank84CallerMatches(cpu, stack + 3u)) {
        const uint8_t *saved = cpu->ram + stack;
        const uint16_t caller = saved[4] | (uint16_t)saved[5] << 8;
        in_bank_84 = caller == 0xe77du || caller == 0xe784u || caller == 0xe78bu;
    }
    if ((!standard && !in_bank_84) ||
        cpu->ram[stack + 1u] != 0xa0u || cpu->ram[stack + 2u] != 0xe7u)
        return false;
    if (!Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85e7a1u)
        return false;
    while (*pc != 0x85e7adu) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x85e77eu, 0x85e7adu))
            return true;
        if (*pc == 0x85e7adu)
            break;
        if (*pc == 0x85e7a5u && cpu->S == stack + 3u) {
            const uint8_t *saved = cpu->ram + cpu->S + 1u;
            const uint16_t caller = saved[0] | (uint16_t)saved[1] << 8;
            if ((caller != 0xe77du && caller != 0xe784u && caller != 0xe78bu) ||
                !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
                return false;
        } else {
            const uint32_t site = *pc;
            const bool inner_call = site == 0x85e79eu;
            const bool repeat_call = site == 0x85e782u || site == 0x85e789u;
            if ((!inner_call && !repeat_call && site != 0x85e790u) ||
                cpu->S != stack + (inner_call ? 2u : 5u) ||
                !timing->boundary_ready(cpu, site, 3u, *steps, cap))
                return false;
            Interp816 registers = timing->make_registers(cpu, site);
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x20u, 3u, &offset);
            if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, (repeat_call ? 0x9bu : 0xa6u)) ||
                Lufia2CodeByteDiffers(cart, offset + 2u, 0xe7u) || BoundarySkipsInstruction(&registers))
                return false;
            timing->run_accounted_span(cpu, &registers, pc, 0x20u, steps, cap, write_epoch, dynamic_epoch, NULL);
        }
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x85e7adu || (cpu->S != stack && cpu->S != stack + 3u))
        return false;
    const DirectFieldCallFlow sprites = timing->run_call(cpu, pc, 0x858a2fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (sprites == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (sprites != DIRECT_FIELD_CALL_NEXT || *pc != 0x85e7b1u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x85e7b1u, 0x85e7b7u))
        return true;
    if (*pc != 0x85e7b7u)
        return false;
    const uint8_t data_bank = cpu->DB;
    const DirectFieldCallFlow upkeep = timing->run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (upkeep == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (upkeep != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, cpu->S, 0x85e7bau, data_bank))
        return true;
    return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        Lufia2NativeCounterWaitHookOwned);
}

static bool ResumeDirectBattleResultWindowUpload(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t parent_stack) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc < 0x85ecdbu || *pc > 0x85ecefu || cpu->S > parent_stack ||
        cpu->S < parent_stack - 12u || cpu->DB != 0x7eu || cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859c0bu)
        return false;
    const uint16_t upload_stack = cpu->S;
    const uint32_t upload_caller = Lufia2DecompStackLongReturn(cpu->ram + upload_stack + 4u);
    if (upload_caller != 0x81de50u && upload_caller != 0x81de87u)
        return false;
    if (host->run_queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x85ecefu || !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x859c0cu)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x859c0cu, 0x859c1eu))
        return true;
    if (*pc != 0x859c1eu || !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == 0x81de88u && cpu->S == upload_stack + 6u)
        return ResumeDirectBattleResultCycle(host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
    if (*pc != 0x81de51u || cpu->S != parent_stack - 3u || cpu->ram[cpu->S + 1u] != 0x81u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de51u, 0x81de54u))
        return true;
    if (*pc != 0x81de54u || cpu->S != parent_stack - 2u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x60u))
        return false;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectBattleResultWindowLine(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t parent_stack = cpu->S;
    const DirectFieldCallFlow drawn = timing->run_call(cpu, pc, 0x81dde7u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (drawn == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return drawn == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeDirectBattleResultWindowUpload(host, cpu, pc, steps, cap, write_epoch,
            dynamic_epoch, result, parent_stack);
}

static bool ResumeDirectBattleResultCycle(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const bool start = *pc == 0x81de88u;
    const uint16_t stack = cpu->S - start;
    const long cap = timing->step_cap();
    if ((!start && *pc != 0x81de93u) || !cpu->ram || stack < 0x1fd1u || stack > 0x1fd9u ||
        cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        cpu->m_flag == start || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 2u) != 0x81de0du)
        return false;

    if (start && !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompBattleResultHookOwned) &&
        timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de88u, 0x81de8eu))
        return true;
    if (*pc == 0x81de95u && cpu->S == stack + 1u &&
        !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleResultHookOwned) &&
        timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de95u, 0x81de9du))
        return true;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;

    while ((*pc == 0x81de93u && cpu->S == stack) ||
           (*pc == 0x81de8eu && cpu->S == stack + 1u)) {
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleResultHookOwned) &&
            timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81de93u, 0x81de95u))
            return true;
        if (*pc == 0x81de95u &&
            !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleResultHookOwned) &&
            timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81de95u, 0x81de9du))
            return true;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x81de8eu || cpu->S != stack + 1u)
            break;
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleResultHookOwned) &&
            timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81de8eu, 0x81de8fu))
            return true;
        if (*pc != 0x81de8fu || cpu->S != stack)
            return false;
        const DirectFieldCallFlow upkeep = timing->run_call(cpu, pc, 0x85ec81u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (upkeep == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (upkeep == DIRECT_FIELD_CALL_HANDOFF) {
            if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 3u, 0x81de92u, 0x7eu))
                return true;
            return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                Lufia2NativeCounterWaitHookOwned);
        }
        if (upkeep != DIRECT_FIELD_CALL_NEXT)
            return false;
        cpu->PB = 0x81u;
    }
    if (*pc != 0x81de9du || cpu->S != stack + 1u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x81de0eu || cpu->S != stack + 3u || cpu->DB != 0x7eu)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de0eu, 0x81de4du))
        return true;
    if (*pc != 0x81de4du || cpu->S != stack + 3u)
        return false;
    const DirectFieldCallFlow upload = timing->run_call(cpu, pc, 0x859c08u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (upload == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (upload == DIRECT_FIELD_CALL_HANDOFF) {
        if (*pc == 0x85ecdbu && cpu->S == stack - 3u &&
            host->run_queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x85ecefu && cpu->S == stack - 3u) {
            if (!host->run_command_boundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x6bu, 0u))
                return false;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
        if (*pc != 0x859c0cu || cpu->S != stack)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x859c0cu, 0x859c1eu))
            return true;
        if (*pc != 0x859c1eu || cpu->S != stack ||
            !host->run_command_boundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x6bu, 0u))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    } else if (upload != DIRECT_FIELD_CALL_NEXT) {
        return false;
    }
    if (*pc != 0x81de51u || cpu->S != stack + 3u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81de51u, 0x81de54u))
        return true;
    if (*pc != 0x81de54u || cpu->S != stack + 4u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const DirectFieldCallFlow wait = timing->run_call(cpu, pc, 0x81de9eu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (wait == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (wait != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack + 1u, 0x81dea1u, cpu->DB))
        return true;
    return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        Lufia2NativeCounterWaitHookOwned);
}

static bool ResumeDirectBattleResultExit(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x81dea8u || !cpu->ram || stack != 0x1fd9u ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x62u || cpu->ram[stack + 2u] != 0xddu ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 3u) != 0x890681u ||
        cpu->ram[stack + 6u] != 0x54u || cpu->ram[stack + 7u] != 0x88u)
        return false;

    if (!Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x81dd63u || cpu->S != stack + 2u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81dd63u, 0x81dd7eu))
        return true;
    if (*pc != 0x81dd7eu || cpu->S != stack + 3u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x818907u || cpu->S != stack + 5u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818907u, 0x818909u))
        return true;
    if (*pc != 0x818909u || cpu->S != stack + 5u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x818855u || cpu->S != stack + 7u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818855u, 0x818859u))
        return true;

    static const struct { uint32_t site, target; uint8_t size; } calls[] = {
        {0x818859u, 0x85edbbu, 3u}, {0x81885du, 0x85eea1u, 3u},
        {0x818861u, 0x81876bu, 2u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (*pc != calls[index].site)
            return false;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, calls[index].target,
            calls[index].size, steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && calls[index].site == 0x818861u &&
            *pc == 0x85ec81u && cpu->S == stack - 1u && cpu->DB == 0x81u &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x81c333u) {
            if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 1u, 0x81c333u, 0x81u))
                return true;
            return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                Lufia2NativeCounterWaitHookOwned);
        }
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    return false;
}

static bool ResumeDirectBattleResultWindow(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (!cpu->ram || stack < 0x1fd5u || stack > 0x1fddu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const uint16_t caller = cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8;
    const bool item_list = stack == 0x1fd5u && caller >= 0xdb55u && caller <= 0xdbb7u &&
        (caller - 0xdb55u) % 14u == 0u;
    const bool two_lines = stack == 0x1fd7u && caller == 0xdbebu;
    const bool followup = caller == 0xda9fu || caller == 0xdabau;
    const bool short_result = stack >= 0x1fd9u && (caller == 0xda96u || followup);
    const unsigned root_offset = item_list ? 7u : two_lines ? 5u : 3u;
    if ((!item_list && !two_lines && !short_result) ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + root_offset) != 0x890681u)
        return false;
    if (!Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != (0x810001u + caller) || cpu->S != stack + 2u)
        return false;
    const uint32_t fixed_draw = two_lines ? 0x81dd57u : followup ? 0x81dac0u : 0x81da9au;
    const uint32_t list_end = 0x81dbb8u;
    const uint32_t draw_begin = two_lines ? 0x81dac6u : *pc;
    const uint16_t parent_stack = two_lines ? stack + 4u : stack + 2u;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, draw_begin, item_list ? list_end : fixed_draw))
        return true;
    const bool list_complete = item_list && *pc == list_end && cpu->S == parent_stack;
    if (!list_complete) {
        if (item_list && (*pc < 0x81db5eu || *pc >= list_end || (*pc - 0x81db5eu) % 14u != 0u))
            return false;
        const uint32_t draw_site = item_list ? *pc : fixed_draw;
        if (*pc != draw_site || cpu->S != parent_stack)
            return false;
        if (RunDirectBattleResultWindowLine(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != draw_site + 3u || cpu->S != parent_stack)
            return false;
    }
    if (two_lines) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81dd5au, 0x81dd5du))
            return true;
        if (*pc != 0x81dd5du || cpu->S != parent_stack)
            return false;
        if (RunDirectBattleResultWindowLine(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x81dd60u || cpu->S != parent_stack)
            return false;
    }
    uint16_t scan_stack = parent_stack;
    if (list_complete) {
        scan_stack += 4u;
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81db2fu, 0x81dbbdu))
            return true;
    }
    if (followup || list_complete) {
        if (followup && timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81dac3u, 0x81db3bu))
            return true;
        if (*pc != 0x81db3bu || cpu->S != scan_stack - 4u)
            return false;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x81f7cau, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x81db3eu)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81db3eu, 0x81dbe6u))
            return true;
        uint32_t line_site = 0x81dbe6u;
        uint16_t line_stack = scan_stack - 2u;
        if (*pc == 0x81db49u) {
            line_stack = cpu->S;
            if (line_stack != scan_stack && line_stack != scan_stack - 4u)
                return false;
            const DirectFieldCallFlow sound = timing->run_call(cpu, pc, 0x80953bu, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (sound == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = 0x81u;
            if (sound == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (sound != DIRECT_FIELD_CALL_NEXT || *pc != 0x81db4du)
                return false;
            line_site = 0x81db50u;
            if (timing->run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x81db4du, line_site))
                return true;
        }
        if (*pc != line_site || cpu->S != line_stack)
            return false;
        if (RunDirectBattleResultWindowLine(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != line_site + 3u || cpu->S != line_stack)
            return false;
    }
    const uint16_t wait_stack = cpu->S - 5u;
    const DirectFieldCallFlow wait = timing->run_call(cpu, pc, 0x81de9eu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (wait == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (wait != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, wait_stack, 0x81dea1u, cpu->DB))
        return true;
    return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        Lufia2NativeCounterWaitHookOwned);
}

static bool ResumeBattleAnimationFrameBody(const BattleResultHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, bool draw_sprites) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t child = draw_sprites ? 0x85e670u : 0x85e709u;
    if (draw_sprites) {
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, child, 0x85e677u))
            return true;
        if (*pc != 0x85e677u)
            return false;
        const DirectFieldCallFlow sprites = timing->run_call(cpu, pc, 0x858a2fu, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (sprites == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (sprites != DIRECT_FIELD_CALL_NEXT || *pc != 0x85e67bu)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x85e67bu, 0x85e681u))
            return true;
    }
    const uint32_t frame = draw_sprites ? 0x85e681u : 0x85e709u;
    if (*pc != frame || cpu->S != stack ||
        !host->run_command_boundary(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x22u, 0x85ec81u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, stack - 3u, frame + 3u, 0x97u) ||
        FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2NativeCounterWaitHookOwned);
}

typedef struct DeepBattleAnimationStage {
    uint32_t entry;
    uint32_t effect_call;
    uint32_t effect;
    uint32_t wait_call;
    bool draw_sprites;
    bool repeat;
} DeepBattleAnimationStage;

static bool ResumeDeepBattleAnimationTail(const BattleResultHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const DeepBattleAnimationStage stages[] = {
        {0x85e648u, 0u, 0u, 0x85e64cu, true, true},
        {0x85e64fu, 0u, 0u, 0x85e653u, true, true},
        {0x85e656u, 0u, 0u, 0x85e65au, true, false},
        {0x85e6d1u, 0x85e6d1u, 0x81b9afu, 0x85e6d9u, false, true},
        {0x85e6dcu, 0x85e6e0u, 0x81b336u, 0x85e6e8u, false, true},
        {0x85e6ebu, 0x85e6ebu, 0x81b9afu, 0x85e6f3u, false, false},
    };
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const DeepBattleAnimationStage *stage = NULL;
    for (size_t index = 0u; index < sizeof stages / sizeof stages[0]; ++index) {
        if (stages[index].entry == *pc) {
            stage = &stages[index];
            break;
        }
    }
    if (!stage)
        return false;

    if (stage->effect) {
        if (*pc != stage->effect_call && timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, stage->entry, stage->effect_call))
            return true;
        if (*pc != stage->effect_call || cpu->S != stack)
            return false;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, stage->effect, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT || *pc != stage->effect_call + 4u)
            return false;
        cpu->PB = 0x85u;
    }

    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, *pc, stage->wait_call))
        return true;
    const uint32_t frame = stage->draw_sprites ? 0x85e670u : 0x85e709u;
    const uint32_t setup = stage->draw_sprites ? 0x85e665u : 0x85e6feu;
    if (*pc != stage->wait_call || cpu->S != stack ||
        !host->run_command_boundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x20u, stage->repeat ? setup : frame))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;

    const uint16_t child_stack = stack - 2u;
    if (!stage->repeat)
        return *pc == frame && cpu->S == child_stack &&
            ResumeBattleAnimationFrameBody(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, child_stack, stage->draw_sprites);
    const uint32_t frame_call = setup + 3u;
    if (*pc != setup || cpu->S != child_stack)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, setup, frame_call))
        return true;
    if (*pc != frame_call || cpu->S != child_stack - 1u ||
        !host->run_command_boundary(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x20u, frame))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return *pc == frame && cpu->S == child_stack - 3u &&
        ResumeBattleAnimationFrameBody(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, child_stack - 3u, stage->draw_sprites);
}

static bool ResumeBattleAnimationCountdown(const BattleResultHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const bool draw_sprites = *pc == 0x85e685u;
    const uint16_t caller = Lufia2BattleAnimationWaitCaller(cpu, stack, *pc);
    if (!caller || cpu->PB != 0x85u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        timing->owner_crossed(stack + 5u))
        return false;

    const long cap = timing->step_cap();
    if (!Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;

    const uint16_t repeat_caller = draw_sprites ? 0xe66au : 0xe703u;
    if (caller != repeat_caller) {
        const uint32_t end = 0x850000u | (caller + 8u);
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, *pc, end))
            return true;
        return *pc == end &&
            Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x6bu) &&
            timing->finish_wait(cpu, *pc, *steps, cap, result);
    }

    const uint32_t repeat = draw_sprites ? 0x85e667u : 0x85e700u;
    const uint32_t repeat_end = repeat + 8u;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, repeat, repeat_end))
        return true;
    if (*pc == repeat_end && cpu->S == stack + 3u &&
        Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x60u)) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        return stack == 0x1fbeu && ResumeDeepBattleAnimationTail(host, cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result);
    }
    const uint32_t child = repeat + 9u;
    if (*pc != repeat + 1u || cpu->S != stack + 2u ||
        !host->run_command_boundary(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x20u, child))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != child || cpu->S != stack)
        return false;

    return ResumeBattleAnimationFrameBody(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, stack, draw_sprites);
}

bool Lufia2ResumeBattleResult(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc == 0x85e685u || *pc == 0x85e70du) &&
        ResumeBattleAnimationCountdown(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x81b001u) {
        const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
        return cpu->PB == 0x81u && cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
            cpu->S <= 0x1fd2u && Lufia2BattlePresentationFrameMatches(cpu, cpu->S + 2u) &&
            ResumeBattleActionPresentationAfterAnimation(host, cpu, pc, steps, timing->step_cap(),
                write_epoch, dynamic_epoch, result);
    }
    if (*pc == 0x85e7bbu &&
        (ResumeDirectBattleAnimationExit(host, cpu, pc, steps, write_epoch, dynamic_epoch, result) ||
         (*pc == 0x85e7bbu &&
          ResumeDirectBattleAnimationInput(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))))
        return true;
    if (*pc == 0x81de93u &&
        ResumeDirectBattleResultCycle(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x81dea8u &&
        ResumeDirectBattleResultWindow(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return *pc == 0x81dea8u &&
        ResumeDirectBattleResultExit(host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

bool Lufia2BattlePresentationFrameMatches(const CpuState *cpu, uint16_t stack) {
    if (cpu->ram && stack == 0x1fbbu && cpu->DB == 0x85u)
        return Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x81b088u &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) == 0x81afc2u &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 7u) == 0x85b543u;
    if (!cpu->ram || (stack != 0x1fd0u && stack != 0x1fd3u && stack != 0x1fd4u) ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81b088u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 7u) != 0x81a82fu ||
        cpu->ram[stack + 10u] != 0x97u ||
        cpu->ram[stack + 11u] != 0x2du || cpu->ram[stack + 12u] != 0x89u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 4u);
    if (cpu->DB == 0x84u)
        return stack != 0x1fd0u && caller == 0x81ab68u;
    if (cpu->DB != 0x97u)
        return false;
    switch (caller) {
    case 0x81a966u:
    case 0x81a9ebu:
    case 0x81ab0au:
        return true;
    case 0x81aa71u:
        return stack != 0x1fd3u;
    case 0x81ad8au:
        return stack != 0x1fd4u;
    default:
        return false;
    }
}

bool Lufia2ResumeBattlePresentationReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !Lufia2BattlePresentationFrameMatches(cpu, cpu->S))
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u);
    const uint32_t returns[] = {0x81b0c1u, 0x81b089u, caller + 1u};
    for (unsigned index = 0u; index < sizeof returns / sizeof returns[0]; ++index) {
        if (*pc != returns[index] || !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x6bu))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return Lufia2ResumeBattleActionOwnerReturn(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeBattleActionOwnerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x81a830u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81a830u, 0x81a831u))
        return true;
    if (*pc != 0x81a831u || !Lufia2RunBattleResultReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x60u))
        return false;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}
#endif
