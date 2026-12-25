#include "battle_effect_slot_flow.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "frame_returns.h"
#include "menu_command_opcodes.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <string.h>

static void RunBattleSlotOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    uint32_t site, uint8_t opcode, unsigned cycles, long *steps, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int (*run)(Interp816 *, uint32_t, uint8_t)) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, site, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

static int RunDirectBattleSlotStartOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static bool RunDirectBattleMovingSlotStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    while (*pc >= 0x818acfu && *pc <= 0x818b05u) {
        const uint32_t site = *pc;
        if (cpu->S > stack || !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x60u ||
            opcode == 0x6bu || opcode == 0xfcu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool RunDirectActorSlotMotion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x818acfu || cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag || cpu->Y < 0x54b7u ||
        (cpu->Y - 0x54b7u) % 0x2du || (cpu->Y - 0x54b7u) / 0x2du >= 64u ||
        !cpu->ram)
        return false;
    if (!(cpu->ram[cpu->Y + 0x25u] & 0x80u))
        return RunDirectBattleMovingSlotStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    static const struct {
        uint32_t site;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } motion[] = {
        {0x818acfu, 0x00000000u, 0x8bu, 1u, 3u},
        {0x818ad0u, 0x00000025u, 0xb9u, 3u, 5u},
        {0x818ad3u, 0x0000002bu, 0x30u, 2u, 2u},
        {0x818b00u, 0x00000003u, 0xbeu, 3u, 6u},
        {0x818b03u, 0x000000c3u, 0x86u, 2u, 4u},
        {0x818b05u, 0x00008b19u, 0xf4u, 3u, 5u},
    };
    for (unsigned index = 0u; index < sizeof motion / sizeof motion[0]; ++index) {
        const uint32_t site = motion[index].site;
        const unsigned length = motion[index].length;
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, motion[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(motion[index].operand >> (8u * (byte - 1u)))))
                return false;
        const unsigned cycles = motion[index].cycles + (site == 0x818ad3u && cpu->_flag_N);
        RunBattleSlotOpcode(cpu, &registers, pc, site, motion[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, RunDirectBattleSlotStartOpcode);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool RunDirectBattleEffectSlotCursor(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = *pc;
    const bool actor = entry == 0x818b1bu;
    const uint8_t signature[] = {
        0xc2u, 0x20u, 0x98u, 0x18u, 0x69u, actor ? 0x2du : 0x2cu, 0u, 0xa8u, 0xe2u, 0x20u,
    };
    static const unsigned lengths[] = {2u, 1u, 1u, 3u, 1u, 2u};
    if ((!actor && entry != 0x818aaau) || cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || g_interp_bridge_pc_hook)
        return false;
    const long step_cap = timing->step_cap();
    if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc != entry || !cpu->m_flag || cpu->x_flag ||
            cpu->DB != 0x7eu || cpu->D || cpu->_flag_D)
            return false;
    }

    unsigned offset;
    Interp816 registers = timing->make_registers(cpu, entry);
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned i = 0u; i < sizeof lengths / sizeof lengths[0]; ++i) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[i];
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        registers = timing->make_registers(cpu, site);
        if (registers.e || registers.xf || (i != 0u && registers.mf) ||
            registers.waiting || registers.stopped || registers.nmiWanted || registers.irqWanted)
            return false;
        RunBattleSlotOpcode(cpu, &registers, pc, site, signature[position], length == 1u ? 2u : 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunEffectSlotCursorOpcode);
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        position += length;
    }
    if (*pc == entry + 10u &&
        timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
        return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
    }
    return false;
}

bool Lufia2RunBattleEffectSlotHead(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = *pc;
    const bool actor = entry == 0x818ac1u;
    if ((!actor && entry != 0x818a7eu) || !cpu->m_flag || cpu->x_flag || cpu->Y < 0x100u ||
        !timing->boundary_ready(cpu, *pc, 3u, *steps, step_cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xb9u, 3u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0u) || Lufia2CodeByteDiffers(cart, offset + 2u, 0u))
        return false;
    RunBattleSlotOpcode(cpu, &registers, pc, *pc, 0xb9u, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;

    if (*pc != (actor ? 0x818ac4u : 0x818a81u) || !timing->boundary_ready(cpu, *pc, 2u, *steps, step_cap))
        return false;
    registers = timing->make_registers(cpu, *pc);
    cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xf0u, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, (actor ? 0x55u : 0x27u)))
        return false;
    const unsigned cycles = 2u + cpu->_flag_Z;
    RunBattleSlotOpcode(cpu, &registers, pc, *pc, 0xf0u, cycles,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
}

static bool RunDirectBattleEffectSlotCounter(const BattleEffectSlotsHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = *pc;
    const bool actor = entry == 0x818b25u;
    const uint32_t counter_site = actor ? 0x818b25u : 0x818ab4u;
    if ((entry != counter_site && entry != 0x818ab9u) || cpu->PB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D)
        return false;
    if (entry == counter_site &&
        timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
        return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
    }

    const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } counter[] = {
        {counter_site, 0x15ebu, 0xceu, 3u, 6u},
        {actor ? 0x818b28u : 0x818ab7u, actor ? 0x97u : 0xc5u, 0xd0u, 2u, 2u},
        {0x818ab9u, 0x0040u, 0xa9u, 2u, 2u},
        {0x818abbu, 0x15ebu, 0x8du, 3u, 4u},
        {0x818abeu, 0x54b7u, 0xa0u, 3u, 3u},
    };
    const unsigned count = actor ? 2u : sizeof counter / sizeof counter[0];
    for (unsigned index = entry == counter_site ? 0u : 2u; index < count; ++index) {
        const uint32_t site = counter[index].site;
        const unsigned length = counter[index].length;
        if (*pc != site)
            return false;
        if (host->frame_return_owned && site == 0x818ab9u &&
            timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->frame_return_owned)) {
            return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
        }
        if (!timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, counter[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(counter[index].operand >> (8u * (byte - 1u)))))
                return false;
        const unsigned cycles = counter[index].cycles + (counter[index].opcode == 0xd0u && !cpu->_flag_Z);
        RunBattleSlotOpcode(cpu, &registers, pc, site, counter[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return false;
}

static bool RunDirectBattleActiveSlotTimer(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = *pc;
    const bool actor_slot = entry == 0x818ac6u;
    if ((!actor_slot && entry != 0x818a83u) || cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D ||
        !cpu->m_flag || cpu->x_flag || cpu->Y < 0x100u || cpu->Y == 0xffffu)
        return false;
    const uint32_t branch_site = actor_slot ? entry + 7u : 0x818a8au;
    const uint8_t signature[] = {0xb9u, 1u, 0u, 0x3au, 0x99u, 1u, 0u, 0xd0u, actor_slot ? 0x4cu : 0x1eu};
    static const unsigned lengths[] = {3u, 1u, 3u, 2u};
    static const unsigned cycles[] = {5u, 2u, 5u, 2u};
    Interp816 registers = timing->make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;

    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[index];
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        registers = timing->make_registers(cpu, site);
        const unsigned instruction_cycles = cycles[index] + (site == branch_site && !cpu->_flag_Z);
        RunBattleSlotOpcode(cpu, &registers, pc, site, signature[position], instruction_cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        position += length;
    }
    return false;
}

bool Lufia2RunBattleEffectSlots(const BattleEffectSlotsHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long step_cap = timing->step_cap();
    for (unsigned slot = 0u; slot < 30u; ++slot) {
        const uint64_t prior_clock = cpu->master_cycles;
        if (*pc == 0x818ac6u &&
            RunDirectBattleActiveSlotTimer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if (host->begin_slot_owned && *pc == 0x818acfu) {
            if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->begin_slot_owned))
                return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
            return RunDirectActorSlotMotion(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        }
        if ((*pc == 0x818aaau || *pc == 0x818b1bu) &&
            RunDirectBattleEffectSlotCursor(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x818a7eu || *pc == 0x818ac1u) {
            const uint32_t entry = *pc;
            if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompEffectSlotHookOwned)) {
                if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
                    return true;
            }
            if (*pc == entry) {
                if (Lufia2RunBattleEffectSlotHead(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                    return true;
            }
        }
        if (*pc == 0x818a83u &&
            RunDirectBattleActiveSlotTimer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if ((*pc == 0x818ab4u || *pc == 0x818ab9u || *pc == 0x818b25u) &&
            RunDirectBattleEffectSlotCounter(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if (cpu->master_cycles == prior_clock)
            return false;
        switch (*pc) {
        case 0x818a7eu: case 0x818aaau: case 0x818ab4u: case 0x818ab9u:
        case 0x818ac1u: case 0x818ac6u: case 0x818acfu: case 0x818b1bu: case 0x818b25u:
            break;
        default:
            return false;
        }
    }
    return false;
}

bool Lufia2RunBattleSlotStart(const BattleEffectSlotsHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = 0x818a8cu;
    const long step_cap = timing->step_cap();
    if (!host->begin_slot_owned || *pc != entry || cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D ||
        !cpu->m_flag || cpu->x_flag || cpu->Y < 0x100u || cpu->Y > 0xfffbu ||
        cpu->S < 0x1f06u)
        return false;
    if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->begin_slot_owned)) {
        static const uint8_t signature[] = {0x8bu, 0xbeu, 3u, 0u, 0x86u, 0xc3u, 0xf4u, 0xa8u, 0x8au};
        static const unsigned lengths[] = {1u, 3u, 2u, 3u};
        static const unsigned cycles[] = {3u, 6u, 4u, 5u};
        Interp816 registers = timing->make_registers(cpu, entry);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
        if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
            return false;
        unsigned position = 0u;
        for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
            const uint32_t site = entry + position;
            const unsigned length = lengths[index];
            if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, step_cap))
                return false;
            registers = timing->make_registers(cpu, site);
            RunBattleSlotOpcode(cpu, &registers, pc, site, signature[position], cycles[index],
                steps, write_epoch, dynamic_epoch, RunDirectBattleSlotStartOpcode);
            if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
                return true;
            position += length;
        }
    }
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (host->command_matches && host->command_matches(cpu, *pc))
        return host->resume_command(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    if (host->dispatch_owned && *pc == 0x818a95u &&
        timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->dispatch_owned)) {
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        return host->run_command && host->run_command(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    }
    return false;
}
#endif
