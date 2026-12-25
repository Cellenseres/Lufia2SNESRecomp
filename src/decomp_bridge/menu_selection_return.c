#include "menu_selection_return.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "direct_continuation_runtime.h"
#include "native_continuation.h"
#include "native_rom_control.h"
#include "phase_boundaries.h"

static int RunSelectCallerOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    (void)site;
    (void)opcode;
    return Lufia2RunRecompiledInstruction(registers);
}

static bool ResumeSelectCaller(const MenuSelectionHost *host, CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc == 0x868296u && host->resume_field_reload)
        return host->resume_field_reload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    const bool fade_parent = *pc == 0x8681e1u && stack == 0x1febu &&
        cpu->ram[stack + 1u] == 0x87u && cpu->ram[stack + 2u] == 0x2du;
    const bool choice_parent = (*pc == 0x868201u || *pc == 0x868214u) && stack == 0x1fe9u &&
        cpu->ram[stack + 1u] == 0xe9u && cpu->ram[stack + 2u] == 0x81u;
    if ((!fade_parent && !choice_parent) || cpu->PB != 0x86u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    while (!lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (((site < 0x8681e1u || site > 0x868214u) &&
             (site < 0x868289u || site > 0x868296u)) || cpu->S != stack)
            return false;
        uint32_t target = 0u;
        uint8_t width = 2u;
        switch (site) {
        case 0x8681e7u: target = 0x8681fbu; break;
        case 0x86820eu: target = 0x86835bu; break;
        case 0x868211u: target = 0x8682c8u; break;
        case 0x86828bu: target = 0x8096ccu; width = 3u; break;
        case 0x86828fu: target = 0x809692u; width = 3u; break;
        case 0x868293u: target = 0x86830fu; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, width,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b4eu)
                return host->menu_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = 0x86u;
            continue;
        }
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0x40u || opcode == 0x60u ||
            opcode == 0x6bu || opcode == 0xfcu)
            return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, opcode, 0u,
            steps, write_epoch, dynamic_epoch, RunSelectCallerOpcode);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    return true;
}

static bool SelectPollCallerSupported(const CpuState *cpu, uint16_t stack) {
    if (stack != 0x1fe7u)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    if (saved[1] != 0x82u)
        return false;
    if (saved[0] == 0x13u)
        return true;
    return (saved[0] == 0x23u || saved[0] == 0x33u) &&
        saved[2] == 0xe9u && saved[3] == 0x81u && saved[4] == 0x87u && saved[5] == 0x2du &&
        !lufia2_direct_continuation_runtime.owner_crossed(stack + 2u);
}

bool Lufia2ResumeMenuSelection(const MenuSelectionHost *host, CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool fade = *pc == 0x868333u;
    const bool input = *pc == 0x868352u;
    const uint16_t stack = cpu->S;
    if (!cpu->ram || cpu->DB != 0x7eu || cpu->PB != 0x86u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D ||
        (fade ? (stack != 0x1fe9u || cpu->ram[stack + 1u] != 0xe0u ||
                     cpu->ram[stack + 2u] != 0x81u) &&
                (stack != 0x1fe7u || cpu->ram[stack + 1u] != 0x95u ||
                     cpu->ram[stack + 2u] != 0x82u) : input ? stack != 0x1fe5u :
            (*pc != 0x8682fcu || !SelectPollCallerSupported(cpu, stack))))
        return false;

    const uint32_t begin = fade ? 0x868317u : input ? 0x868339u : 0x8682c8u;
    const uint32_t end = fade ? 0x868338u : input ? 0x86835au : 0x868304u;
    while (*pc >= begin && *pc <= end) {
        const uint32_t site = *pc;
        if (cpu->PB != 0x86u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
            cpu->S < stack - 2u || cpu->S > stack + 2u)
            return false;
        if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->owns_hook)) {
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }

        uint32_t target = 0u;
        uint8_t call_frame = 2u;
        switch (site) {
        case 0x8682ceu: case 0x86833au: target = 0x828b4bu; call_frame = 3u; break;
        case 0x8682e0u: case 0x86831au: target = 0x868637u; break;
        case 0x8682e5u: case 0x868317u: case 0x86834cu: target = 0x8686edu; break;
        case 0x8682e8u: case 0x86831fu: target = 0x86838cu; break;
        case 0x8682ebu: case 0x868322u: target = 0x868996u; break;
        case 0x8682eeu: case 0x868325u: target = 0x868bcfu; call_frame = 3u; break;
        case 0x8682f2u: case 0x868329u: target = 0x8688beu; break;
        case 0x8682f9u: case 0x868330u: case 0x86834fu: target = 0x868b48u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, call_frame,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunSelectTransitionBoundary);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && target == 0x868b48u &&
                *pc >= 0x868b48u && *pc <= 0x868b4eu)
                return host->menu_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = (uint8_t)(*pc >> 16);
            continue;
        }

        if (!host->boundary_ready(cpu, site, 1u, *steps, cap,
                host->owns_hook))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x6bu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u))))
            return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, opcode, 0u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunSelectTransitionBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return ResumeSelectCaller(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif
