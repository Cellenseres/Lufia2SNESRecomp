#include "field_fade_continuation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_item_notice_frame.h"
#include "boundary_opcode.h"
#include "direct_continuation_runtime.h"
#include "direct_rom_tail.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <string.h>

static bool RunDirectFieldFadeDecision(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    if ((entry != 0x83afe3u && entry != 0x83b000u) || cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag || cpu->D ||
        !Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x0581u))
        return false;
    const uint8_t signature[] = {0xadu, 0x81u, 5u, 0xd0u, 0xf5u};
    static const uint8_t lengths[] = {3u, 2u};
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
        const unsigned clocks = index == 0u ? 4u : 2u + !cpu->_flag_Z;
        registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, signature[position], clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}

static bool RunFieldColourEffectsSpan(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t return_word, bool pair_children) {
    const uint16_t stack = cpu->S;
    while (*pc >= 0x83aeb5u && *pc <= 0x83afccu) {
        const uint32_t site = *pc;
        if (cpu->PB != 0x83u || cpu->S < stack - 12u || cpu->S > stack ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x22u || opcode == 0x40u || opcode == 0x6bu || opcode == 0xfcu)
            return false;
        if (opcode == 0x20u) {
            const uint16_t child = site == 0x83aee4u ? 0xaeedu : site == 0x83aee7u ? 0xaf54u : 0u;
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, 3u, &offset);
            if (!child || cpu->S != stack - 2u || !cart ||
                Lufia2CodeByteDiffers(cart, offset + 1u, (uint8_t)child) || Lufia2CodeByteDiffers(cart, offset + 2u, child >> 8))
                return false;
            if (pair_children) {
                const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
                const DirectFieldCallFlow flow = timing->run_call(cpu, pc, 0x830000u | child, 2u,
                    steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
                if (flow == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                if (flow != DIRECT_FIELD_CALL_NEXT || *pc != site + 3u)
                    return false;
                continue;
            }
        }
        if (opcode == 0x60u) {
            const uint16_t target = site == 0x83aeecu ? return_word :
                site == 0x83af53u ? 0xaee6u : site == 0x83afccu ? 0xaee9u : 0u;
            const unsigned frame = site == 0x83aeecu ? 0u : 4u;
            if (!target || cpu->S != stack - frame || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) ||
                cpu->ram[cpu->S + 1u] != (uint8_t)target || cpu->ram[cpu->S + 2u] != target >> 8)
                return false;
        }
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }

    return false;
}

bool Lufia2ResumeItemNoticeColourEffects(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83aeb5u || !Lufia2ItemNoticeRecoveryFrame(cpu, 0x1feau) ||
        cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x09a9u] != 1u || cpu->ram[0x1febu] != 0xb8u || cpu->ram[0x1fecu] != 0x81u)
        return false;
    return RunFieldColourEffectsSpan(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x81b8u, true);
}

static bool ResumeFieldColourFade(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const FieldFadeChildren *children) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83aeb5u || !cpu->ram || stack != 0x1ff6u ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || !cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x09a9u] != 1u ||
        cpu->ram[stack + 1u] != 0xdfu || cpu->ram[stack + 2u] != 0xafu ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != 0x8eb032u)
        return false;

    if (RunFieldColourEffectsSpan(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0xafdfu, false))
        return true;
    return *pc == 0x83afe0u && cpu->S == stack + 2u &&
        children->wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectBootstrapFadeTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x80a364u || cpu->S != 0x1ff8u || cpu->PB != 0x80u ||
        cpu->DB != 0x80u || !cpu->m_flag || cpu->x_flag)
        return false;
    const DirectFieldCallFlow text = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x80a368u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (text == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (text != DIRECT_FIELD_CALL_NEXT || *pc != 0x80a367u || cpu->S != 0x1ff8u ||
        lufia2_direct_continuation_runtime.owner_crossed(0x1ffau) || !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x80a348u || cpu->S != 0x1ffau || !cpu->m_flag ||
        lufia2_direct_continuation_runtime.owner_crossed(0x1fffu))
        return false;
    static const DirectRomStep tail[] = {
        {0x80a348u, 0x0001u, 0xa9u, 2u, 2u},
        {0x80a34au, 0x0622u, 0x1cu, 3u, 6u},
        {0x80a34du, 0xfa60u, 0x82u, 3u, 4u},
        {0x809db0u, 0x0000u, 0x28u, 1u, 4u},
        {0x809db1u, 0x0000u, 0xabu, 1u, 4u},
        {0x809db2u, 0x0000u, 0x6bu, 1u, 6u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            tail, sizeof tail / sizeof tail[0]))
        return true;
    return *pc == 0x838077u && cpu->S == 0x1fffu &&
        lufia2_direct_continuation_runtime.run_services(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectFieldMenuRefresh(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8eb04fu || cpu->S != 0x1ffcu || cpu->DB != 0x83u ||
        cpu->PB != 0x8eu || !cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x8380c9u)
        return false;
    while (!lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        const bool menu = site >= 0x8eb04fu && site <= 0x8eb09bu;
        const bool actor = (site >= 0x83b82fu && site <= 0x83b850u) ||
            (site >= 0x80b404u && site <= 0x80b46au) ||
            (site >= 0x8482d5u && site <= 0x8482e6u);
        const bool occupancy = (site >= 0x83fa12u && site <= 0x83fa3eu) ||
            (site >= 0x83f9b6u && site <= 0x83f9cfu);
        if ((!menu && !actor && !occupancy) ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (site != 0x83f9cfu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u)))
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            switch (site) {
            case 0x8eb07cu: case 0x8eb097u: case 0x83b847u:
            case 0x80b417u: case 0x80b41cu: case 0x83fa1bu:
                break;
            default:
                return false;
            }
        }
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
    }
    return true;
}

static bool ResumeFieldFadeEpilogue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const FieldFadeChildren *children) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83afe8u || !cpu->ram || cpu->PB != 0x83u ||
        !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        lufia2_direct_continuation_runtime.owner_crossed(0x1fffu))
        return false;
    const bool menu = stack == 0x1ff8u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau) == 0x8eb032u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) == 0x8380c9u;
    const bool bootstrap = stack == 0x1ff4u && cpu->DB == 0x80u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u) == 0x80a363u &&
        cpu->ram[0x1ff9u] == 0x47u && cpu->ram[0x1ffau] == 0xa3u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) == 0x838076u;
    const bool nested = children->region_tail && stack == 0x1ff6u && cpu->DB == 0x83u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff8u) == 0x83839eu &&
        cpu->ram[0x1ffbu] == 0x9du && cpu->ram[0x1ffcu] == 0x82u &&
        cpu->ram[0x1ffeu] == 0x8eu && cpu->ram[0x1fffu] == 0x80u;
    if (!menu && !bootstrap && !nested && (stack != 0x1ffbu ||
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x83b4ffu))
        return false;

    static const struct { uint32_t site; uint16_t stack; uint8_t opcode, length; } tail[] = {
        {0x83afe8u, 0x1ffbu, 0x28u, 1u},
        {0x83afe9u, 0x1ffcu, 0x6bu, 1u},
        {0x83b500u, 0x1fffu, 0x4cu, 3u},
        {0x838000u, 0x1fffu, 0xe2u, 2u},
        {0x838002u, 0x1fffu, 0x4bu, 1u},
        {0x838003u, 0x1ffeu, 0xabu, 1u},
    };
    const unsigned count = (menu || bootstrap || nested) ? 2u : sizeof tail / sizeof tail[0];
    for (unsigned index = 0u; index < count; ++index) {
        const uint32_t site = tail[index].site;
        const uint8_t opcode = tail[index].opcode;
        const unsigned length = tail[index].length;
        const uint16_t expected_stack = (menu || bootstrap || nested) ? stack + index : tail[index].stack;
        if (*pc != site || cpu->S != expected_stack || cpu->PB != 0x83u ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (nested) {
        if (*pc != 0x83839fu || cpu->S != 0x1ffau ||
            lufia2_direct_continuation_runtime.owner_crossed(0x1ffcu) || !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        return *pc == 0x83829eu &&
            children->region_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    if (bootstrap)
        return ResumeDirectBootstrapFadeTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (menu) {
        if (*pc != 0x8eb033u || cpu->S != 0x1ffcu)
            return false;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x8eb033u, 0x8eb04eu))
            return true;
        if (*pc == 0x8eb04fu) {
            if (ResumeDirectFieldMenuRefresh(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
        } else {
            if (*pc != 0x8eb04eu || cpu->PB != 0x8eu || cpu->S != 0x1ffcu ||
                !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
                return false;
            Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
            unsigned offset;
            if (BoundarySkipsInstruction(&registers) ||
                !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset))
                return false;
            lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, 0x6bu, steps, cap,
                write_epoch, dynamic_epoch, NULL);
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
        if (*pc != 0x8380cau || cpu->S != 0x1fffu)
            return false;
        static const DirectRomStep branch = {0x8380cau, 0xff37u, 0x82u, 3u, 4u};
        if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &branch, 1u))
            return true;
    }
    return *pc == 0x838004u && cpu->S == 0x1fffu &&
        children->wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeFieldMapFadeOut(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const FieldFadeChildren *children) {
    if (*pc != 0x83b005u || !cpu->ram || cpu->S != 0x1ffbu || cpu->PB != 0x83u ||
        cpu->DB != 0x83u || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        (cpu->ram[0x1ffcu] & 0x38u) != 0x30u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838052u ||
        lufia2_direct_continuation_runtime.owner_crossed(0x1fffu))
        return false;

    static const DirectRomStep tail[] = {
        {0x83b005u, 0u, 0x28u, 1u, 4u}, {0x83b006u, 0u, 0x6bu, 1u, 6u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            tail, sizeof tail / sizeof tail[0]))
        return true;
    if (*pc != 0x838053u || cpu->S != 0x1fffu)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x838053u, 0x838062u))
        return true;
    if (*pc != 0x83b18eu)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x83b18eu, 0x83b1a4u))
        return true;
    return *pc == 0x83b1a4u && cpu->S == 0x1fffu &&
        children->wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static int RunDirectFieldFadeFrameCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83aeb5u, false, true, true);
}

