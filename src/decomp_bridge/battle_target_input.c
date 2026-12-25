#include "battle_target_input.h"
#include "rom_code_guard.h"
#include "battle_target_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <string.h>

#include "direct_continuation_runtime.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static void RunBattleTargetOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode,
    unsigned cycles, int (*run)(Interp816 *, uint32_t, uint8_t)) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, *pc, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

bool Lufia2RunBattleTargetInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81d64eu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const long step_cap = lufia2_direct_continuation_runtime.step_cap();
    if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleTargetInputHookOwned)) {
        return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result);
    }

    static const struct {
        uint16_t address;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } check[] = {
        {0xd64eu, 0xddu, 0xa5u, 2u, 3u},
        {0xd650u, 0xa0u, 0x89u, 2u, 2u},
        {0xd652u, 0x03u, 0xf0u, 2u, 2u},
        {0xd654u, 0xd7bbu, 0x4cu, 3u, 3u},
        {0xd657u, 0x30u, 0x89u, 2u, 2u},
        {0xd659u, 0x0bu, 0xf0u, 2u, 2u},
        {0xd65bu, 0x24u, 0xa5u, 2u, 3u},
        {0xd65du, 0x03u, 0x29u, 2u, 2u},
        {0xd65fu, 0x01u, 0xc9u, 2u, 2u},
        {0xd661u, 0x03u, 0xd0u, 2u, 2u},
        {0xd663u, 0xd6d0u, 0x4cu, 3u, 3u},
        {0xd666u, 0xdeu, 0xa5u, 2u, 3u},
        {0xd668u, 0x03u, 0x10u, 2u, 2u},
        {0xd66au, 0xd8c2u, 0x4cu, 3u, 3u},
        {0xd66du, 0x20u, 0xc2u, 2u, 3u},
        {0xd66fu, 0x000fu, 0x29u, 3u, 3u},
        {0xd672u, 0u, 0xaau, 1u, 2u},
        {0xd673u, 0x20u, 0xe2u, 2u, 3u},
        {0xd675u, 0x97b5aau, 0xbfu, 4u, 5u},
        {0xd679u, 0x03u, 0xd0u, 2u, 2u},
        {0xd67bu, 0xd589u, 0x4cu, 3u, 3u},
        {0xd67eu, 0x01u, 0x89u, 2u, 2u},
        {0xd680u, 0x03u, 0xd0u, 2u, 2u},
        {0xd682u, 0xd70bu, 0x4cu, 3u, 3u},
    };
    for (unsigned index = 0u; index < sizeof check / sizeof check[0]; ++index) {
        const uint32_t site = 0x810000u | check[index].address;
        const uint8_t opcode = check[index].opcode;
        const unsigned length = check[index].length;
        if (site < *pc)
            continue;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart || (site == 0x81d675u && cpu->X > 15u))
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(check[index].operand >> (8u * (byte - 1u)))))
                return false;
        const bool taken = (opcode == 0xf0u && cpu->_flag_Z) ||
            (opcode == 0xd0u && !cpu->_flag_Z) || (opcode == 0x10u && !cpu->_flag_N);
        RunBattleTargetOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
            opcode, check[index].cycles + taken, Lufia2DecompRunNativeRomControl);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return false;
}

bool Lufia2RunDirectBattleTargetNameByte(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t entry = *pc;
    if ((entry != 0x81d58du && entry != 0x81d7c5u) || cpu->Y > 127u)
        return false;
    static const uint8_t signature[] = {0x99u, 0u, 0x38u, 0x88u, 0x10u, 0xfau};
    static const uint8_t lengths[] = {3u, 1u, 2u};
    static const uint8_t cycles[] = {6u, 2u, 2u};
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, lengths[index], *steps, cap))
            return index != 0u;
        const unsigned clocks = cycles[index] + (index == 2u && !cpu->_flag_N);
        registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        RunBattleTargetOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
            signature[position], clocks, Lufia2DecompRunNativeRomControl);
        position += lengths[index];
    }
    return true;
}

