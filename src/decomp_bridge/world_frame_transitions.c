#include "world_frame_transitions.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "frame_decision_clock.h"
#include "menu_text_position_spans.h"
#include "native_continuation.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_span_clock.h"
#include "scene_opcode_spans.h"

static int RunDirectWorldMenuIdle(Interp816 *registers, CpuState *cpu, uint32_t site, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    if (budget < 8u)
        return 0;
    long tail_steps;
    const int cycles = Lufia2DecompRunWorldMenuIdle(registers, cpu, site, opcode,
        dynamic_epoch, write_epoch, &tail_steps);
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

static bool ResumeWorldDisplayDelay(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x86d3a2u || !cpu->ram || stack < 0x1f08u || stack > 0x1ffdu ||
        cpu->PB != 0x86u || cpu->DB != 0x86u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || timing->owner_crossed(stack + 2u))
        return false;
    const uint16_t saved = cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8;
    if (saved < 0x8002u || saved == 0xffffu)
        return false;
    const uint32_t caller = 0x860000u | (saved - 2u);
    Interp816 registers = timing->make_registers(cpu, caller);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, caller, 0x20u, 3u, &offset);
    if (!cart || !Lufia2NativeCallReaches(caller, 0x86d397u))
        return false;

    while (*pc >= 0x86d397u && *pc < 0x86d3a4u && cpu->S == stack) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x86d397u, 0x86d3a4u))
            return true;
        const uint32_t site = *pc;
        if (site != 0x86d39cu && site != 0x86d39fu)
            break;
        const uint32_t target = site == 0x86d39cu ? 0x86973eu : 0x86974fu;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (child != DIRECT_FIELD_CALL_HANDOFF || site != 0x86d39fu ||
            (*pc != 0x869752u && *pc != 0x869754u) || cpu->S + 3u != stack ||
            cpu->ram[stack - 1u] != 0xa1u || cpu->ram[stack] != 0xd3u)
            return false;
        if (host->resume_scheduler_wait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x86d3a2u || cpu->S != stack)
            return false;
    }
    if (*pc != 0x86d3a4u || cpu->S != stack ||
        !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    registers = timing->make_registers(cpu, *pc);
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    timing->run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeWorldSceneGate(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x869e38u || !cpu->ram || stack < 0x1f08u || stack > 0x1ffbu ||
        cpu->PB != 0x86u || cpu->DB != 0x86u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || timing->owner_crossed(stack + 2u) ||
        cpu->ram[stack + 1u] != 0x8au || cpu->ram[stack + 2u] != 0x9du)
        return false;

    while (cpu->S == stack) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t site = *pc;
        uint8_t opcode;
        unsigned length = 2u;
        uint32_t target = 0u;
        switch (site) {
        case 0x869e38u: opcode = 0x80u; break;
        case 0x869e17u: opcode = 0xa6u; break;
        case 0x869e19u: opcode = 0xe0u; length = 3u; break;
        case 0x869e1cu: opcode = 0xd0u; break;
        case 0x869e21u: opcode = 0xadu; length = 3u; break;
        case 0x869e24u: opcode = 0x30u; break;
        case 0x869e1eu: target = 0x86d37du; break;
        case 0x869e26u: target = 0x8694d4u; break;
        case 0x869e29u: target = 0x86995bu; break;
        case 0x869e2cu: target = 0x86a7ceu; break;
        case 0x869e2fu: target = 0x86a791u; break;
        case 0x869e32u: target = 0x86973eu; break;
        case 0x869e35u: target = 0x86974fu; break;
        case 0x869e3au: opcode = 0x60u; length = 1u; break;
        default: return false;
        }
        if (target) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT && *pc == site + 3u)
                continue;
            if (child != DIRECT_FIELD_CALL_HANDOFF || target != 0x86974fu ||
                (*pc != 0x869752u && *pc != 0x869754u) || cpu->S + 3u != stack ||
                cpu->ram[stack - 1u] != 0x37u || cpu->ram[stack] != 0x9eu)
                return false;
            if (host->resume_scheduler_wait(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x869e38u)
                return false;
            continue;
        }

        if (!timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset))
            return false;
        if (opcode == 0x60u) {
            timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, NULL);
            return timing->finish_wait(cpu, *pc, *steps, cap, result);
        }
        timing->run_boundary(cpu, &registers, site, opcode, 0u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunWorldSceneGateOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
    }
    return false;
}

