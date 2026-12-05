#include "menu_panel_slide.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"

typedef struct MenuSlideCaller {
    uint16_t stack;
    uint32_t caller;
    uint32_t parent;
} MenuSlideCaller;

static bool WorldMenuSlideCaller(const CpuState *cpu, uint16_t stack,
    const MenuSlideCaller *callers, unsigned count) {
    if (Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 3u);
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + stack + 6u);
    for (unsigned index = 0u; index < count; ++index)
        if (callers[index].stack == stack && callers[index].caller == caller && callers[index].parent == parent)
            return true;
    return false;
}

bool Lufia2PanelVerticalSlideCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || stack < 0x1fd7u || stack > 0x1feeu ||
        cpu->ram[stack + 1u] != 0x9au || cpu->ram[stack + 2u] != 0x8au)
        return false;
    if (cpu->DB == 0x86u)
        return stack == 0x1fd7u &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 3u) == 0xb089f8u &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 6u) == 0xac029cu &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x0683a6u;
    if (cpu->DB == 0x8bu)
        return stack == 0x1fe5u &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 3u) == 0xcc89f8u &&
            Lufia2DecompStackLongReturn(cpu->ram + stack + 6u) == 0xdfc6d8u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x3780a3u;
    if (cpu->DB != 0x83u)
        return false;
    static const MenuSlideCaller callers[] = {
        {0x1fe4u, 0xb089f8u, 0xb4989cu},
        {0x1fe8u, 0x7cb54cu, 0xa772abu},
        {0x1fecu, 0xdca7e8u, 0xb3aba6u},
        {0x1feeu, 0x5da7e8u, 0xa4b3a6u},
    };
    if (WorldMenuSlideCaller(cpu, stack, callers, sizeof callers / sizeof callers[0]))
        return true;
    switch (stack) {
    case 0x1fe6u:
        return cpu->ram[0x1fe9u] == 0xf8u && cpu->ram[0x1feau] == 0x89u &&
            cpu->ram[0x1febu] == 0xb0u && cpu->ram[0x1fecu] == 0x9cu &&
            cpu->ram[0x1fedu] == 0x02u && cpu->ram[0x1feeu] == 0xacu;
    case 0x1fe8u:
        return cpu->ram[0x1febu] == 0xd0u && cpu->ram[0x1fecu] == 0x92u &&
            cpu->ram[0x1fedu] == 0x15u && cpu->ram[0x1feeu] == 0xacu &&
            cpu->ram[0x1fefu] == 0x70u && cpu->ram[0x1ff0u] == 0xabu;
    case 0x1feau:
    case 0x1fecu:
        return cpu->ram[stack + 3u] == 0xf8u && cpu->ram[stack + 4u] == 0x89u &&
            cpu->ram[stack + 5u] == (stack == 0x1fecu ? 0x0au : 0xc2u) &&
            cpu->ram[stack + 6u] == 0x9fu;
    default:
        return false;
    }
}

static bool Bank86HorizontalSlideCaller(const CpuState *cpu, uint16_t stack);

bool Lufia2PanelHorizontalSlideCaller(const CpuState *cpu, uint16_t stack) {
    if (cpu->ram && cpu->DB == 0x86u)
        return Bank86HorizontalSlideCaller(cpu, stack);
    if (!cpu->ram || cpu->DB != 0x83u || stack < 0x1fe8u || stack > 0x1ff0u ||
        cpu->ram[stack + 1u] != 0xd5u || cpu->ram[stack + 2u] != 0x8au)
        return false;
    static const MenuSlideCaller callers[] = {
        {0x1fe8u, 0x7cb54cu, 0xa772abu},
        {0x1fecu, 0xd99c6fu, 0xb3aba6u},
        {0x1fecu, 0x5da7e8u, 0xb3aba6u},
    };
    if (WorldMenuSlideCaller(cpu, stack, callers, sizeof callers / sizeof callers[0]))
        return true;
    if (stack != 0x1fecu && stack != 0x1feeu && stack != 0x1ff0u)
        return false;
    if (stack == 0x1feeu)
        return cpu->ram[0x1ff1u] == 0xe8u && cpu->ram[0x1ff2u] == 0xa7u &&
            cpu->ram[0x1ff3u] == 0x5du && cpu->ram[0x1ff4u] == 0xa6u &&
            cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
    if (stack == 0x1ff0u)
        return cpu->ram[0x1ff3u] == 0xe2u && cpu->ram[0x1ff4u] == 0xb6u &&
            cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
    return cpu->ram[0x1fefu] == 0xf8u && cpu->ram[0x1ff0u] == 0x89u &&
        cpu->ram[0x1ff1u] == 0x0au && cpu->ram[0x1ff2u] == 0x9fu &&
        ((cpu->ram[0x1ff3u] == 0x7eu && cpu->ram[0x1ff4u] == 0xb6u) ||
         (cpu->ram[0x1ff3u] == 0x00u && cpu->ram[0x1ff4u] == 0xb3u));
}

static bool MenuSlideFrameWaitCaller(const CpuState *cpu, uint32_t site, uint16_t stack) {
    return site == 0x868b48u && cpu->S == stack - 10u &&
        cpu->ram[cpu->S + 1u] == 0x6eu && cpu->ram[cpu->S + 2u] == 0x8bu &&
        Lufia2DecompStackLongReturn(cpu->ram + stack - 2u) == 0x828b05u;
}

bool Lufia2ResumeVerticalMenuSlide(DirectAccountedSpan span, MenuSlideChild resume_sprite_frame,
    MenuSlideChild resume_frame_wait, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x828b06u || !Lufia2PanelVerticalSlideCaller(cpu, stack) || cpu->PB != 0x82u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || lufia2_direct_continuation_runtime.owner_crossed(stack + 2u))
        return false;
    while (!lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x868b55u)
            return resume_sprite_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (cpu->DB != 0x83u && (site == 0x828a7eu || site == 0x828a98u)) {
            const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
            const uint32_t target = site == 0x828a7eu ? 0x828ad8u : 0x828afau;
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (resume_frame_wait && child == DIRECT_FIELD_CALL_HANDOFF && site == 0x828a98u &&
                MenuSlideFrameWaitCaller(cpu, *pc, stack))
                return resume_frame_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
            if (child != DIRECT_FIELD_CALL_DECLINED || cpu->DB != 0x86u)
                return false;
        }
        const bool moving = site >= 0x828a75u && site <= 0x828a9bu;
        const bool correction = site >= 0x828ad8u && site <= 0x828ae8u;
        const bool frame = site >= 0x828afau && site <= 0x828b06u;
        if ((!moving && !correction && !frame) || cpu->S < stack ||
            cpu->S > stack + 2u || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu || opcode == 0x6bu ||
            (opcode == 0x20u && site != 0x828a7eu && site != 0x828a98u) ||
            (opcode == 0x22u && site != 0x828b02u) ||
            (opcode == 0x60u && (cpu->S + 2u > stack + 2u || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u))))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, span);
    }
    return true;
}

static bool ShopHorizontalSlideCaller(const CpuState *cpu, uint16_t stack) {
    if ((stack != 0x1fedu && stack != 0x1fefu) ||
        cpu->ram[stack + 1u] != 0xd5u || cpu->ram[stack + 2u] != 0x8au)
        return false;
    const bool nested = cpu->ram[0x1ff2u] == 0x9cu && cpu->ram[0x1ff3u] == 0xdbu &&
        cpu->ram[0x1ff4u] == 0x02u && cpu->ram[0x1ff5u] == 0xdbu;
    if (cpu->DB == 0x87u)
        return stack == 0x1fedu || nested;
    if (cpu->DB != 0x8bu || Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x3780a3u)
        return false;
    if (stack == 0x1fefu)
        return nested;
    return Lufia2DecompStackLongReturn(cpu->ram + 0x1ff1u) == 0xdb17d7u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff4u) == 0xf7db02u;
}

static bool Bank86HorizontalSlideCaller(const CpuState *cpu, uint16_t stack) {
    if (cpu->DB != 0x86u || (stack != 0x1fd9u && stack != 0x1fdfu) ||
        cpu->ram[stack + 1u] != 0xd5u || cpu->ram[stack + 2u] != 0x8au ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x0683a6u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 3u);
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + stack + 6u);
    return stack == 0x1fd9u ? caller == 0x1592d0u && parent == 0xab70acu :
        caller == 0x5da7e8u && parent == 0xa4b3a6u;
}

bool Lufia2ResumeHorizontalMenuSlide(const MenuHorizontalSlideHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x828b06u || !cpu->ram || cpu->PB != 0x82u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D || lufia2_direct_continuation_runtime.owner_crossed(stack + 2u))
        return false;
    const bool bank86 = Bank86HorizontalSlideCaller(cpu, stack);
    const bool paired = ShopHorizontalSlideCaller(cpu, stack) || bank86;
    const bool panel = host->panel_span && (Lufia2PanelHorizontalSlideCaller(cpu, stack) || bank86);
    if (!paired && !panel)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        if (panel && site == 0x868b55u)
            return host->resume_sprite_frame(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (paired && (site == 0x828aafu || site == 0x828ad3u)) {
            const uint32_t target = site == 0x828aafu ? 0x828ae9u : 0x828afau;
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (host->resume_shop_wait && child == DIRECT_FIELD_CALL_HANDOFF && site == 0x828ad3u &&
                MenuSlideFrameWaitCaller(cpu, *pc, stack))
                return host->resume_shop_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (host->resume_shop_wait && host->resume_sprite_frame &&
                child == DIRECT_FIELD_CALL_HANDOFF && site == 0x828ad3u && *pc == 0x868b55u)
                return host->resume_sprite_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
            if (child != DIRECT_FIELD_CALL_DECLINED || !panel)
                return false;
        }
        const bool returning = site == 0x828b06u && cpu->S == stack;
        const bool moving = site >= 0x828aa6u && site <= 0x828ad6u && cpu->S == stack + 2u;
        const bool correction = panel && site >= 0x828ae9u && site <= 0x828af9u && cpu->S == stack;
        const bool frame = panel && site >= 0x828afau && site < 0x828b06u && cpu->S == stack;
        if ((!returning && !moving && !correction && !frame) ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;

        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (opcode == 0x60u && !returning && (!correction || site != 0x828af9u)) ||
            (opcode == 0x20u && (!panel || (site != 0x828aafu && site != 0x828ad3u))) ||
            (opcode == 0x22u && (!frame || site != 0x828b02u)) ||
            opcode == 0xfcu || opcode == 0x6bu || opcode == 0x40u)
            return false;
        const DirectAccountedSpan batch = panel ? host->panel_span : host->shop_span;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, batch);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

#endif