static bool RunDirectBattleTargetSelectionDraw(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81d593u || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } draw[] = {
        {0x81d593u, 0x0000u, 0xa2u, 3u, 3u},
        {0x81d596u, 0x15dau, 0x9cu, 3u, 4u},
        {0x81d599u, 0x0026u, 0xa5u, 2u, 3u},
        {0x81d59bu, 0x0020u, 0xc2u, 2u, 3u},
        {0x81d59du, 0x00ffu, 0x29u, 3u, 3u},
        {0x81d5a0u, 0x0000u, 0x0au, 1u, 2u},
        {0x81d5a1u, 0x0000u, 0x0au, 1u, 2u},
        {0x81d5a2u, 0x0000u, 0xa8u, 1u, 2u},
        {0x81d5a3u, 0x0020u, 0xe2u, 2u, 3u},
        {0x81d5a5u, 0x0027u, 0xa5u, 2u, 3u},
        {0x81d5a7u, 0x000bu, 0xd0u, 2u, 2u},
        {0x81d5a9u, 0x4201u, 0x9cu, 3u, 4u},
        {0x81d5acu, 0x4203u, 0x9cu, 3u, 4u},
    };
    for (unsigned index = 0u; index < sizeof draw / sizeof draw[0]; ++index) {
        const uint32_t site = draw[index].site;
        const unsigned length = draw[index].length;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = draw[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(draw[index].operand >> (8u * (byte - 1u)))))
                return false;
        const unsigned clocks = draw[index].cycles + (opcode == 0xd0u && !cpu->_flag_Z);
        RunBattleTargetOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
            opcode, clocks, Lufia2DecompRunNativeRomControl);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectBattleTargetDrawPrefix(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = *pc;
    const bool cursor = site == 0x81d5b7u;
    if ((!cursor && site != 0x81d5b2u) || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, cursor ? 1u : 2u, *steps, cap))
        return false;
    const uint8_t opcode = cursor ? 0xdau : 0x80u;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, cursor ? 1u : 2u, &offset);
    if (!cart || (!cursor && Lufia2CodeByteDiffers(cart, offset + 1u, 0x4fu)))
        return false;
    RunBattleTargetOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        opcode, cursor ? 4u : 3u, Lufia2DecompRunNativeRomControl);
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2RunBattleTargetName(const BattleTargetNameHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (Lufia2BattleTargetCursorResumeSite(*pc) && host->cursor_tail)
        return host->cursor_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    const uint32_t entry = 0x81d589u;
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {0xa0u, 0x7fu, 0u, 0x7bu};
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature) ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, entry, 3u, *steps, cap))
        return false;
    RunBattleTargetOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        signature[0], 3u, Lufia2DecompRunFrameRegisterBoundary);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t value = 0x81d58cu;
    if (*pc != value || !lufia2_direct_continuation_runtime.boundary_ready(cpu, value, 1u, *steps, cap))
        return false;
    registers = lufia2_direct_continuation_runtime.make_registers(cpu, value);
    RunBattleTargetOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        signature[3], 2u, Lufia2DecompRunFrameRegisterBoundary);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    while (host->name_owned && *pc == 0x81d58du) {
        if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->name_owned) &&
            !Lufia2RunDirectBattleTargetNameByte(cpu, pc, steps, cap, write_epoch, dynamic_epoch)) {
            return false;
        }
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc == 0x81d593u &&
        lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->cursor_owned) &&
        lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == 0x81d593u &&
        RunDirectBattleTargetSelectionDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (host->cursor_tail && (*pc == 0x81d5afu || *pc == 0x81d5b4u) && cpu->PB == 0x81u && cpu->DB == 0x7eu &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
        const uint32_t target = *pc == 0x81d5afu ? 0x81d92cu : 0x81d920u;
        const DirectFieldCallFlow drawn = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (drawn == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (drawn == DIRECT_FIELD_CALL_NEXT && (*pc == 0x81d5b2u || *pc == 0x81d5b7u) &&
            lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->cursor_owned)) {
            return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
        }
        if (drawn != DIRECT_FIELD_CALL_NEXT)
            return false;
        if (ResumeDirectBattleTargetDrawPrefix(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81d5b8u)
            return host->cursor_tail(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
    }
    return false;
}

#endif