static bool IsFieldFadeWaitCaller(const CpuState *cpu) {
    if (!cpu->ram || cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (cpu->DB == 0x83u) {
        if (cpu->S == 0x1ffbu)
            return true;
        if (cpu->S == 0x1ff8u)
            return cpu->ram[0x1ffau] == 0x03u && cpu->ram[0x1ffbu] == 0xb0u &&
                Lufia2DecompStackLongReturn(cpu->ram + 0x1ffcu) == 0x80c98eu;
        return cpu->S == 0x1ff6u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff7u) == 0x838927u &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau) == 0x829d83u;
    }
    return cpu->S == 0x1ff6u && cpu->DB == 0x87u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff7u) == 0xa339a4u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau) == 0x833780u;
}

static bool ResumeFieldFadeDecision(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const FieldFadeChildren *children) {
    if (RunDirectFieldFadeDecision(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (children->wait && *pc == 0x83b005u &&
        ResumeFieldMapFadeOut(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, children))
        return true;
    if (children->wait && *pc == 0x83afe8u &&
        ResumeFieldFadeEpilogue(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, children))
        return true;
    if ((*pc != 0x83afddu && *pc != 0x83affau) || cpu->PB != 0x83u ||
        !cpu->m_flag || !cpu->x_flag || cpu->D)
        return false;
    const DirectFieldCallFlow frame = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83aeb5u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectFieldFadeFrameCall);
    if (frame == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (children->wait && frame == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeFieldColourFade(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, children))
        return true;
    if (children->wait && frame == DIRECT_FIELD_CALL_NEXT &&
        (*pc == 0x83afe0u || (*pc == 0x83affdu &&
            (cpu->S == 0x1ffbu || IsFieldFadeWaitCaller(cpu)))))
        return children->wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    return false;
}

FieldFadeFlow Lufia2RouteFieldFade(const FieldFadeChildren *children, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (children->wait) {
        if (*pc == 0x83aeb5u &&
            ResumeFieldColourFade(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result, children))
            return FIELD_FADE_FINISHED;
        if (*pc == 0x83afe8u &&
            ResumeFieldFadeEpilogue(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result, children))
            return FIELD_FADE_FINISHED;
        if (*pc == 0x83b005u &&
            ResumeFieldMapFadeOut(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result, children))
            return FIELD_FADE_FINISHED;
        if (*pc == 0x83affdu && IsFieldFadeWaitCaller(cpu))
            return children->wait(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result)
                ? FIELD_FADE_FINISHED : FIELD_FADE_INCOMPLETE;
    }
    if (*pc == 0x83afe3u || *pc == 0x83b000u)
        return ResumeFieldFadeDecision(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result, children)
            ? FIELD_FADE_FINISHED : FIELD_FADE_INCOMPLETE;
    return FIELD_FADE_CONTINUE;
}
#endif
