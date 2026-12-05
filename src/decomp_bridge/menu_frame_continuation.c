#include "menu_frame_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "frame_return_host.h"
#include "menu_display_opcode.h"
#include "native_rom_control.h"

static bool ReadMenuDisplayOpcode(CpuState *cpu, uint32_t site, long steps, long cap,
    unsigned min_stack, unsigned max_stack, Interp816 *registers, uint8_t *opcode) {
    if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, steps, cap) ||
        cpu->S < min_stack || cpu->S > max_stack ||
        !lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, registers, opcode))
        return false;
    return MenuDisplayOpcodeAllowed(cpu, *opcode, max_stack);
}

static bool MenuSpriteSlideParent(const MenuSpriteFrameHost *host, const CpuState *cpu, uint16_t stack) {
    return stack >= 0x1fd4u && stack <= 0x1fedu && host->panel_caller &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x828b05u &&
        host->panel_caller(cpu, stack + 3u);
}

static bool MenuSpriteFrameParent(const MenuSpriteFrameHost *host, const CpuState *cpu, uint16_t stack) {
    if (stack == 0x1fe5u && Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x828b3fu &&
        cpu->ram[stack + 4u] == 0x67u && cpu->ram[stack + 5u] == 0x92u &&
        cpu->ram[stack + 6u] == 0xa3u)
        return true;
    if (MenuSpriteSlideParent(host, cpu, stack))
        return true;
    return cpu->ram && stack >= 0x1fe7u && stack <= 0x1ff1u && (stack & 1u) &&
        (Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x828b3fu ||
         Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x829395u ||
         Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x8297f7u ||
         Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) == 0x868b40u ||
         (stack == 0x1febu &&
          Lufia2DecompStackLongReturn(cpu->ram + 0x1fecu) == 0x868b2au &&
          Lufia2DecompStackLongReturn(cpu->ram + 0x1ff0u) == 0x82871eu &&
          cpu->ram[0x1ff3u] == 0x0eu && cpu->ram[0x1ff4u] == 0x9bu &&
          Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u));
}


static bool MenuSpriteBank86Parent(const CpuState *cpu, uint16_t stack) {
    if (stack < 0x1fd8u || stack > 0x1fe0u)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    const uint32_t caller = Lufia2DecompStackLongReturn(saved);
    switch (stack) {
    case 0x1fd8u:
        return caller == 0x828b3fu && saved[3] == 0x67u && saved[4] == 0x92u;
    case 0x1fdcu:
        return caller == 0x868b2au && saved[3] == 0xa5u &&
            Lufia2DecompStackLongReturn(saved + 4u) == 0x82871eu;
    case 0x1fdeu:
        return caller == 0x828b3fu && saved[3] == 0x1eu && saved[4] == 0xa7u;
    case 0x1fe0u:
        return (caller == 0x828b3fu && saved[3] == 0x62u && saved[4] == 0xa6u && saved[5] == 0xb3u) ||
            (caller == 0x868b40u && saved[3] == 0x25u &&
             Lufia2DecompStackLongReturn(saved + 4u) == 0x82a468u);
    default:
        return false;
    }
}

bool Lufia2ResumeMenuSpriteFrame(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const MenuSpriteFrameHost *host) {
    const bool resuming = *pc == 0x868b7au;
    const uint16_t parent = resuming ? cpu->S + 8u : cpu->S;
    if ((!resuming && *pc != 0x868b55u) || !cpu->ram || cpu->PB != 0x86u ||
        !cpu->m_flag || cpu->x_flag != resuming || cpu->D || cpu->_flag_D)
        return false;
    const bool menu_opening = !resuming && cpu->DB == 0x86u &&
        (MenuSpriteBank86Parent(cpu, parent) || MenuSpriteSlideParent(host, cpu, parent));
    if (!menu_opening && (cpu->DB != 0x83u || !MenuSpriteFrameParent(host, cpu, parent)))
        return false;
    if (resuming && (cpu->S != 0x1fe3u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fe4u) != 0x868b5fu))
        return false;
    while (*pc >= 0x868b55u && *pc <= 0x868d46u) {
        const uint32_t site = *pc;
        Interp816 registers;
        uint8_t opcode;
        if (!ReadMenuDisplayOpcode(cpu, site, *steps, cap, parent - 24u, parent,
                &registers, &opcode))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, host->batch);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x868b48u || cpu->S != parent - 7u ||
        cpu->ram[cpu->S + 1u] != 0x6eu || cpu->ram[cpu->S + 2u] != 0x8bu)
        return false;
    return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeMenuWindowString(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const MenuWindowFrameHost *host) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x8088aau || (stack != 0x1fe9u && stack != 0x1fe5u) ||
        cpu->PB != 0x80u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 7u) != 0x82932au ||
        cpu->ram[stack + 10u] != 0x38u || cpu->ram[stack + 11u] != 0x8bu)
        return false;
    const uint16_t restore_stack = stack + 9u;
    while (*pc >= 0x808878u && *pc <= 0x808e15u) {
        const uint32_t site = *pc;
        Interp816 registers;
        uint8_t opcode;
        if (!ReadMenuDisplayOpcode(cpu, site, *steps, cap, stack - 24u, restore_stack,
                &registers, &opcode))
            return false;
        if (site == 0x808922u && host->has_hook(site, host->number_hook)) {
            if (*steps < 0 || lufia2_direct_continuation_runtime.step_cap() - *steps < 16 ||
                *lufia2_frame_return_host.continuous_read_epoch > UINT64_MAX - 16u)
                return false;
            if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->number_hook)) {
                if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                continue;
            }
            registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
            registers.write_word = host->write_word;
        }
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, host->batch);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeMenuWindowRequestReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x82932bu || cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag ||
        cpu->S > 0x1ffdu || cpu->ram[cpu->S + 1u] != 0x38u || cpu->ram[cpu->S + 2u] != 0x8bu)
        return false;
    return lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, 0x82932bu, 0x82932fu);
}
#endif
