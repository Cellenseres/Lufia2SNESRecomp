#include "battle_script_frames.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <string.h>

#include "native_rom_control.h"
#include "native_span_bus.h"

static void RunBattleScriptOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode,
    unsigned cycles, int (*run)(Interp816 *, uint32_t, uint8_t)) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, *pc, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

bool Lufia2ResumeBattleScriptYield(const BattleScriptFrameHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t yield_entry = *pc;
    const bool effect_done = yield_entry == 0x81915bu;
    if (!cpu->ram || cpu->S > 0x1ffbu)
        return false;
    const bool actor_dispatch = cpu->ram[cpu->S + 1u] == 0x17u &&
        cpu->ram[cpu->S + 2u] == 0x8bu && cpu->ram[cpu->S + 3u] == 0x19u &&
        cpu->ram[cpu->S + 4u] == 0x8bu;
    const uint16_t dispatch_stack = cpu->S;
    if ((!effect_done && yield_entry != 0x819169u) || cap - *steps < (effect_done ? 7 : 10) ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, yield_entry, effect_done ? 14u : 22u, *steps, cap) ||
        !host->run_span(cpu, pc, 0xa9u, steps, write_epoch, dynamic_epoch, host->yield))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t drop_command = 0x00818c58u;
    if (*pc != drop_command || cpu->S != dispatch_stack ||
        cpu->ram[cpu->S + 1u] != (actor_dispatch ? 0x17u : 0xa6u) ||
        cpu->ram[cpu->S + 2u] != (actor_dispatch ? 0x8bu : 0x8au) ||
        cpu->ram[cpu->S + 3u] != (actor_dispatch ? 0x19u : 0xa8u) ||
        cpu->ram[cpu->S + 4u] != (actor_dispatch ? 0x8bu : 0x8au) ||
        lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 4u) ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, drop_command, 1u, *steps, cap) ||
        !host->run_span(cpu, pc, 0xfau, steps,
            write_epoch, dynamic_epoch, host->return_command))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t return_command = 0x00818c59u;
    if (*pc != return_command ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, return_command, 1u, *steps, cap) ||
        !host->run_span(cpu, pc, 0x60u, steps,
            write_epoch, dynamic_epoch, host->return_command))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t restore_bank = actor_dispatch ? 0x818b1au : 0x818aa9u;
    if (*pc != restore_bank || !cpu->ram || cpu->S > 0x1ffeu ||
        !cpu->m_flag || cpu->x_flag || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 1u) ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, restore_bank, 1u, *steps, cap))
        return false;
    Interp816 restored = lufia2_direct_continuation_runtime.make_registers(cpu, restore_bank);
    unsigned restore_offset;
    if (!Lufia2DecompPlainRomOpcode(&restored, restore_bank, 0xabu, 1u, &restore_offset))
        return false;
    RunBattleScriptOpcode(cpu, &restored, pc, steps, write_epoch, dynamic_epoch,
        0xabu, 4u, host->command_opcode);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t slot_cursor = restore_bank + 1u;
    if (host->resume_slots && *pc == slot_cursor) {
        if (host->resume_slots(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (host->resume_slot_start && *pc == 0x00818a8cu)
            return host->resume_slot_start(cpu, pc, steps, write_epoch, dynamic_epoch, result);
    }
    return false;
}

bool Lufia2ResumeBattleEffectCommand(const BattleScriptFrameHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x818aa7u;
    for (;;) {
        if (*pc != site || cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 2u, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x80u, 2u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xecu))
            return false;
        RunBattleScriptOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
            0x80u, 3u, host->command_opcode);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (host->dispatch_owned && *pc == 0x818a95u) {
            if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    host->dispatch_owned)) {
                if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
            } else if (host->resume_dispatch(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result)) {
                return true;
            }
        }
        if (host->resume_command && *pc == 0x818aa4u) {
            if (host->resume_command(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (host->run_span && Lufia2ResumeBattleScriptYield(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x819df6u) {
                if (host->resume_sprites(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == site)
                    continue;
            }
        }
        return false;
    }
}

bool Lufia2RunBattleScriptSlotSetup(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t entry = 0x818a76u;
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;

    const uint8_t signature[] = {0xa9u, 30u, 0x8du, 0xebu, 0x15u, 0xa0u, 0x8fu, 0x4fu};
    static const uint8_t lengths[] = {2u, 3u, 3u};
    static const uint8_t cycles[] = {2u, 4u, 3u};
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;

    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, lengths[index], *steps, cap))
            return false;
        registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        RunBattleScriptOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
            signature[position], cycles[index], Lufia2DecompRunNativeRomControl);
        position += lengths[index];
    }
    return true;
}

#endif
