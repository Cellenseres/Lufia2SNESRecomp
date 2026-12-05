#include "battle_command_selection.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <string.h>

#include "direct_continuation_runtime.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static bool RunBattleCommandOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint8_t opcode, unsigned clocks) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    timing->run_boundary(cpu, registers, *pc, opcode, clocks,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectBattleCommandPreview(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x81cbf1u;
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {
        0xa5u, 0x46u, 0x0au, 0x25u, 0x47u, 0x29u, 0x20u,
        0x2du, 0x7cu, 0x05u, 0xf0u, 0x0au, 0xa9u, 0x1bu,
    };
    static const uint8_t lengths[] = {2u, 1u, 2u, 2u, 3u, 2u, 2u};
    static const uint8_t cycles[] = {3u, 2u, 3u, 2u, 4u, 2u, 2u};
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, lengths[index], *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        const unsigned clocks = cycles[index] + (opcode == 0xf0u && cpu->_flag_Z);
        registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        if (RunBattleCommandOpcode(cpu, &registers, pc, steps, cap,
                write_epoch, dynamic_epoch, result, opcode, clocks))
            return true;
        position += lengths[index];
    }
    return false;
}

static bool RunDirectBattleCommandRepeatIndex(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x81cb96u;
    if (*pc != site || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 3u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xa2u, 3u, &offset);
    if (!cart || cart->rom[offset + 1u] || cart->rom[offset + 2u])
        return false;
    return RunBattleCommandOpcode(cpu, &registers, pc, steps, cap,
        write_epoch, dynamic_epoch, result, 0xa2u, 3u);
}

static bool RunDirectBattleCommandChoice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81cc07u || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } choice[] = {
        {0x81cc07u, 0x00ddu, 0xa5u, 2u, 3u},
        {0x81cc09u, 0x00a0u, 0x89u, 2u, 2u},
        {0x81cc0bu, 0x0007u, 0xd0u, 2u, 2u},
        {0x81cc0du, 0x0040u, 0x89u, 2u, 2u},
        {0x81cc0fu, 0x000fu, 0xd0u, 2u, 2u},
        {0x81cc11u, 0xcb96u, 0x4cu, 3u, 3u},
        {0x81cc14u, 0x0002u, 0xa9u, 2u, 2u},
        {0x81cc20u, 0x0002u, 0xa9u, 2u, 2u},
    };
    for (unsigned index = 0u; index < sizeof choice / sizeof choice[0]; ++index) {
        const uint32_t site = choice[index].site;
        if (*pc != site)
            continue;
        const unsigned length = choice[index].length;
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = choice[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (cart->rom[offset + byte] != (uint8_t)(choice[index].operand >> (8u * (byte - 1u))))
                return false;
        const unsigned clocks = choice[index].cycles + (opcode == 0xd0u && !cpu->_flag_Z);
        if (RunBattleCommandOpcode(cpu, &registers, pc, steps, cap,
                write_epoch, dynamic_epoch, result, opcode, clocks))
            return true;
    }
    return false;
}

bool Lufia2ResumeBattleCommandSelection(BattleDisplayChild draw, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleCommandInputHookOwned)) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    } else if (RunDirectBattleCommandPreview(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)) {
        return true;
    }
    if (*pc != 0x81cc07u)
        return false;
    if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleCommandInputHookOwned)) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    } else if (RunDirectBattleCommandChoice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)) {
        return true;
    }
    if (RunDirectBattleCommandRepeatIndex(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    return draw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif
