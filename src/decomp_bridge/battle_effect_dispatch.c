#include "battle_effect_dispatch.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"
#include "native_span_bus.h"

int Lufia2RunBattleDecelerationVectorCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCall(registers, site, opcode, 0x85dd63u, true);
}

bool Lufia2RunBattleEffectCommandTail(const BattleEffectTailHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    for (unsigned span = 0u; span < 2u; ++span) {
        const uint32_t site = *pc;
        const bool returning = site == 0x819552u || site == 0x819566u ||
            site == 0x81957au || site == 0x81958eu;
        const bool displacement = site == 0x81a6c6u;
        const unsigned length = returning ? 1u : displacement ? 15u : 20u;
        if ((!returning && !displacement && site != 0x81953fu &&
             site != 0x819553u && site != 0x819567u && site != 0x81957bu) ||
            cpu->PB != 0x81u || (!returning && step_cap - *steps < (displacement ? 8 : 10)) ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, step_cap))
            return false;

        const DirectSpanRunner run = returning ? host->return_command :
            displacement ? host->displacement_setup : host->repeat;
        if (!host->run_span(cpu, pc, returning ? 0x60u : 0xa9u,
                steps, write_epoch, dynamic_epoch, run))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (displacement && *pc == 0x81a6d5u) {
            const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x85dd63u, 3u,
                steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunBattleDecelerationVectorCall);
            return flow == DIRECT_FIELD_CALL_FINISHED ||
                lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result);
        }
        if (returning || displacement)
            return false;
    }
    return false;
}

bool Lufia2RunEffectCommand(int (*command_opcode)(Interp816 *, uint32_t, uint8_t), CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = *pc;
    if ((site != 0x818aa4u && site != 0x818b15u) || cpu->PB != 0x81u || g_interp_bridge_pc_hook ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 3u, *steps, step_cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    if (!registers.mf || registers.xf || registers.x > 0x1feu || (registers.x & 1u) ||
        registers.waiting || registers.stopped || registers.nmiWanted || registers.irqWanted)
        return false;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xfcu, 3u, &offset);
    if (!cart || cart->dsp1 || cart->sdd1 ||
        Lufia2CodeByteDiffers(cart, offset + 1u, 0x5cu) || Lufia2CodeByteDiffers(cart, offset + 2u, 0x8cu))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, 0xfcu, 8u, steps,
        write_epoch, dynamic_epoch, command_opcode);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result);
}

bool Lufia2BattleSlotCommandCallerMatches(const CpuState *cpu, uint32_t pc) {
    if ((pc != 0x818a95u && pc != 0x818b08u) || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !cpu->ram || cpu->S < 0x1f03u || cpu->S > 0x1ffcu)
        return false;
    const uint16_t caller = cpu->ram[cpu->S + 1u] | (uint16_t)cpu->ram[cpu->S + 2u] << 8;
    return caller == (pc == 0x818b08u ? 0x8b19u : 0x8aa8u);
}

bool Lufia2ResumeBattleSlotCommand(bool (*owns_hook)(uint32_t, InterpPreOpcodeHook), BattleDisplayChild run_command, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            owns_hook)) {
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    } else if (Lufia2ResumeBattleEffectDispatch(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result)) {
        return true;
    }
    return (*pc == 0x818aa4u || *pc == 0x818b15u) &&
        run_command(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeBattleEffectDispatch(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool actor = *pc == 0x818b08u;
    if ((!actor && *pc != 0x818a95u) || cpu->D || cpu->_flag_D || !cpu->ram)
        return false;
    static const struct EffectDispatchOpcode {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } script_dispatch[] = {
        {0x818a95u, 0x00c3u, 0xa7u, 2u, 6u},
        {0x818a97u, 0x0020u, 0xc2u, 2u, 3u},
        {0x818a99u, 0x00ffu, 0x29u, 3u, 3u},
        {0x818a9cu, 0x0000u, 0x0au, 1u, 2u},
        {0x818a9du, 0x0000u, 0xaau, 1u, 2u},
        {0x818a9eu, 0x00c3u, 0xe6u, 2u, 7u},
        {0x818aa0u, 0x0020u, 0xe2u, 2u, 3u},
        {0x818aa2u, 0x0000u, 0x4bu, 1u, 3u},
        {0x818aa3u, 0x0000u, 0xabu, 1u, 4u},
    };
    static const struct EffectDispatchOpcode actor_dispatch[] = {
        {0x818b08u, 0x0000u, 0x7bu, 1u, 2u},
        {0x818b09u, 0x00c3u, 0xa7u, 2u, 6u},
        {0x818b0bu, 0x0020u, 0xc2u, 2u, 3u},
        {0x818b0du, 0x0000u, 0x0au, 1u, 2u},
        {0x818b0eu, 0x0000u, 0xaau, 1u, 2u},
        {0x818b0fu, 0x00c3u, 0xe6u, 2u, 7u},
        {0x818b11u, 0x0020u, 0xe2u, 2u, 3u},
        {0x818b13u, 0x0000u, 0x4bu, 1u, 3u},
        {0x818b14u, 0x0000u, 0xabu, 1u, 4u},
    };
    const struct EffectDispatchOpcode *dispatch = actor ? actor_dispatch : script_dispatch;
    const unsigned count = actor ? sizeof actor_dispatch / sizeof actor_dispatch[0]
                                 : sizeof script_dispatch / sizeof script_dispatch[0];
    for (unsigned index = 0u; index < count; ++index) {
        const uint32_t site = dispatch[index].site;
        const unsigned length = dispatch[index].length;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, dispatch[index].opcode, length, &offset);
        if (!cart)
            return false;
        if (site == 0x818a95u || site == 0x818b09u) {
            const uint32_t address = (uint32_t)cpu->ram[0xc5u] << 16 |
                (uint16_t)cpu->ram[0xc4u] << 8 | cpu->ram[0xc3u];
            if (!Lufia2DecompIsLoRomDataByte(cart, address))
                return false;
        }
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(dispatch[index].operand >> (8u * (byte - 1u)))))
                return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, dispatch[index].opcode, dispatch[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

#endif