static bool ResumeWorldRegionDisplay(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x869ecfu || !cpu->ram || stack < 0x1f08u || stack > 0x1ffbu ||
        cpu->PB != 0x86u || cpu->DB != 0x86u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D)
        return false;
    const uint16_t saved_stack = cpu->ram[0x09e8u] | (uint16_t)cpu->ram[0x09e9u] << 8;
    if (saved_stack < 0x1f08u || saved_stack > 0x1ffau ||
        timing->owner_crossed(saved_stack + 5u) ||
        Lufia2DecompStackLongReturn(cpu->ram + saved_stack + 3u) != 0x83b21fu)
        return false;
    const DirectFieldCallFlow reset = timing->run_call(cpu, pc, 0x86d32du, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (reset == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (reset != DIRECT_FIELD_CALL_NEXT || *pc != 0x869ed2u || cpu->S != stack)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x869ed2u, 0x869ed8u))
        return true;
    if (*pc != 0x869ed8u || cpu->S != saved_stack + 2u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x83b21fu ||
        !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset))
        return false;
    timing->run_accounted_span(cpu, &registers, pc, 0x6bu, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83b220u || cpu->PB != 0x83u || cpu->S != saved_stack + 5u)
        return false;
    const DirectFieldCallFlow restore = timing->run_call(cpu, pc, 0x83b062u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (restore == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (restore != DIRECT_FIELD_CALL_NEXT || *pc != 0x83b223u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x83b223u, 0x83b254u))
        return true;
    if (*pc != 0x83b18eu)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x83b18eu, 0x83b1a4u))
        return true;
    if (*pc == 0x83b1a4u && host->owns_counter_wait) {
        const DirectFieldCallFlow wait = timing->run_call(cpu, pc, 0x83900cu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (wait == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        while (*pc == 0x83900cu || *pc == 0x83900eu || *pc == 0x839010u) {
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_counter_wait))
                break;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
    }
    return false;
}

static bool ResumeWorldFrameTransitions(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    if (!cpu->ram || cpu->PB != 0x86u || cpu->DB != 0x86u || cpu->D || cpu->_flag_D ||
        !host->transition_owner_ready() ||
        !cpu->m_flag || cpu->x_flag)
        return false;
    const uint16_t frame_stack = cpu->ram[0x09e8u] | (uint16_t)cpu->ram[0x09e9u] << 8;
    if (frame_stack < 0x1f20u || frame_stack > 0x1ffcu)
        return false;
    while (cap - *steps >= 32) {
        const uint32_t site = *pc;
        if (site == 0x869adbu) {
            if (cpu->S != frame_stack - 2u || timing->owner_crossed(frame_stack) ||
                cpu->ram[frame_stack - 1u] != 0x7eu || cpu->ram[frame_stack] != 0x92u ||
                !timing->boundary_ready(cpu, site, 2u, *steps, cap))
                return false;
            Interp816 registers = timing->make_registers(cpu, site);
            unsigned offset;
            if (BoundarySkipsInstruction(&registers) ||
                !Lufia2DecompPlainRomOpcode(&registers, site, 0xa5u, 2u, &offset))
                return false;
            timing->run_accounted_span(cpu, &registers, pc, 0xa5u, steps, cap,
                write_epoch, dynamic_epoch, RunDirectWorldMenuIdle);
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x86927fu)
                return false;
            continue;
        }
        if (cpu->S != frame_stack)
            return false;
        if (site == 0x869288u) {
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompFrameDecisionHookOwned) &&
                timing->run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, site, 0x869290u))
                return true;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (!Lufia2DecompWorldFrameEntry(site))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        const WorldFrameOwnerFlow owner = RunNativeWorldFrameOwner(cpu, &registers,
            pc, steps, false, true, result);
        if (owner == WORLD_FRAME_OWNER_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (owner == WORLD_FRAME_OWNER_CONTINUE) {
            if (*pc == site)
                return false;
            continue;
        }
        uint32_t target;
        switch (site) {
        case 0x869279u: target = 0x869c71u; break;
        case 0x86927cu: target = 0x869adbu; break;
        case 0x86927fu: target = 0x869758u; break;
        case 0x869282u: target = 0x86e11fu; break;
        case 0x869285u: target = 0x8699bfu; break;
        case 0x869290u: target = 0x86a7ceu; break;
        case 0x869293u: target = 0x86a791u; break;
        case 0x869296u: target = 0x86e1b9u; break;
        case 0x869299u: target = 0x86973eu; break;
        default: return false;
        }
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x869adbu)
            continue;
        if (child != DIRECT_FIELD_CALL_NEXT || *pc != site + 3u)
            return false;
    }
    return false;
}

bool Lufia2ResumeWorldTransition(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc == 0x86d3a2u && ResumeWorldDisplayDelay(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x869e38u && ResumeWorldSceneGate(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x869ecfu && ResumeWorldRegionDisplay(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return (*pc == 0x869279u || *pc == 0x869288u || *pc == 0x869adbu) &&
        ResumeWorldFrameTransitions(host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
