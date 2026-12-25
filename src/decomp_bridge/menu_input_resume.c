#include "menu_input_resume.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "frame_returns.h"
#include "phase_boundaries.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static bool RunMenuCursorPrefix(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } prefix[] = {
        {0x828b0cu, 0x14a9u, 0xaeu, 3u, 5u},
        {0x828b0fu, 0x0000u, 0xcau, 1u, 2u},
        {0x828b10u, 0x0000u, 0xcau, 1u, 2u},
        {0x828b11u, 0x0000u, 0xcau, 1u, 2u},
        {0x828b12u, 0x0000u, 0xcau, 1u, 2u},
        {0x828b13u, 0x0000u, 0xcau, 1u, 2u},
        {0x828b14u, 0x14c1u, 0xbdu, 3u, 4u},
        {0x828b17u, 0x0001u, 0x29u, 2u, 2u},
        {0x828b19u, 0x14c1u, 0x9du, 3u, 6u},
    };
    const uint32_t data_bank = (uint32_t)cpu->DB << 16;
    if (!Lufia2DecompIsWramByte(data_bank | 0x14aau))
        return false;
    for (unsigned index = 0u; index < sizeof prefix / sizeof prefix[0]; ++index) {
        const uint32_t site = prefix[index].site;
        const unsigned length = prefix[index].length;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, prefix[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(prefix[index].operand >> (8u * (byte - 1u)))))
                return false;
        const bool indexed_read = site == 0x828b14u;
        if ((indexed_read || site == 0x828b19u) &&
            !Lufia2DecompIsWramByte((data_bank | 0x14c1u) + cpu->X))
            return false;
        const bool page_crossed = ((0x14c1u + cpu->X) >> 8) != (0x14c1u >> 8);
        const unsigned cycles = prefix[index].cycles + (indexed_read && page_crossed);
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, prefix[index].opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunMenuInputBoundary);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
    return true;
}

static bool RunMenuButtonsMasks(const MenuInputResumeHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    for (unsigned span = 0u; span < 13u; ++span) {
        const uint32_t site = *pc;
        const bool returning = site == 0x828c35u;
        if (!returning && (site < 0x828b51u || site >= 0x828c35u || (site - 0x828b51u) % 19u))
            return false;
        const uint32_t end = returning ? 0x828c43u : 0x828c35u;
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, end - site, *steps, step_cap) ||
            (returning && step_cap - *steps < 6))
            return false;

        if (!host->button_span(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, returning))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (returning)
            return host->redraw(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    }
    return false;
}

bool Lufia2RunMenuButtonsReset(const MenuInputResumeHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x828b4bu || cpu->PB != 0x82u || !cpu->m_flag ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x14acu))
        return false;
    for (unsigned byte = 0u; byte < 2u; ++byte) {
        const uint32_t site = 0x828b4bu + 3u * byte;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 3u, *steps, step_cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x9cu, 3u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xabu + byte) || Lufia2CodeByteDiffers(cart, offset + 2u, 0x14u))
            return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, 0x9cu, 4u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return host->button_span &&
        RunMenuButtonsMasks(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2RunMenuInputResume(const MenuInputResumeHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x828b40u && *pc != 0x828b0cu && *pc != 0x828b1cu && *pc != 0x828b20u) ||
        !host->ready(cpu))
        return false;

    if (*pc == 0x828b40u) {
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 2u, *steps, step_cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x80u, 2u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xcau))
            return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, *pc, 0x80u, 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunMenuInputBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }

    if (*pc == 0x828b0cu) {
        if (!Lufia2DecompFrameRangeAllows(*pc, 0x828b1cu, host->cursor_owned) ||
            (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                 host->cursor_owned) &&
             !RunMenuCursorPrefix(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch)))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    if (*pc == 0x828b20u)
        return host->redraw(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
    if (*pc != 0x828b1cu)
        return false;

    const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x828b4bu,
        3u, steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunMenuInputBoundary);
    if (flow == DIRECT_FIELD_CALL_FINISHED ||
        lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x828b4bu)
        return Lufia2RunMenuButtonsReset(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    return flow == DIRECT_FIELD_CALL_NEXT &&
        host->redraw(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}

#endif
