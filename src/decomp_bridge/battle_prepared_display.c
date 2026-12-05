#include "battle_prepared_display.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_counter_continuation.h"
#include "boundary_opcode.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_wait.h"

bool Lufia2RunBattleCommandBoundary(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode, uint32_t target) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t site = *pc;
    const unsigned length = opcode == 0x22u ? 4u : opcode == 0x20u ? 3u : 1u;
    if ((opcode == 0x6bu && timing->owner_crossed(cpu->S + 3u)) ||
        !timing->boundary_ready(cpu, site, length, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
    if (!cart || BoundarySkipsInstruction(&registers))
        return false;
    if (opcode == 0x22u && Lufia2DecompStackLongReturn(cart->rom + offset + 1u) != target)
        return false;
    if (opcode == 0x20u &&
        ((site & 0xff0000u) != (target & 0xff0000u) ||
         (cart->rom[offset + 1u] | (uint32_t)cart->rom[offset + 2u] << 8) != (uint16_t)target))
        return false;
    timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return true;
}

bool Lufia2ResumeBattleTilemapQueue(BattleDisplayChild queue_rows, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t target, uint32_t call_site) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x85ecdbu || cpu->S != stack - 6u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != target + 3u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != call_site + 3u)
        return false;
    if (queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x85ecefu ||
        !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != target + 4u || cpu->S != stack - 3u)
        return false;
    const uint32_t return_site = target + 22u;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, target + 4u, return_site))
        return true;
    return *pc == return_site && cpu->S == stack - 3u &&
        Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x6bu, 0u) &&
        timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static bool BattlePreparedCommandCallerMatches(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || stack < 0x1fafu || stack > 0x1fc9u)
        return false;
    const uint8_t *saved = cpu->ram + stack;
    if (saved[1] != 0xa6u || saved[2] != 0x8au || saved[3] != 0xa8u || saved[4] != 0x8au)
        return false;
    if (stack == 0x1fc4u)
        return true;
    if (saved[5] != 0x7eu || lufia2_direct_continuation_runtime.owner_crossed(stack + 12u))
        return false;
    const bool effect = (stack == 0x1fc7u || stack == 0x1fc8u) && (saved[6] == 0x97u || saved[6] == 0x84u);
    const bool action = (stack == 0x1fc8u || stack == 0x1fc9u) && saved[6] == 0x97u;
    const bool script = (stack == 0x1fafu || stack == 0x1fb0u) && saved[6] == 0x85u;
    const uint32_t caller = Lufia2DecompStackLongReturn(saved + 7u);
    const uint32_t parent = Lufia2DecompStackLongReturn(saved + 10u);
    return ((effect || (script && stack == 0x1fafu)) &&
            ((caller == 0x81b15bu && parent == 0x81b097u) || (caller == 0x81b185u && parent == 0x81b0a1u))) ||
        ((action || (script && stack == 0x1fb0u)) && caller == 0x81b03du && (uint16_t)parent == 0xb08cu);
}

bool Lufia2ResumeBattleDisplayCommand(const BattlePreparedDisplayHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (!host->resume_sprite_records || *pc != 0x81958fu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || !BattlePreparedCommandCallerMatches(cpu, stack))
        return false;

    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81958fu, 0x8195a8u))
        return true;
    if (*pc != 0x8195a8u || cpu->S != stack - 2u ||
        !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x858a39u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x858a39u, 0x858a51u))
        return true;
    while (*pc >= 0x858a51u && *pc < 0x858a5au) {
        if (*pc == 0x858a51u && timing->boundary_ready(cpu, *pc, 9u, *steps, cap) &&
            host->fill_party_grid(cpu, pc, steps, write_epoch, dynamic_epoch)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x858a51u, 0x858a5au))
            return true;
        break;
    }
    if (*pc != 0x858a5au)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x858a5au, 0x858a64u))
        return true;
    static const struct {
        uint32_t call;
        uint32_t entry;
        uint32_t end;
    } setup[] = {
        {0x858a64u, 0x858aafu, 0x858af3u},
        {0x858a68u, 0x858b22u, 0x858b4au},
    };
    for (unsigned index = 0u; index < sizeof setup / sizeof setup[0]; ++index) {
        if (*pc != setup[index].call ||
            !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x22u, setup[index].entry))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
            timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, setup[index].entry, setup[index].end))
            return true;
        if (*pc != setup[index].end ||
            !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x6bu, 0u))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (host->resume_sprite_records(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x8195acu || cpu->S != stack - 2u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x8195acu, 0x8195aeu))
        return true;
    if (*pc != 0x8195aeu || !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x859bf1u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x859bf1u || !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ecdbu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        host->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x85ecefu || !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x859bf5u, 0x859c07u))
        return true;
    if (*pc != 0x859c07u || !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x8195b2u, 0x8195bau))
        return true;
    if (*pc != 0x8195bau || !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x81b9afu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x81b9afu, 0x81b9c6u))
        return true;
    if (*pc != 0x81b9c6u || !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x6bu, 0u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x8195beu || cpu->S != stack - 2u ||
        !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ec81u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result) ||
        host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 5u, 0x8195c1u, 0x81u))
        return true;
    if (*pc == 0x81b5c4u &&
        host->resume_sprites(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        Lufia2NativeCounterWaitHookOwned);
}

bool Lufia2ResumeBattlePreparedCommand(const BattlePreparedDisplayHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !BattlePreparedCommandCallerMatches(cpu, stack + 2u))
        return false;
    const bool late = *pc == 0x819602u || *pc == 0x819628u;
    const uint32_t prepare = late ? 0x819624u : 0x8195e6u;
    const uint32_t upload = prepare + 6u;
    const uint32_t target = late ? 0x859c4du : 0x859c1fu;
    const uint32_t wait = upload + 6u;
    if (*pc < prepare) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, *pc, prepare))
            return true;
        if (*pc != prepare || cpu->S != stack ||
            !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x22u, 0x808e9du))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x808e9du || cpu->S != stack - 3u)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x808e9du, 0x808eefu))
            return true;
        if (*pc >= 0x808eefu && *pc <= 0x808f92u &&
            host->resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
    }
    if (*pc != prepare + 4u || cpu->S != stack || cpu->DB != 0x81u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, prepare + 4u, upload))
        return true;
    if (*pc != upload || cpu->S != stack ||
        !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, target))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != target || cpu->S != stack - 3u ||
        !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ecdbu))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (Lufia2ResumeBattleTilemapQueue(host->queue_rows, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack, target, upload))
        return true;
    if (*pc != upload + 4u || cpu->S != stack)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, upload + 4u, wait))
        return true;
    if (*pc != wait || !Lufia2RunBattleCommandBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x22u, 0x85ec81u))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, wait + 3u, 0x81u))
        return true;
    return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        Lufia2NativeCounterWaitHookOwned);
}
#endif
