#include "menu_redraw.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <assert.h>

#include "boundary_opcode.h"
#include "direct_continuation_runtime.h"
#include "native_span_bus.h"
#include "phase_boundaries.h"

static bool RunMenuRedrawCursorBlink(const MenuRedrawHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x82c627u;
    if (*pc != entry || cpu->PB != 0x82u || !cpu->ram || cpu->S > 0x1ffdu ||
        cpu->ram[cpu->S + 1u] != 0x3bu || cpu->ram[cpu->S + 2u] != 0x8bu ||
        lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) || cap - *steps < 13 ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, entry, 32u, *steps, cap))
        return false;

    if (!host->run_span(cpu, pc, 0xadu, steps,
            write_epoch, dynamic_epoch, host->blink))
        return false;
    assert(*pc == 0x828b3cu);
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeMenuClearCarry(const MenuRedrawHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const DirectFieldCallFlow cursor = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x828720u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunMenuInputBoundary);
    if (cursor == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (cursor != DIRECT_FIELD_CALL_NEXT || *pc != 0x828b25u)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const bool returning = site == 0x828b44u || site == 0x828b47u || site == 0x828b4au;
        const bool selecting = (site >= 0x828b25u && site <= 0x828b34u) ||
            site == 0x828b42u || site == 0x828b45u || site == 0x828b48u;
        if ((!selecting && !returning) || (returning && (cpu->S > 0x1ffdu ||
             lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u))) ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !lufia2_direct_continuation_runtime.find_opcode(cpu, site, &opcode) ||
            (returning && opcode != 0x60u) || (!returning && opcode != 0xb0u && opcode != 0xc9u &&
             opcode != 0xd0u && opcode != 0xbdu && opcode != 0x0au && opcode != 0x80u && opcode != 0xa9u))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (returning) {
            if (*pc == 0x82ec0du)
                return host->name_choice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            return host->shop_choice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        }
    }
}

bool Lufia2RunMenuRedraw(const MenuRedrawHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x828b20u && *pc != 0x828b36u) ||
        cpu->PB != 0x82u || cpu->m_flag != 1u || cpu->x_flag)
        return false;
    if (*pc == 0x828b20u) {
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 2u, *steps, step_cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xb0u, 2u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x14u))
            return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, *pc, 0xb0u, 2u + registers.c,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunMenuInputBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (*pc == 0x828b22u && ResumeMenuClearCarry(host, cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result))
            return true;
    }

    static const struct {
        uint32_t site;
        uint32_t target;
        uint8_t frame_size;
    } calls[] = {
        {0x828b36u, 0x829313u, 2u},
        {0x828b39u, 0x82c627u, 2u},
        {0x828b3cu, 0x868b55u, 3u},
    };
    for (unsigned i = 0; i < sizeof calls / sizeof calls[0]; ++i) {
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc != calls[i].site || cpu->PB != 0x82u || cpu->m_flag != 1u || cpu->x_flag)
            return false;
        const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc, calls[i].target,
            calls[i].frame_size, steps, step_cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunMenuInputBoundary);
        if (host->run_span && flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x82c627u) {
            if (RunMenuRedrawCursorBlink(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x828b3cu)
                continue;
            return false;
        }
        if (flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x829313u) {
            if (host->window_request(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x828b39u)
                continue;
            return false;
        }
        if (host->sprite_frame && flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b55u)
            return host->sprite_frame(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
        if (host->menu_wait && flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b48u)
            return host->menu_wait(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
        if (flow != DIRECT_FIELD_CALL_NEXT)
            return flow == DIRECT_FIELD_CALL_FINISHED;
    }
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result);
}

#endif
