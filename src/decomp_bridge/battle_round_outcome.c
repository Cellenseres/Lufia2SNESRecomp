#include "battle_round_outcome.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"
#include "native_wait.h"

bool Lufia2ResumeBattleFrameStatusIcons(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x85ec81u || stack < 0x1f08u || stack > 0x1ffcu ||
        !host->run_command_boundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85919cu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85919cu || cpu->S + 3u != stack ||
        !host->run_command_boundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x858850u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x858850u, 0x858905u))
        return true;
    if (*pc != 0x8588f1u || cpu->S + 6u != stack ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x85919fu ||
        !host->run_command_boundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x8591a0u || cpu->S + 3u != stack ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x85ec84u ||
        !host->run_command_boundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeBattleActionWaitBody(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t saved_return, uint8_t data_bank) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack, saved_return, data_bank))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2NativeCounterWaitHookOwned))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectBattleActionFinishWait(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const uint32_t saved_return = *pc + 3u;
    const uint8_t data_bank = cpu->DB;
    return host->run_command_boundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ec81u) &&
        ResumeBattleActionWaitBody(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, saved_return, data_bank);
}

static bool DirectBattleVictoryMusicSite(uint32_t site) {
    return (site >= 0x8093feu && site <= 0x80953au) ||
        (site >= 0x809911u && site <= 0x8099b1u) ||
        (site >= 0x8099fdu && site <= 0x809a33u);
}

