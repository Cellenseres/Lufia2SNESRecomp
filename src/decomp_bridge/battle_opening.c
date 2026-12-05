#include "battle_opening.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_prepared_display.h"
#include "boundary_opcode.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_wait.h"

static bool BattleOpeningCallerMatches(const CpuState *cpu, uint16_t stack, uint16_t caller) {
    return cpu->ram && cpu->PB == 0x81u && cpu->m_flag && !cpu->x_flag &&
        !cpu->D && !cpu->_flag_D &&
        (cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8) == caller &&
        !lufia2_direct_continuation_runtime.owner_crossed(stack + 2u);
}

static bool BattleSetupNestedCallerMatches(const CpuState *cpu, uint16_t stack, uint16_t caller) {
    if ((stack != 0x1fe1u && stack != 0x1fe2u) || !BattleOpeningCallerMatches(cpu, stack, caller))
        return false;
    const uint8_t caller_bank = cpu->ram[stack + 3u];
    return (caller_bank == 0u || caller_bank == 0xc1u) &&
        !lufia2_direct_continuation_runtime.owner_crossed(stack + 3u);
}

bool Lufia2ResumeBattleSetupWait(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const bool waiting = *pc == 0x8181e3u && stack == 0x1fdeu &&
        BattleOpeningCallerMatches(cpu, stack, 0x8851u);
    const bool dimmed = *pc == 0x8181d1u && BattleSetupNestedCallerMatches(cpu, stack, 0x8851u);
    if (cpu->DB != 0x97u || (!waiting && !dimmed))
        return false;

    const long cap = timing->step_cap();
    while (*pc >= 0x8181d1u && *pc < 0x8181e5u) {
        const uint32_t site = *pc;
        if (site == 0x8181d6u) {
            const DirectFieldCallFlow drawn = timing->run_call(cpu, pc, 0x81d9d0u, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (drawn == DIRECT_FIELD_CALL_FINISHED ||
                timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != 0x8181d9u || cpu->S != stack)
                return false;
            continue;
        }
        if (site == 0x8181dfu) {
            if (!Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x22u, 0x85ec81u))
                return false;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
                host->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack - 3u, 0x8181e2u, 0x97u))
                return true;
            if (*pc == 0x81b5c4u &&
                host->resume_sprites(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
                if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                        Lufia2NativeCounterWaitHookOwned))
                    return false;
            }
            if (*pc != 0x85ec9au || cpu->S != stack - 3u ||
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x8181e2u ||
                !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x6bu, 0u))
                return false;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x8181d1u, 0x8181e5u))
            return true;
        if (*pc == site)
            return false;
    }
    return false;
}
static bool ResumeBattleOpeningFrameWithBank(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address, uint8_t data_bank) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (host->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack, return_address, data_bank))
        return true;
    if (*pc == 0x81b5c4u &&
        host->resume_sprites(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2NativeCounterWaitHookOwned))
            return false;
    }
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeBattleOpeningFrame(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address) {
    return ResumeBattleOpeningFrameWithBank(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, stack, return_address, 0x97u);
}

static bool ResumeDirectBattleOpeningFill(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x81e7d2u || !cpu->ram || stack != 0x1fd0u ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x76u ||
        cpu->ram[stack + 2u] != 0xe6u || cpu->ram[stack + 11u] != 0x0fu ||
        cpu->ram[stack + 12u] != 0x89u || cpu->ram[stack + 13u] != 0xc3u ||
        cpu->ram[stack + 14u] != 0x88u)
        return false;
    const uint16_t refresh_stack = stack + 10u;
    const uint16_t caller_stack = refresh_stack + 2u;
    if (host->refresh_turn(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, refresh_stack, 0x81def3u, 0x818910u))
        return true;
    if (*pc != 0x818910u || cpu->S != caller_stack)
        return false;

    const DirectFieldCallFlow rows = timing->run_call(cpu, pc, 0x859dd4u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (rows == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (host->command_queue) {
        if (rows == DIRECT_FIELD_CALL_HANDOFF && host->command_queue(cpu, pc, steps,
                cap, write_epoch, dynamic_epoch, result))
            return true;
    } else if (rows != DIRECT_FIELD_CALL_NEXT) {
        return false;
    }
    if (*pc != 0x818914u || cpu->S != caller_stack)
        return false;

    const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return frame == DIRECT_FIELD_CALL_HANDOFF &&
        Lufia2ResumeBattleOpeningFrame(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, caller_stack - 3u, 0x818917u);
}

bool Lufia2ResumeBattleSetupExit(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const bool waiting = stack == 0x1fdeu && BattleOpeningCallerMatches(cpu, stack, 0x8851u);
    if (*pc != 0x8181e5u || cpu->DB != 0x97u ||
        (!waiting && !BattleSetupNestedCallerMatches(cpu, stack, 0x8851u)))
        return false;

    const long cap = timing->step_cap();
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    if (!timing->boundary_ready(cpu, *pc, 1u, *steps, cap) ||
        BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    timing->run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x818852u || cpu->S != stack + 2u)
        return false;

    const DirectFieldCallFlow main = timing->run_call(cpu, pc, 0x81886fu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (main == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (main == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x81e7d2u)
        return ResumeDirectBattleOpeningFill(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    const uint16_t upkeep_stack = stack - 5u;
    if (main != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ec81u ||
        cpu->S != upkeep_stack || cpu->ram[upkeep_stack + 4u] != 0xa0u ||
        cpu->ram[upkeep_stack + 5u] != 0x88u)
        return false;
    return Lufia2ResumeBattleOpeningFrame(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, upkeep_stack, 0x81c75fu);
}

bool Lufia2ResumeBattleBackgroundReturn(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x81ba0cu || !cpu->ram || stack < 0x1fd9u || stack > 0x1ff0u ||
        cpu->PB != 0x81u || cpu->DB != 0x97u || cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x8186c3u)
        return false;
    const long cap = timing->step_cap();
    while (!timing->finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x85ec81u) {
            if (Lufia2ResumeBattleOpeningFrame(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, stack, 0x818745u))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site == 0x85ec94u || site == 0x85ec96u || site == 0x85ec98u) {
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2NativeCounterWaitHookOwned))
                return false;
            continue;
        }
        if (site >= 0x85ecdbu && site < 0x85ecefu) {
            if (host->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site >= 0x808eefu && site <= 0x808f92u) {
            if (host->resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site == 0x81ba59u && timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->owns_background_hook))
            continue;

        uint32_t target = 0u;
        uint8_t call_width = 3u;
        switch (site) {
        case 0x81ba23u: target = 0x808e9du; break;
        case 0x81ba44u: case 0x81ba49u: case 0x8186ccu: case 0x8186d8u:
            target = 0x81b974u; call_width = 2u; break;
        case 0x8186e0u: target = 0x858a39u; break;
        case 0x8186e4u: target = 0x81b9afu; break;
        case 0x8186f0u: target = 0x859addu; break;
        case 0x8186f4u: target = 0x859af4u; break;
        case 0x8186f8u: target = 0x859b0bu; break;
        case 0x8186fcu: target = 0x859b39u; break;
        case 0x818700u: target = 0x859b50u; break;
        case 0x818704u: target = 0x859b67u; break;
        case 0x818708u: target = 0x859b7eu; break;
        case 0x81870cu: target = 0x859b95u; break;
        case 0x818710u: target = 0x859bacu; break;
        case 0x81873eu: target = 0x85ab5bu; break;
        case 0x818742u: target = 0x85ec81u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, call_width,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = (uint8_t)(site >> 16);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            continue;
        }
        const bool background = site >= 0x81ba0cu && site <= 0x81bacau;
        const bool prepare = site >= 0x8186c4u && site < 0x818746u;
        const bool upload = (site >= 0x859addu && site <= 0x859bc2u) || site == 0x85ecefu;
        const bool decompress_setup = site >= 0x808e9du && site < 0x808eefu;
        if ((!background && !prepare && !upload && !decompress_setup) ||
            !host->background_boundary_ready(cpu, site, 1u, *steps, cap,
                host->owns_background_hook))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
    }
    return true;
}

static bool ResumeBattleBrightFadeExit(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const bool nested = BattleSetupNestedCallerMatches(cpu, stack, 0x8863u);
    const bool opening = stack == 0x1fdeu && BattleOpeningCallerMatches(cpu, stack, 0x8863u) &&
        cpu->ram[stack + 3u] == 0xc1u && !timing->owner_crossed(stack + 3u);
    if ((cpu->DB != 0x81u && cpu->DB != 0x97u) || (!nested && !opening))
        return false;

    const long cap = timing->step_cap();
    while (*pc >= 0x818796u && *pc <= 0x8187a4u && cpu->S == stack) {
        const uint32_t site = *pc;
        uint32_t target;
        uint8_t stack_bytes = 2u;
        switch (site) {
        case 0x818796u: target = 0x81c2fbu; break;
        case 0x818799u: target = 0x81c30eu; break;
        case 0x81879eu: target = 0x859bc3u; stack_bytes = 3u; break;
        case 0x8187a4u: target = 0x85ec81u; stack_bytes = 3u; break;
        default:
            if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, 0x818796u, 0x8187a5u))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        const uint8_t data_bank = cpu->DB;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, stack_bytes,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x8187a4u && *pc == 0x85ec81u)
            return ResumeBattleOpeningFrameWithBank(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, stack - 3u, 0x8187a7u, data_bank);
        if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x81879eu) {
            if (Lufia2ResumeBattleTilemapQueue(host->queue_rows, cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, stack, 0x859bc3u, site))
                return true;
            if (*pc != 0x8187a2u || cpu->S != stack)
                return false;
        } else if (child != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
        cpu->PB = 0x81u;
    }
    return false;
}

bool Lufia2RunBattleOpeningScheduler(const BattleOpeningHost *host, const BattleCommandContinuation *command,
    uint32_t entry, CpuState *cpu, uint32_t *pc, long *steps, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result) {
    if (entry != 0x85ec9au) {
        return entry >= 0x808eefu && entry <= 0x808f92u && *pc == 0x81ba0cu &&
            Lufia2ResumeBattleBackgroundReturn(host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
    }
    if (Lufia2ResumeBattleCommandPhase(command, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (!host->refresh_turn)
        return false;
    if ((*pc == 0x8181e3u || *pc == 0x8181d1u) &&
        Lufia2ResumeBattleSetupWait(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x818796u && ResumeBattleBrightFadeExit(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return *pc == 0x8181e5u &&
        Lufia2ResumeBattleSetupExit(host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
