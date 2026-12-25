#include "menu_presentation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "boundary_opcode.h"

static bool ResumeDirectPaletteFadeExit(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const uint32_t sites[] = {
        0x868b30u, 0x868b31u, 0x82871fu, 0x829b0fu,
        0x82a441u, 0x82a443u, 0x828b08u, 0x828b0au,
    };
    for (unsigned index = 0u; index < sizeof sites / sizeof sites[0]; ++index) {
        const uint32_t site = sites[index];
        if (*pc != site || !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return host->resume_input(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeMenuPaletteFade(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if ((*pc != 0x868b27u && *pc != 0x868b2bu) ||
        !cpu->ram || cpu->S != 0x1feeu || cpu->PB != 0x86u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff0u) != 0x82871eu ||
        cpu->ram[0x1ff3u] != 0x0eu || cpu->ram[0x1ff4u] != 0x9bu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    const long cap = timing->step_cap();
    while (*pc == 0x868b2bu || *pc == 0x868b2eu) {
        const uint32_t site = *pc;
        if (!host->boundary_ready_with_hook(cpu, site, 1u, *steps, cap,
                host->owns_fade_hook))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc == 0x868b30u && host->resume_input)
        return ResumeDirectPaletteFadeExit(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (*pc != 0x868b27u)
        return false;
    const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x868b55u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, host->run_fade_boundary);
    if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (*pc == 0x868b48u)
        return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    return host->resume_sprite_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeMenuPaletteCursor(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x828b22u || !cpu->ram || cpu->PB != 0x82u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff7u] != 0x98u || cpu->ram[0x1ff8u] != 0x9au ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    const bool palette = stack == 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0x45u && cpu->ram[0x1ff6u] == 0xa4u;
    const bool category = stack == 0x1ff2u &&
        ((cpu->ram[0x1ff3u] == 0x2au && cpu->ram[0x1ff4u] == 0xbfu) ||
         (cpu->ram[0x1ff3u] == 0x9eu && cpu->ram[0x1ff4u] == 0xa8u)) &&
        cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u;
    if (!palette && !category)
        return false;
    const long cap = timing->step_cap();
    while (!timing->finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x828b0cu || site == 0x828b1cu)
            return host->resume_input(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (site == 0x828b36u)
            return host->redraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        const bool sound = (site >= 0x80953bu && site <= 0x809553u) ||
            (site >= 0x8099fdu && site <= 0x809a33u);
        const bool cursor = (site >= 0x828720u && site <= 0x828827u) ||
            (site >= 0x828892u && site <= 0x82891du) ||
            (site >= 0x828000u && site <= 0x828027u);
        const bool menu_loop = (palette && (site == 0x82a446u || site == 0x82a441u ||
            site == 0x82a443u)) || (category && ((site >= 0x82bf28u && site <= 0x82bf3fu) ||
            (site >= 0x82a89cu && site <= 0x82a8b7u)));
        const bool input = (site >= 0x828b22u && site <= 0x828b4au) ||
            site == 0x828b08u || site == 0x828b0au || menu_loop;
        if ((!sound && !cursor && !input) || cpu->S < 0x1fc0u ||
            cpu->S > stack + (menu_loop ? 2u : 0u) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        if (sound && timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->owns_sound_hook))
            continue;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S + 2u > stack +
                (site == 0x828b44u || site == 0x828b47u || site == 0x828b4au ? 2u : 0u) ||
                timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > stack || timing->owner_crossed(cpu->S + 3u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, host->run_palette_panel);
    }
    return true;
}

static bool ResumeEquipmentSlide(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x828b07u || !cpu->ram || cpu->S != 0x1fecu || cpu->PB != 0x82u ||
        cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1fedu] != 0xf8u || cpu->ram[0x1feeu] != 0x89u ||
        cpu->ram[0x1fefu] != 0xc2u || cpu->ram[0x1ff0u] != 0x9fu ||
        cpu->ram[0x1ff1u] != 0x1au || cpu->ram[0x1ff2u] != 0xb8u ||
        cpu->ram[0x1ff3u] != 0xe3u || cpu->ram[0x1ff4u] != 0xb7u)
        return false;
    const long cap = timing->step_cap();
    while (!timing->finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x828b0cu || site == 0x828b1cu)
            return host->resume_input(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        const bool redraw = (site >= 0x829fc3u && site <= 0x829ffau) ||
            (site >= 0x8283b5u && site <= 0x82841du) ||
            (site >= 0x82810eu && site <= 0x828258u) ||
            (site >= 0x828c43u && site <= 0x828ce8u) ||
            (site >= 0x868cf5u && site <= 0x868d46u) ||
            (site >= 0x82be04u && site <= 0x82be70u) ||
            (site >= 0x829302u && site <= 0x829312u) ||
            (site >= 0x82bc96u && site <= 0x82bcb5u) ||
            (site >= 0x828579u && site <= 0x8285d1u) ||
            (site >= 0x8293f6u && site <= 0x82942eu) ||
            (site >= 0x81f1abu && site <= 0x81f2e6u) ||
            (site >= 0x808878u && site <= 0x808e15u) ||
            (site >= 0x82b81bu && site <= 0x82b882u);
        const bool returning = site == 0x828b07u || site == 0x8289f9u ||
            site == 0x828b08u || site == 0x828b0au;
        bool (*owns_hook)(uint32_t, InterpPreOpcodeHook) = NULL;
        if (site == 0x868333u || site == 0x868352u || site == 0x8682fcu)
            owns_hook = host->owns_select_hook;
        if (site >= 0x8283b5u && site <= 0x8283e9u)
            owns_hook = host->owns_rectangle_hook;
        const uint16_t stack_limit = site == 0x82b81bu ? 0x1ff2u : 0x1ff0u;
        if ((!redraw && !returning) || cpu->S < 0x1fc0u || cpu->S > stack_limit ||
            !host->boundary_ready_with_hook(cpu, site, 1u, *steps, cap, owns_hook))
            return false;
        if (owns_hook && timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook))
            continue;
        if (site == 0x808922u && host->owns_window_number_hook &&
            timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_window_number_hook))
            continue;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S + 2u > (site == 0x829ffau ? 0x1ff2u : 0x1ff0u) ||
                timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S + 3u > 0x1ff0u || timing->owner_crossed(cpu->S + 3u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, host->run_palette_panel);
    }
    return true;
}

