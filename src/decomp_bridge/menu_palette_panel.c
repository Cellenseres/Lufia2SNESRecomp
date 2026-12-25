#include "menu_palette_panel.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "native_continuation.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "palette_counter_continuation.h"

int Lufia2RunMenuDisplayFadeBoundary(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (opcode == 0x22u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x868b55u, true);
    return Lufia2DecompRunReturn(registers, site, opcode, true, registers->mf, registers->xf);
}

bool Lufia2ResumeMenuDisplayFade(const MenuDisplayFadeHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = *pc == 0x868b3du ? 0x868b41u : *pc;
    if (*pc != 0x868b3du &&
        ((entry != 0x868b2bu && entry != 0x868b41u) ||
         !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_fade_hook)))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == entry - 4u) {
        const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x868b55u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2RunMenuDisplayFadeBoundary);
        if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (frame == DIRECT_FIELD_CALL_HANDOFF) {
            if (host->resume_wait && *pc == 0x868b48u)
                return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (host->resume_sprite_frame && *pc == 0x868b55u)
                return host->resume_sprite_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        }
        return false;
    }
    const uint32_t site = entry + 6u;
    if (*pc != site || cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u) ||
        !timing->boundary_ready(cpu, site, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;
    timing->run_boundary(cpu, &registers, site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2RunMenuDisplayFadeBoundary);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

int Lufia2RunMenuPalettePanelSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (site == 0x8690ccu || (site >= 0x86911fu && site <= 0x869164u))
        return Lufia2RunPaletteCounterSpan(registers, cpu, site, opcode, dynamic_epoch,
            write_epoch, room, steps);
    return Lufia2RunNativeContinuation(registers, cpu, site, dynamic_epoch,
        write_epoch, true, room, steps);
}

bool Lufia2MenuWindowCounterCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || cpu->DB != 0x83u ||
        (stack != 0x1ff0u && stack != 0x1ff2u) ||
        cpu->ram[0x1ff5u] != 0xb3u || cpu->ram[0x1ff6u] != 0xa4u ||
        cpu->ram[0x1ff7u] != 0x98u || cpu->ram[0x1ff8u] != 0x9au ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    if (stack == 0x1ff0u)
        return cpu->ram[0x1ff1u] == 0x97u && cpu->ram[0x1ff2u] == 0x99u &&
            cpu->ram[0x1ff3u] == 0xb3u && cpu->ram[0x1ff4u] == 0xb6u;
    return (cpu->ram[0x1ff3u] == 0xc4u && cpu->ram[0x1ff4u] == 0xb6u) ||
        (cpu->ram[0x1ff3u] == 0x06u && cpu->ram[0x1ff4u] == 0xa7u);
}

bool Lufia2ResumeMenuPalettePanel(const MenuPalettePanelHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->ram ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const bool window = *pc == 0x82810bu && Lufia2MenuWindowCounterCaller(cpu, cpu->S);
    const bool options_entry = *pc == 0x82bf1fu || *pc == 0x82bf23u ||
        *pc == 0x82bf4fu || *pc == 0x82bf66u || *pc == 0x82bf72u;
    const bool options = options_entry && cpu->S == 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u &&
        cpu->ram[0x1ff7u] == 0x98u && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
    if (!window && !options && (*pc != 0x828068u || cpu->S != 0x1feeu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fefu) != 0x868ff4u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff2u) != 0x829af9u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u))
        return false;
    while (!timing->finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (host->resume_input && (window || options) && (site == 0x828b0cu || site == 0x828b1cu))
            return host->resume_input(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (host->redraw && (window || options) && site == 0x828b36u)
            return host->redraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (host->resume_slide && window && site == 0x828b06u)
            return host->resume_slide(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (site == 0x868b55u)
            return host->resume_sprite_frame(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (options && site == 0x868b48u)
            return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (options && (site == 0x82bf23u || site == 0x82bf72u)) {
            if (!timing->boundary_ready(cpu, site, 3u, *steps, cap))
                return false;
            Interp816 registers = timing->make_registers(cpu, site);
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x20u, 3u, &offset);
            const uint16_t target = site == 0x82bf23u ? 0xa023u : 0x838fu;
            if (!cart || BoundarySkipsInstruction(&registers) ||
                Lufia2CodeByteDiffers(cart, offset + 1u, (uint8_t)target) ||
                Lufia2CodeByteDiffers(cart, offset + 2u, target >> 8))
                return false;
            timing->run_accounted_span(cpu, &registers, pc, 0x20u, steps, cap,
                write_epoch, dynamic_epoch, NULL);
            continue;
        }
        if (options && site >= 0x8293c2u && site <= 0x8293ceu) {
            const unsigned saved_bytes = site == 0x8293c3u || site == 0x8293cdu
                ? 1u : (site >= 0x8293c4u && site <= 0x8293ccu ? 2u : 0u);
            const uint16_t stack = cpu->S + saved_bytes;
            if (cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag ||
                (stack != 0x1feeu && stack != 0x1ff0u) ||
                cpu->ram[stack + 1u] != 0xb3u || cpu->ram[stack + 2u] != 0x83u)
                return false;
            if (site >= 0x8293ccu) {
                if (host->frame_return(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == site)
                    return false;
                continue;
            }
            bool (*owns_hook)(uint32_t, InterpPreOpcodeHook) = site <= 0x8293c4u
                ? host->owns_save_wait : host->owns_world_wait;
            if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook))
                continue;
            if (!host->boundary_ready_with_hook(cpu, site, 1u, *steps, cap, owns_hook))
                return false;
            Interp816 registers = timing->make_registers(cpu, site);
            uint8_t opcode;
            if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode))
                return false;
            timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
            continue;
        }
        const bool option_row = options && ((site >= 0x82bf1fu && site <= 0x82bfbeu) ||
            (site >= 0x82a023u && site <= 0x82a0e2u) ||
            (site >= 0x82838fu && site <= 0x82841du) ||
            (site >= 0x868b32u && site <= 0x868b54u) ||
            site == 0x828b08u || site == 0x828b0au);
        const bool option_sound = options && ((site >= 0x80953bu && site <= 0x809553u) ||
            (site >= 0x809623u && site <= 0x809633u) ||
            (site >= 0x8099fdu && site <= 0x809a33u));
        const bool panel =
            (site >= 0x829afau && site <= 0x829b50u) ||
            (site >= 0x8690c0u && site <= 0x8690d2u) ||
            (site >= 0x86911fu && site <= 0x869164u) ||
            (site >= 0x829214u && site <= 0x82922cu) ||
            (site >= 0x82810eu && site <= 0x828258u) ||
            (site >= 0x828000u && site <= 0x828043u) ||
            (site >= 0x8288cbu && site <= 0x82897cu) ||
            (site >= 0x82c5afu && site <= 0x82c5f2u) ||
            (site >= 0x82a318u && site <= 0x82a431u) ||
            (site >= 0x8294c0u && site <= 0x82950du) ||
            (site >= 0x808878u && site <= 0x808e15u) ||
            (site >= 0x8293f6u && site <= 0x82942eu) ||
            (site >= 0x82999bu && site <= 0x8299f2u) ||
            (site >= 0x828704u && site <= 0x82871fu) ||
            (site >= 0x868bcfu && site <= 0x868d46u) ||
            (site >= 0x868b1cu && site <= 0x868b2au) ||
            site == 0x828068u || site == 0x868ff5u;
        const bool window_caller = window && ((site >= 0x82810bu && site <= 0x82810du) ||
            site == 0x828b08u ||
            site == 0x828b0au || (site >= 0x82a707u && site <= 0x82a710u) ||
            (site >= 0x82a4b4u && site <= 0x82a4bdu) ||
            (site >= 0x82a441u && site <= 0x82a443u) ||
            (site >= 0x8ee710u && site <= 0x8ee750u) ||
            (site >= 0x829998u && site <= 0x82999au) ||
            (site >= 0x82b685u && site <= 0x82b6e0u) ||
            (site >= 0x829246u && site <= 0x829282u) ||
            (site >= 0x8289fau && site <= 0x828afcu));
        const uint16_t stack_limit = window ? 0x1ff6u : 0x1ff4u;
        if ((!panel && !window_caller && !option_row && !option_sound) ||
            cpu->S < 0x1f80u || cpu->S > stack_limit ||
            !host->boundary_ready_with_hook(cpu, site, 1u, *steps, cap,
                option_sound ? host->owns_sound : host->owns_panel))
            return false;
        if (option_sound && timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->owns_sound))
            continue;
        if (site == 0x82803du)
            host->correct_sound_target(cpu, site);
        if (host->owns_window_number && site == 0x808922u &&
            timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_window_number))
            continue;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S + 2u > stack_limit || timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > stack_limit || timing->owner_crossed(cpu->S + 3u))))
            return false;
        const DirectAccountedSpan span = host->cursor_span && window && site >= 0x828aa6u && site <= 0x828ad6u
            ? host->cursor_span : Lufia2RunMenuPalettePanelSpan;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, span);
    }
    return true;
}
#endif