static bool ContinueDirectBattleVictoryMusic(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint16_t presentation_stack) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x80940eu, 0x8099fdu, 2u}, {0x809411u, 0x809a0au, 2u},
        {0x809425u, 0x8095d2u, 3u}, {0x80943bu, 0x808e9du, 3u},
        {0x809479u, 0x8099fdu, 2u}, {0x80947cu, 0x809a0au, 2u},
        {0x809514u, 0x809911u, 3u}, {0x80951au, 0x8099fdu, 2u},
        {0x80951du, 0x809a0au, 2u}, {0x8099aeu, 0x809a0au, 2u},
    };
    const uint16_t sound_stack = presentation_stack - 22u;
    if (*pc != 0x809a0fu || cpu->S != sound_stack || cpu->PB != 0x80u ||
        cpu->DB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[sound_stack + 2u] != 0x36u || cpu->ram[sound_stack + 3u] != 0x95u ||
        Lufia2DecompStackLongReturn(cpu->ram + sound_stack + 7u) != 0x809424u ||
        Lufia2DecompStackLongReturn(cpu->ram + presentation_stack - 2u) != 0x818903u)
        return false;
    while (DirectBattleVictoryMusicSite(*pc)) {
        const uint32_t site = *pc;
        if (cpu->PB != 0x80u || cpu->S < sound_stack - 24u || cpu->S > presentation_stack - 3u)
            return false;
        if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->sound_hook_owned)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu || opcode == 0x6cu || opcode == 0x7cu || opcode == 0xdcu)
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            unsigned index = 0u;
            while (index < sizeof calls / sizeof calls[0] && calls[index].site != site)
                ++index;
            if (index == sizeof calls / sizeof calls[0])
                return false;
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, calls[index].target,
                calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
                Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = 0x80u;
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            continue;
        }
        if (opcode == 0x60u || opcode == 0x6bu) {
            const unsigned size = opcode == 0x60u ? 2u : 3u;
            if (cpu->S + size > presentation_stack || timing->owner_crossed(cpu->S + size))
                return false;
            const uint8_t *saved = cpu->ram + cpu->S + 1u;
            const uint32_t bank = opcode == 0x60u ? 0x800000u : (uint32_t)saved[2] << 16;
            const uint32_t landing = bank | (uint16_t)((saved[0] | (uint16_t)saved[1] << 8) + 1u);
            if (!DirectBattleVictoryMusicSite(landing) &&
                !(landing == 0x818904u && cpu->S == presentation_stack - 3u))
                return false;
        }
        DirectAccountedSpan span = NULL;
        if (site == 0x8094b0u || site == 0x8094deu)
            span = host->music_cache_span;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, span);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ContinueDirectBattleResultSetup(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    for (;;) {
        const uint32_t site = *pc;
        if ((site != 0x81b0bfu && site != 0x81b0c2u &&
             (site < 0x8188d5u || site >= 0x8188fau) && site != 0x8188feu) ||
            cpu->PB != 0x81u || !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        if (site == 0x8188e9u &&
            timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->tilemap_hook_owned)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x40u || opcode == 0x60u ||
            opcode == 0x6bu || opcode == 0xfcu || opcode == 0x6cu || opcode == 0x7cu || opcode == 0xdcu)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

bool Lufia2ResumeBattleRoundOutcome(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x81b0bbu || !cpu->ram || (stack != 0x1fbbu && stack != 0x1fd0u && stack != 0x1fd3u && stack != 0x1fd4u) ||
        cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81b088u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 4u);
    const bool established_frame = stack == 0x1fd0u && cpu->DB == 0x97u && caller == 0x81a966u;
    if (!established_frame && !Lufia2BattlePresentationFrameMatches(cpu, stack))
        return false;
    const DirectFieldCallFlow outcome = timing->run_call(cpu, pc, 0x8593b7u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (outcome == DIRECT_FIELD_CALL_NEXT && *pc == 0x81b0bfu)
        cpu->PB = 0x81u;
    if (outcome == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (outcome != DIRECT_FIELD_CALL_NEXT || *pc != 0x81b0bfu || cpu->S != stack)
        return false;
    if (ContinueDirectBattleResultSetup(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    const uint16_t presentation_stack = stack + 14u;
    if (*pc != 0x8188fau || cpu->S != presentation_stack || cpu->DB != 0x81u)
        return false;
    const DirectFieldCallFlow transition = timing->run_call(cpu, pc, 0x85e7bcu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (transition == DIRECT_FIELD_CALL_NEXT && *pc == 0x8188feu)
        cpu->PB = 0x81u;
    if (transition == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (transition != DIRECT_FIELD_CALL_NEXT || *pc != 0x8188feu || cpu->S != presentation_stack)
        return false;
    if (ContinueDirectBattleResultSetup(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x818900u || cpu->S != presentation_stack)
        return false;
    const DirectFieldCallFlow music = timing->run_call(cpu, pc, 0x8093feu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (music == DIRECT_FIELD_CALL_NEXT && *pc == 0x818904u)
        cpu->PB = 0x81u;
    if (music == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (music == DIRECT_FIELD_CALL_HANDOFF &&
        ContinueDirectBattleVictoryMusic(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, presentation_stack))
        return true;
    if (*pc != 0x818904u || cpu->S != presentation_stack)
        return false;
    const DirectFieldCallFlow results = timing->run_call(cpu, pc, 0x81d9e1u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (results == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (results != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x81d9e1u || cpu->S != presentation_stack - 2u ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || cpu->ram[presentation_stack - 1u] != 0x06u ||
        cpu->ram[presentation_stack] != 0x89u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81d9e1u, 0x81d9f4u))
        return true;
    return *pc == 0x81d9f4u && cpu->S == presentation_stack - 3u &&
        ResumeDirectBattleActionFinishWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeBattleActionFinish(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (!cpu->ram || stack > 0x1ff9u || cpu->PB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81b0a1u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != 0x81b088u)
        return false;
    const bool established_frame = stack == 0x1fcdu && cpu->DB == 0x97u;
    if (!established_frame && !Lufia2BattlePresentationFrameMatches(cpu, stack + 3u))
        return false;

    if (*pc == 0x81b196u) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81b196u, 0x81b198u))
            return true;
        if (*pc != 0x81b198u || cpu->m_flag)
            return false;
        const DirectFieldCallFlow status = timing->run_call(cpu, pc, 0x859bdau, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (status == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (status == DIRECT_FIELD_CALL_HANDOFF && (*pc == 0x85ecdbu || *pc == 0x85ecefu) &&
            cpu->S + 6u == stack &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x859bddu) {
            if (host->run_queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x85ecefu ||
                !host->run_command_boundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x6bu, 0u))
                return false;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
                timing->run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x859bdeu, 0x859bf0u))
                return true;
            if (*pc != 0x859bf0u || cpu->S + 3u != stack ||
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x81b19bu ||
                !host->run_command_boundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x6bu, 0u))
                return false;
        }
        if (*pc != 0x81b19cu || cpu->S != stack)
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
            timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x81b19cu, 0x81b19eu))
            return true;
        return *pc == 0x81b19eu && cpu->m_flag &&
            ResumeDirectBattleActionFinishWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }

    if (*pc != 0x81b1a2u || !host->run_command_boundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x81b0a2u, 0x81b0adu))
        return true;
    if (*pc != 0x81b0adu || cpu->S != stack + 3u)
        return false;
    const DirectFieldCallFlow render = timing->run_call(cpu, pc, 0x858a39u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (render == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (render != DIRECT_FIELD_CALL_NEXT || *pc != 0x81b0b1u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x81b0b1u, 0x81b0b7u))
        return true;
    return *pc == 0x81b0b7u && cpu->S == stack + 3u &&
        ResumeDirectBattleActionFinishWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool DirectBattleScriptResultSite(uint32_t site) {
    return (site >= 0x85b544u && site <= 0x85b54du) ||
        (site >= 0x85ccceu && site <= 0x85cce2u) ||
        (site >= 0x85c2c9u && site <= 0x85c305u) ||
        (site >= 0x85b45eu && site <= 0x85b482u) ||
        (site >= 0x85c4deu && site <= 0x85c4f0u) ||
        (site >= 0x81faedu && site <= 0x81faf4u) ||
        site == 0x81ab65u || site == 0x81ab69u ||
        site == 0x81b057u || site == 0x81b05au || site == 0x81b089u ||
        site == 0x81a830u || site == 0x81a831u;
}

static int RunDirectBattleScriptResultSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)opcode;
    return lufia2_direct_continuation_runtime.run_continuation(registers, cpu, pc, dynamic_epoch,
        write_epoch, true, budget, steps);
}

static bool ResumeDirectBattleScriptResult(const BattleCommandContinuation *command, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    if (*pc != 0x85b544u || cpu->S != 0x1fc4u || cpu->PB != 0x85u || cpu->DB != 0x85u ||
        !cpu->m_flag || cpu->x_flag || cpu->_flag_D)
        return false;
    while (DirectBattleScriptResultSite(*pc)) {
        const uint32_t site = *pc;
        if (site >= 0x85ccceu && site <= 0x85cce2u && command->owns_action_clear &&
            timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, command->owns_action_clear)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (site == 0x85c4e2u || site == 0x85c4ebu) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x85c168u, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = 0x85u;
            continue;
        }
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectBattleScriptResultSpan);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeBattlePresentationAfterMessage(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x81b08au || !cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x84u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81b088u)
        return false;
    while (*pc == 0x81b08au || (*pc >= 0x81afc4u && *pc <= 0x81afd8u) ||
           (*pc >= 0x81aff9u && *pc <= 0x81b001u)) {
        const uint32_t site = *pc;
        if (site == 0x81affdu) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x85e5c2u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = 0x81u;
            continue;
        }
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x60u && (cpu->S + 2u != stack || timing->owner_crossed(stack))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectBattleScriptResultSpan);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeBattleActionMessageReturn(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x859665u || !cpu->ram || stack < 0x1fb0u || stack > 0x1fd1u ||
        cpu->PB != 0x85u || cpu->DB != 0x85u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 9u) != 0x81b084u)
        return false;
    const DirectFieldCallFlow effect = timing->run_call(cpu, pc, 0x85aadcu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (effect == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (effect != DIRECT_FIELD_CALL_NEXT || *pc != 0x859669u || cpu->S != stack)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x859669u, 0x859670u))
        return true;
    if (*pc != 0x859670u || cpu->S != stack + 8u ||
        !Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x6bu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x81b085u || cpu->S != stack + 11u || !cpu->m_flag || cpu->x_flag)
        return false;
    const DirectFieldCallFlow presentation = timing->run_call(cpu, pc, 0x81b08au, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (presentation == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (presentation == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x81b08au &&
        ResumeBattlePresentationAfterMessage(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (presentation != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ec81u)
        return false;
    if (cpu->DB == 0x7eu && (cpu->S + 1u == stack || cpu->S + 2u == stack))
        return ResumeBattleActionWaitBody(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, cpu->S, 0x818a5bu, 0x7eu);
    if (cpu->S + 13u == stack && cpu->DB == 0x97u) {
        const uint32_t saved_return = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
        if (Lufia2BattleAnimationWaitCaller(cpu, cpu->S + 3u, saved_return + 1u))
            return ResumeBattleActionWaitBody(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, cpu->S, saved_return, 0x97u);
    }
    return cpu->S + 13u == stack && cpu->DB == 0x84u &&
        ResumeBattleActionWaitBody(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, cpu->S, 0x85e7bau, 0x84u);
}

bool Lufia2RunBattleResultScheduler(const BattleResultSchedulerHost *host, uint32_t entry, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (entry != 0x85ec9au) {
        return entry >= 0x808eefu && entry <= 0x808f92u &&
            (*pc == 0x8195eau || *pc == 0x819628u) &&
            Lufia2ResumeBattlePreparedCommand(host->prepared_display, cpu, pc, steps,
                write_epoch, dynamic_epoch, result);
    }

    if (*pc == 0x859665u && ResumeBattleActionMessageReturn(host->result, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x818c51u && host->resume_display_mode &&
        host->resume_display_mode(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x818befu &&
        Lufia2ResumeBattleDisplaySpriteUpload(host->sprite_upload, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x818bd6u &&
        Lufia2ResumeBattleDisplayCleanup(host->sprite_upload, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x81b0bbu) {
        const bool nested_script = cpu->S == 0x1fbbu;
        if (Lufia2ResumeBattleRoundOutcome(host->result, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81b0c1u &&
            Lufia2ResumeBattleCommandPhase(host->command, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (nested_script && *pc == 0x85b544u && ResumeDirectBattleScriptResult(host->command, cpu, pc,
                steps, write_epoch, dynamic_epoch, result))
            return true;
    }
    if (*pc == 0x81892eu &&
        Lufia2ResumeBattleCommandPhase(host->command, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x81ab0cu &&
        Lufia2ResumeBattleCommandPhase(host->command, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((*pc == 0x81b196u || *pc == 0x81b1a2u) &&
        Lufia2ResumeBattleActionFinish(host->result, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (host->resume_display_command && *pc == 0x81958fu &&
        Lufia2ResumeBattleDisplayCommand(host->prepared_display, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if ((*pc == 0x8195c2u || *pc == 0x819602u) &&
        Lufia2ResumeBattlePreparedCommand(host->prepared_display, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return Lufia2BattleResultEntry(*pc) &&
        Lufia2ResumeBattleResult(host->result, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