static bool ResumeMenuMosaic(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x8297f8u || (stack != 0x1ff2u && stack != 0x1feau) ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D)
        return false;

    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x8297ecu, 0x8297ffu))
        return true;
    if (*pc == 0x8297f4u && cpu->S == stack) {
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x868b55u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b55u)
            return host->resume_sprite_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        return false;
    }

    if (*pc != 0x8297ffu || cpu->S != stack + 2u || timing->owner_crossed(cpu->S + 2u) ||
        !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    timing->run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeMenuSpriteMotion(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x829396u || !cpu->ram || stack != 0x1fecu ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x10u ||
        cpu->ram[stack + 2u] != 0xacu || timing->owner_crossed(stack + 2u))
        return false;

    while (cpu->S == stack) {
        const uint32_t site = *pc;
        if (site == 0x829392u) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x868b55u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b55u)
                return host->resume_sprite_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        const bool poll = site == 0x829396u || site == 0x829384u;
        uint8_t opcode;
        unsigned length;
        switch (site) {
        case 0x829380u: opcode = 0x22u; length = 4u; break;
        case 0x829384u: opcode = 0xadu; length = 14u; break;
        case 0x829396u: opcode = 0xadu; length = 5u; break;
        case 0x82939bu: opcode = 0x60u; length = 1u; break;
        default:
            if (timing->run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x829384u, 0x829392u))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (!timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart || BoundarySkipsInstruction(&registers))
            return false;
        if (opcode == 0x22u &&
            (Lufia2CodeByteDiffers(cart, offset + 1u, 0x4bu) || Lufia2CodeByteDiffers(cart, offset + 2u, 0x8bu) ||
             Lufia2CodeByteDiffers(cart, offset + 3u, 0x82u)))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, poll ? host->poll_sprite_motion : NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (opcode == 0x22u &&
            host->reset_buttons(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeMenuSpriteWait(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc == 0x868b55u && host->resume_sprite_frame)
        return host->resume_sprite_frame(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x829396u && host->poll_sprite_motion &&
        ResumeMenuSpriteMotion(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return *pc == 0x8297f8u && ResumeMenuMosaic(host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeMenuPanelWait(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (ResumeEquipmentSlide(host, cpu, pc, steps, write_epoch, dynamic_epoch, result) ||
        ResumeMenuPaletteCursor(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    switch (*pc) {
    case 0x82bf1fu:
    case 0x82bf23u:
    case 0x82bf4fu:
    case 0x82bf66u:
    case 0x82bf72u:
        return host->resume_palette_panel(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result);
    default:
        return false;
    }
}

bool Lufia2ResumeMenuFadeReturn(const MenuFadeContinuationHost *host, uint32_t entry, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (Lufia2ResumeMenuDisplayFade(&host->display, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if ((*pc == 0x868b2bu || *pc == 0x868b27u) && host->palette &&
        Lufia2ResumeMenuPaletteFade(host->palette, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (entry != 0x868b4eu && entry != 0x868b50u)
        return false;
    if (*pc == 0x82ec53u && host->resume_name_choice) {
        if (host->resume_name_choice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        return host->resume_name_parent(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    return (*pc == 0x82bf23u || *pc == 0x82bf72u) && host->resume_palette_panel &&
        host->resume_palette_panel(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif
