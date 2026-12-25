#include "field_frame_tail.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "field_scene_boundaries.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

bool Lufia2RunFieldFrameEnd(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const struct {
        uint16_t site;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
        uint32_t operand;
    } ending[] = {
        {0x8092u, 0xadu, 3u, 4u, 0x17acu},
        {0x8095u, 0xc9u, 2u, 2u, 0xffu},
        {0x8097u, 0xf0u, 2u, 2u, 0x04u},
        {0x8099u, 0x22u, 4u, 8u, 0x80953bu},
        {0x809du, 0xadu, 3u, 4u, 0x099bu},
        {0x80a0u, 0x10u, 2u, 2u, 0x03u},
        {0x80a2u, 0x82u, 3u, 4u, 0xff5fu},
        {0x80a5u, 0xadu, 3u, 4u, 0x057cu},
        {0x80a8u, 0xf0u, 2u, 2u, 0x04u},
        {0x80aau, 0x22u, 4u, 8u, 0x8ebb2eu},
        {0x80aeu, 0xa9u, 2u, 2u, 0x40u},
        {0x80b0u, 0x20u, 3u, 6u, 0x83867bu},
        {0x80b3u, 0xf0u, 2u, 2u, 0x15u},
        {0x80b5u, 0xafu, 4u, 5u, 0x7fd0a1u},
        {0x80b9u, 0xd0u, 2u, 2u, 0x0fu},
        {0x80bbu, 0x20u, 3u, 6u, 0x8380cdu},
        {0x80beu, 0xd0u, 2u, 2u, 0x0au},
        {0x80c0u, 0xafu, 4u, 5u, 0x7fd0feu},
        {0x80c4u, 0xd0u, 2u, 2u, 0x04u},
        {0x80c6u, 0x22u, 4u, 8u, 0x8eb000u},
        {0x80cau, 0x82u, 3u, 4u, 0xff37u},
    };
    if (*pc != 0x838092u)
        return false;

    bool returned_from_sound = false;
    for (unsigned index = 0u; index < sizeof ending / sizeof ending[0]; ++index) {
        const uint32_t site = 0x830000u | ending[index].site;
        if (site < *pc)
            continue;
        /* The sound hook advances the return PC while leaving PB in bank 80. */
        const bool sound_return = returned_from_sound && site == 0x83809du && cpu->PB == 0x80u;
        if (site != *pc || (cpu->PB != 0x83u && !sound_return) || cpu->DB != 0x83u ||
            cpu->m_flag != 1u || cpu->D || cpu->_flag_D)
            break;

        const uint8_t opcode = ending[index].opcode;
        const unsigned length = ending[index].length;
        const uint32_t operand = ending[index].operand;
        if (opcode == 0x20u || opcode == 0x22u) {
            const uint16_t caller_stack = cpu->S;
            const DirectFieldCallFlow flow = timing->run_call(cpu, pc, operand,
                length - 1u, steps, step_cap, write_epoch, dynamic_epoch, result,
                Lufia2DecompRunFieldFrameBoundary);
            if (flow != DIRECT_FIELD_CALL_NEXT)
                return flow == DIRECT_FIELD_CALL_FINISHED;
            returned_from_sound = site == 0x838099u && *pc == 0x83809du && cpu->S == caller_stack;
            continue;
        }
        if (!timing->boundary_ready(cpu, site, length, *steps, step_cap))
            break;

        Interp816 registers = timing->make_registers(cpu, site);
        unsigned rom_offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &rom_offset);
        if (!cart)
            break;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, rom_offset + byte, (uint8_t)(operand >> (8u * (byte - 1u)))))
                return false;
        const bool taken = (opcode == 0xf0u && registers.z) ||
            (opcode == 0xd0u && !registers.z) || (opcode == 0x10u && !registers.n);
        timing->run_boundary(cpu, &registers, site, opcode, ending[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunFieldFrameBoundary);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    return false;
}

bool Lufia2RunFieldFrameWait(const FieldFramePollHost *host, CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t caller_stack = cpu->S;
    const uint16_t return_word = (uint16_t)(*pc + 2u);
    const bool nested = *pc == 0x83afe0u || *pc == 0x83affdu || *pc == 0x83b1a4u;
    const DirectFieldCallFlow flow = timing->run_call(cpu, pc, 0x83900cu, 2u,
        steps, step_cap, write_epoch, dynamic_epoch, result,
        nested ? Lufia2DecompRunRomCall : Lufia2DecompRunFieldFrameBoundary);
    if (flow != DIRECT_FIELD_CALL_HANDOFF)
        return flow == DIRECT_FIELD_CALL_FINISHED;

    if ((*pc != 0x83900cu && *pc != 0x83900eu) || cpu->PB != 0x83u ||
        cpu->S != caller_stack - 2u ||
        cpu->ram[caller_stack - 1u] != (uint8_t)return_word || cpu->ram[caller_stack] != (uint8_t)(return_word >> 8))
        return false;
    do {
        if (host->deadline_reached(cpu))
            return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->counter_wait_owned))
            return false;
    } while (nested && *steps < step_cap &&
        (*pc == 0x83900cu || *pc == 0x83900eu || *pc == 0x839010u));
    return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
}

bool Lufia2ResumeFieldFrameTail(const FieldFrameTailHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (cpu->S != 0x1fffu)
        return false;
    if (*pc == 0x83808fu) {
        const DirectFieldCallFlow idle = timing->run_call(cpu, pc, 0x838103u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFieldFrameBoundary);
        if (idle == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (idle != DIRECT_FIELD_CALL_NEXT) {
            if (idle != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            if (host->status_request(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x838092u)
                return false;
        }
    }
    if (Lufia2RunFieldFrameEnd(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    return host->resume_wait && *pc == 0x838004u &&
        host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif
