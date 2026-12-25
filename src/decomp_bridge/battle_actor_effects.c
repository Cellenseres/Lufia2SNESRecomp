#include "battle_actor_effects.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_effect_commands.h"
#include "boundary_opcode.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_span_clock.h"

#include <string.h>

bool Lufia2DecompBattleMultiplyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompSoundBoundaryHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

typedef struct BattleMotionCommand {
    uint32_t entry;
    uint32_t vector_call;
    uint32_t return_site;
} BattleMotionCommand;

static const BattleMotionCommand battle_motion_commands[] = {
    {0x81a0f4u, 0x81a10eu, 0x81a128u},
    {0x81a598u, 0x81a5aau, 0x81a5bcu},
    {0x81a69au, 0x81a6a9u, 0x81a6c5u},
    {0x81a6c6u, 0x81a6d5u, 0x81a6f1u},
    {0x81a6f2u, 0x81a701u, 0x81a71bu},
    {0x81a71cu, 0x81a72bu, 0x81a745u},
    {0x81a746u, 0x81a755u, 0x81a76fu},
    {0x81a770u, 0x81a77fu, 0x81a799u},
};

static const BattleMotionCommand *FindBattleMotionCommand(uint32_t site, bool returning) {
    for (unsigned index = 0u; index < sizeof battle_motion_commands / sizeof battle_motion_commands[0]; ++index) {
        const BattleMotionCommand *motion = &battle_motion_commands[index];
        if (site == (returning ? motion->vector_call + 4u : motion->entry))
            return motion;
    }
    return NULL;
}

static bool BattleActorScriptCallerMatches(const uint8_t *ram, uint16_t stack) {
    return ram[stack + 1u] == 0x17u && ram[stack + 2u] == 0x8bu &&
        ram[stack + 3u] == 0x19u && ram[stack + 4u] == 0x8bu;
}

static bool BattleVelocityEffectCallerMatches(const uint8_t *ram, uint16_t stack) {
    return ram[stack + 1u] == 0xa6u && ram[stack + 2u] == 0x8au &&
        ram[stack + 3u] == 0xa8u && ram[stack + 4u] == 0x8au;
}

static bool ResumeBattleDecelerationVector(CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    bool timed_multiply);

bool Lufia2ResumeBattleActorMotion(const BattleActorEffectsHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const BattleMotionCommand *motion = FindBattleMotionCommand(*pc, false);
    const uint16_t stack = cpu->S;
    if (!motion || !cpu->ram || stack < 0x1f0bu || stack > 0x1ffbu ||
        (!BattleActorScriptCallerMatches(cpu->ram, stack) &&
         (motion->entry != 0x81a598u || !BattleVelocityEffectCallerMatches(cpu->ram, stack))) ||
        cpu->PB != 0x81u || cpu->D || cpu->_flag_D || !cpu->m_flag || cpu->x_flag)
        return false;
    const long cap = timing->step_cap();
    while (*pc >= motion->entry && *pc < motion->vector_call) {
        if (!timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, *pc, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x6bu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunBattleMotionSetup);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != motion->vector_call || cpu->S != stack ||
        !timing->boundary_ready(cpu, *pc, 4u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x22u, 4u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x63\xdd\x85", 3u))
        return false;
    timing->run_boundary(cpu, &registers, *pc, 0x22u, 8u, steps, write_epoch, dynamic_epoch,
        host->run_vector_call);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return ResumeBattleDecelerationVector(cpu, pc, steps, write_epoch, dynamic_epoch, result,
        host->timed_multiply);
}

bool Lufia2ResumeBattleActorRandomParameter(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x81a1ffu || !cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f03u || stack > 0x1ffbu || timing->owner_crossed(stack + 2u) ||
        !BattleActorScriptCallerMatches(cpu->ram, stack))
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const bool command = site >= 0x81a1ffu && site <= 0x81a25eu;
        const bool random = site >= 0x808299u && site <= 0x8082c6u;
        const bool refill = site >= 0x80832du && site <= 0x80834bu;
        if ((!command && !random && !refill) || cpu->S > stack || cpu->S < stack - 11u ||
            (random && (cpu->S > stack - 3u ||
             Lufia2DecompStackLongReturn(cpu->ram + stack - 2u) != 0x81a218u)) ||
            (refill && (cpu->S != stack - 11u ||
             (cpu->ram[stack - 10u] | (uint16_t)cpu->ram[stack - 9u] << 8) != 0x82acu)) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x22u && (site != 0x81a215u || cpu->S != stack)) ||
            (opcode == 0x20u && (site != 0x8082aau || cpu->S != stack - 9u)) ||
            (opcode == 0x60u && (timing->owner_crossed(cpu->S + 2u) ||
             (!refill && ((site != 0x81a242u && site != 0x81a25eu) || cpu->S != stack)))) ||
            (opcode == 0x6bu && (site != 0x8082c6u || cpu->S != stack - 3u ||
             timing->owner_crossed(cpu->S + 3u))) || opcode == 0xfcu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

uint32_t Lufia2BattleActorLeafReturnSite(uint32_t entry) {
    if (entry >= 0x81a605u && entry <= 0x81a655u && (entry - 0x81a605u) % 10u == 0u)
        return entry + 9u;
    switch (entry) {
    case 0x81918fu: return 0x819197u;
    case 0x819198u: return 0x8191acu;
    case 0x8191adu: return 0x8191b6u;
    case 0x8194ebu: return 0x8194ffu;
    case 0x819500u: return 0x819514u;
    case 0x819515u: return 0x819529u;
    case 0x81952au: return 0x81953eu;
    case 0x81a3e9u: return 0x81a40au;
    case 0x81a40bu: return 0x81a430u;
    case 0x81a567u: return 0x81a587u;
    case 0x81a588u: return 0x81a597u;
    default: return 0u;
    }
}

bool Lufia2ResumeBattleActorLeaf(const BattleActorEffectsHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint32_t return_site) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = *pc;
    const uint16_t stack = cpu->S;
    if (!cpu->ram || stack < 0x1f03u || stack > 0x1ffbu || timing->owner_crossed(stack + 2u) ||
        !BattleActorScriptCallerMatches(cpu->ram, stack))
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, entry, return_site))
        return true;
    if (*pc != return_site || cpu->S != stack ||
        !timing->boundary_ready(cpu, return_site, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, return_site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, return_site, 0x60u, 1u, &offset))
        return false;
    registers.write_word = host->write_word;
    timing->run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap, write_epoch, dynamic_epoch, NULL);
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static int RunDirectBattleActorPackedSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    long tail_steps;
    int cycles = 0;
    if (site == 0x81a12au && budget >= 9u)
        cycles = Lufia2DecompRunBattleEffectStreamWord(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, &tail_steps);
    if (site == 0x81a13au && budget >= 19u)
        cycles = Lufia2DecompRunBattleEffectPackedFields(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, &tail_steps);
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

bool Lufia2ResumeBattleActorPackedDraw(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x81a12au || !cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || timing->owner_crossed(stack + 2u) ||
        !BattleActorScriptCallerMatches(cpu->ram, stack))
        return false;
    while (*pc >= 0x81a12au && *pc <= 0x81a161u) {
        const uint32_t site = *pc;
        if (cpu->S > stack || (site == 0x81a161u && cpu->S != stack) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            (opcode == 0x60u && site != 0x81a161u) || opcode == 0x6bu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectBattleActorPackedSpan);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeBattleActorCommands(const BattleActorEffectsHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    Interp816 registers;
    unsigned offset;
    for (;;) {
        if ((*pc != 0x818b18u && *pc != 0x818b08u) || cpu->PB != 0x81u ||
            (cpu->DB != 0x7eu && cpu->DB != 0x81u) ||
            !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
            cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
            cpu->ram[cpu->S + 1u] != 0x19u || cpu->ram[cpu->S + 2u] != 0x8bu)
            return false;
        if (*pc == 0x818b18u) {
            if (!timing->boundary_ready(cpu, *pc, 2u, *steps, cap))
                return false;
            registers = timing->make_registers(cpu, *pc);
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x80u, 2u, &offset);
            if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xeeu))
                return false;
            timing->run_boundary(cpu, &registers, *pc, 0x80u, 3u,
                steps, write_epoch, dynamic_epoch, host->run_effect_step);
            *pc = (uint32_t)registers.k << 16 | registers.pc;
            ++*steps;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x818b08u)
                return false;
        }
        if (host->resume_slot_command(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81a1ccu || *pc == 0x81a4f7u || *pc == 0x81a512u || *pc == 0x81a54au) {
            if (Lufia2ResumeBattleActorSpawn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (*pc == 0x81a12au) {
            if (Lufia2ResumeBattleActorPackedDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (*pc == 0x81a1ffu) {
            if (Lufia2ResumeBattleActorRandomParameter(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (FindBattleMotionCommand(*pc, false)) {
            if (Lufia2ResumeBattleActorMotion(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        const uint32_t leaf_return = Lufia2BattleActorLeafReturnSite(*pc);
        if (leaf_return) {
            if (Lufia2ResumeBattleActorLeaf(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, leaf_return))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (host->run_effect_tail &&
            (*pc == 0x81953fu || *pc == 0x819553u || *pc == 0x819567u || *pc == 0x81957bu)) {
            if (host->run_effect_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x818b18u)
                continue;
        }
        if (*pc == 0x81917fu) {
            const uint16_t command_stack = cpu->S;
            if (command_stack < 0x1f01u || command_stack > 0x1ffdu ||
                cpu->ram[command_stack + 1u] != 0x17u || cpu->ram[command_stack + 2u] != 0x8bu ||
                timing->owner_crossed(command_stack + 2u))
                return false;
            if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, 0x81917fu, 0x81918eu))
                return true;
            if (*pc != 0x81918eu || cpu->S != command_stack ||
                !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
                return false;
            registers = timing->make_registers(cpu, *pc);
            if (BoundarySkipsInstruction(&registers) ||
                !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
                return false;
            registers.write_word = host->write_word;
            timing->run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap, write_epoch, dynamic_epoch, NULL);
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }

        const bool effect_done = *pc == 0x81915bu;
        if ((!effect_done && *pc != 0x819169u) || cap - *steps < (effect_done ? 7 : 10) ||
            !timing->boundary_ready(cpu, *pc, effect_done ? 14u : 22u, *steps, cap) ||
            !host->run_span(cpu, pc, 0xa9u, steps, write_epoch, dynamic_epoch, RunBattleEffectYield))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x818c58u || cpu->S > 0x1ffbu || timing->owner_crossed(cpu->S + 4u) ||
            !BattleActorScriptCallerMatches(cpu->ram, cpu->S))
            return false;
        const uint8_t return_opcodes[] = {0xfau, 0x60u};
        for (unsigned index = 0u; index < sizeof return_opcodes; ++index) {
            if (*pc != 0x818c58u + index ||
                !timing->boundary_ready(cpu, *pc, 1u, *steps, cap) ||
                !host->run_span(cpu, pc, return_opcodes[index], steps, write_epoch,
                    dynamic_epoch, RunBattleEffectDispatchReturn))
                return false;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
        if (*pc != 0x818b1au || cpu->S > 0x1ffeu || timing->owner_crossed(cpu->S + 1u) ||
            !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
            return false;
        registers = timing->make_registers(cpu, *pc);
        if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0xabu, 1u, &offset))
            return false;
        timing->run_boundary(cpu, &registers, *pc, 0xabu, 4u,
            steps, write_epoch, dynamic_epoch, host->run_effect_step);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x818b1bu)
            return false;
        if (host->resume_effect_slots(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818b08u)
            continue;
        return host->resume_frame_wait &&
            host->resume_frame_wait(cpu, pc, steps, write_epoch, dynamic_epoch, result);
    }
}

bool Lufia2ResumeBattleActorSpawn(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const uint32_t entry = *pc;
    const bool moving = entry == 0x81a1ccu || entry == 0x81a4f7u ||
        entry == 0x81a512u || entry == 0x81a54au;
    uint32_t arguments_end;
    switch (entry) {
    case 0x81929eu: arguments_end = 0x8192bbu; break;
    case 0x81a455u: arguments_end = 0x81a46du; break;
    case 0x81a4a6u: arguments_end = 0x81a4c2u; break;
    case 0x81a1ccu: arguments_end = 0x81a1feu; break;
    case 0x81a4f7u: arguments_end = 0x81a511u; break;
    case 0x81a512u: arguments_end = 0x81a52cu; break;
    case 0x81a54au: arguments_end = 0x81a566u; break;
    default: return false;
    }
    const uint32_t spawn_entry = moving ? 0x81905bu : 0x818fc5u;
    const uint32_t find_slot = moving ? 0x81905fu : 0x818fc9u;
    const uint32_t spawn_return = moving ? 0x8190deu : 0x81905au;
    const uint16_t slot_return = moving ? 0x9061u : 0x8fcbu;
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f08u || stack > 0x1ffbu || timing->owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != (moving ? 0x17u : 0xa6u) ||
        cpu->ram[stack + 2u] != (moving ? 0x8bu : 0x8au) ||
        cpu->ram[stack + 3u] != (moving ? 0x19u : 0xa8u) ||
        cpu->ram[stack + 4u] != (moving ? 0x8bu : 0x8au))
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const bool arguments = site >= entry && site <= arguments_end;
        const bool spawn = site >= spawn_entry && site <= spawn_return;
        const bool search = site >= 0x818f91u && site <= 0x818faau;
        if ((!arguments && !spawn && !search) || cpu->S > stack ||
            (search && (cpu->S != stack - 2u || cpu->DB != 0x7eu ||
                (cpu->ram[stack - 1u] | (uint16_t)cpu->ram[stack] << 8) != slot_return)) ||
            ((site == find_slot || site == spawn_return) && (cpu->S != stack || cpu->DB != 0x7eu)) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x20u && site != find_slot) ||
            (opcode == 0x60u && site != 0x818faau && site != spawn_return) ||
            opcode == 0x22u || opcode == 0xfcu || opcode == 0x6bu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

bool Lufia2ResumeBattleActorSound(CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    const uint32_t entry = *pc;
    const bool immediate = entry == 0x819e13u;
    const uint32_t call = immediate ? 0x819e16u : 0x819f9fu;
    const uint32_t command_return = immediate ? 0x819e21u : 0x819faau;
    if ((!immediate && entry != 0x819f8bu) || !cpu->ram || stack < 0x1f10u || stack > 0x1ffbu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0xa6u ||
        cpu->ram[stack + 2u] != 0x8au || cpu->ram[stack + 3u] != 0xa8u ||
        cpu->ram[stack + 4u] != 0x8au)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        const bool script = site >= entry && site <= command_return;
        const bool slot = !immediate && site >= 0x818fabu && site <= 0x818fc4u;
        const bool sender = site >= 0x80953bu && site <= 0x809553u;
        const bool handshake = site >= 0x8099fdu && site <= 0x809a33u;
        if (!script && !slot && !sender && !handshake)
            return false;
        if ((script && (cpu->PB != 0x81u || cpu->S > stack)) ||
            (slot && (cpu->PB != 0x81u || cpu->S + 2u != stack ||
             cpu->ram[stack - 1u] != 0x91u || cpu->ram[stack] != 0x9fu)) ||
            ((sender || handshake) && (cpu->PB != 0x80u || cpu->S + 5u > stack ||
             Lufia2DecompStackLongReturn(cpu->ram + stack - 4u) != call + 3u)))
            return false;
        if ((sender || handshake) && timing->run_hook(cpu, pc, steps, write_epoch,
                dynamic_epoch, Lufia2DecompSoundBoundaryHookOwned)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x20u && site != 0x819f8fu && site != 0x80954bu && site != 0x80954eu) ||
            (opcode == 0x22u && (site != call || cpu->S + 2u != stack)) ||
            (opcode == 0x60u && (timing->owner_crossed(cpu->S + 2u) ||
             (site != 0x818fc4u && site != 0x809a09u && site != 0x809a33u &&
              (site != command_return || cpu->S != stack)))) ||
            (opcode == 0x6bu && (site != 0x809553u || cpu->S + 5u != stack ||
             timing->owner_crossed(cpu->S + 3u))) ||
            opcode == 0xfcu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

static int RunBattleMultiplyCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCall(registers, site, opcode, 0x80834cu, true);
}

static bool ResumeBattleDecelerationVector(CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    bool timed_multiply) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t parent = cpu->S;
    if (*pc != 0x85dd63u || !cpu->ram || parent < 0x1f08u || parent > 0x1ffau ||
        cpu->PB != 0x85u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag)
        return false;
    const uint32_t return_site = Lufia2DecompStackLongReturn(cpu->ram + parent + 1u) + 1u;
    const BattleMotionCommand *motion = FindBattleMotionCommand(return_site, true);
    if (!motion ||
        ((cpu->ram[parent + 4u] != 0x17u || cpu->ram[parent + 5u] != 0x8bu) &&
         (motion->entry != 0x81a598u || parent > 0x1ff8u ||
          !BattleVelocityEffectCallerMatches(cpu->ram, parent + 3u))))
        return false;
    const long cap = timing->step_cap();
    while ((*pc >= 0x85dd63u && *pc <= 0x85de6bu) ||
           (*pc >= return_site && *pc <= motion->return_site) ||
           (*pc >= 0x80834cu && *pc <= 0x808377u)) {
        const uint32_t site = *pc;
        if (timed_multiply && (site == 0x85ddcbu || site == 0x85de01u) && cpu->S == parent - 3u) {
            const DirectFieldCallFlow flow = timing->run_call(cpu, pc, 0x80834cu, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunBattleMultiplyCall);
            if (flow == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (flow != DIRECT_FIELD_CALL_DECLINED) {
                if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
        }
        if (site == 0x80834cu || site == 0x808377u) {
            if (cpu->S != parent - 6u)
                return false;
            const uint32_t multiplied = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
            if (multiplied != 0x85ddceu && multiplied != 0x85de04u)
                return false;
            if (site == 0x80834cu &&
                timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompBattleMultiplyHookOwned)) {
                if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
        }
        const uint16_t floor = site >> 16 == 0x81u ? parent + 3u : parent;
        if (cpu->S < parent - 10u || cpu->S > floor ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S + 2u > parent + 5u || timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > parent + 3u || timing->owner_crossed(cpu->S + 3u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunBattleDecelerationSpan);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeBattleDecelerationVector(CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return ResumeBattleDecelerationVector(cpu, pc, steps, write_epoch, dynamic_epoch, result, false);
}
#endif
