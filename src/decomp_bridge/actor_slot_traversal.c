#include "actor_slot_traversal.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "session_actor_runtime.h"

#include <assert.h>

static void RunDirectActorSlotChildWidths(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t site = 0x83bbcfu;
    if (*pc != site || cpu->PB != 0x83u || !Lufia2ActorSlotDataBank(cpu) || cpu->D ||
        !cpu->ram || cpu->ram[0xa7u] >= 40u)
        return;
    if (!timing->boundary_ready(cpu, site, 2u, *steps, cap))
        return;
    Interp816 registers = timing->make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xe2u, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x30u))
        return;
    timing->run_boundary(cpu, &registers, site, 0xe2u, 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
}

static bool RunDirectActorSlotPhase(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const struct {
        uint16_t address;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } selection[] = {
        {0xbba5u, 0x00a7u, 0xa4u, 2u, 3u},
        {0xbba7u, 0x0622u, 0xb9u, 3u, 4u},
        {0xbbaau, 0x0004u, 0x89u, 2u, 2u},
        {0xbbacu, 0x0023u, 0xd0u, 2u, 2u},
        {0xbbaeu, 0x0018u, 0x89u, 2u, 2u},
        {0xbbb0u, 0x000cu, 0xd0u, 2u, 2u},
        {0xbbb2u, 0x0001u, 0x89u, 2u, 2u},
        {0xbbb4u, 0x0016u, 0xd0u, 2u, 2u},
        {0xbbb6u, 0x0000u, 0x98u, 1u, 2u},
        {0xbbb7u, 0x0005u, 0xd0u, 2u, 2u},
        {0xbbbeu, 0x7fd0a1u, 0xafu, 4u, 5u},
        {0xbbc2u, 0x002cu, 0x89u, 2u, 2u},
        {0xbbc4u, 0x0003u, 0xf0u, 2u, 2u},
        {0xbbc6u, 0x0000u, 0x98u, 1u, 2u},
        {0xbbc7u, 0x0003u, 0xd0u, 2u, 2u},
        {0xbbd1u, 0x00a7u, 0xa5u, 2u, 3u},
        {0xbbd3u, 0x0000u, 0x1au, 1u, 2u},
        {0xbbd4u, 0x00a7u, 0x85u, 2u, 3u},
        {0xbbd6u, 0x0028u, 0xc9u, 2u, 2u},
        {0xbbd8u, 0x00c7u, 0xd0u, 2u, 2u},
    };
    const bool advance_slot = *pc == 0x83bbd1u;
    if (!cpu->m_flag || !cpu->x_flag || cpu->D || !Lufia2ActorSlotDataBank(cpu) || cpu->ram[0xa7u] >= 40u)
        return false;
    for (unsigned i = 0; i < sizeof selection / sizeof selection[0]; ++i) {
        const uint32_t site = 0x830000u | selection[i].address;
        if (site == 0x83bbd1u && !advance_slot)
            break;
        if (site < *pc)
            continue;
        if (site != *pc)
            break;
        const unsigned length = selection[i].length;
        if (!timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = selection[i].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(selection[i].operand >> (8u * (byte - 1u)))))
                return false;

        const bool taken = (opcode == 0xd0u && !registers.z) || (opcode == 0xf0u && registers.z);
        timing->run_boundary(cpu, &registers, site, opcode, selection[i].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
    }
    if (advance_slot)
        return *pc == 0x83bba1u || *pc == 0x83bbdau;
    return *pc == 0x83bbb9u || *pc == 0x83bbc9u || *pc == 0x83bbccu || *pc == 0x83bbd1u;
}

static bool RunDirectActorSlotBranch(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!timing->boundary_ready(cpu, *pc, 2u, *steps, step_cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x80u, 2u, &rom_offset);
    if (!cart || Lufia2CodeByteDiffers(cart, rom_offset + 1u, 0x0eu))
        return false;
    timing->run_boundary(cpu, &registers, *pc, 0x80u, 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunActorSlotCall);
    ++*steps;
    *pc = 0x830000u | registers.pc;
    return true;
}

static bool RunDirectActorSlotReturn(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint32_t caller) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!timing->boundary_ready(cpu, *pc, 1u, *steps, step_cap) ||
        cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != caller ||
        (caller == 0x008381a7u && timing->owner_crossed(cpu->S + 3u)))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &rom_offset))
        return false;
    const uint16_t actor_stack = cpu->S;
    timing->run_boundary(cpu, &registers, *pc, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunActorSlotCall);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    assert(*pc == caller + 1u && cpu->S == actor_stack + 3u);
    ++*steps;
    return true;
}

static int RunDirectActorSlotFinishSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)opcode;
    return lufia2_direct_continuation_runtime.run_continuation(registers, cpu, pc, dynamic_epoch, write_epoch, true, budget, steps);
}

static bool RunDirectActorSlotFinish(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!cpu->m_flag || !cpu->x_flag || !Lufia2ActorSlotDataBank(cpu) || cpu->D || cpu->_flag_D)
        return false;
    while (*pc == 0x83bbdau || *pc == 0x83bbe0u || *pc == 0x83bbe6u) {
        uint8_t opcode;
        if (!timing->boundary_ready(cpu, *pc, 1u, *steps, cap) ||
            !timing->find_opcode(cpu, *pc, &opcode))
            return false;
        Interp816 registers = timing->make_registers(cpu, *pc);
        if (BoundarySkipsInstruction(&registers))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDirectActorSlotFinishSpan);
    }
    return *pc == 0x83bbf2u;
}

DirectFieldCallFlow Lufia2RunActorSlotTraversal(const ActorSlotTraversalHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t parent_stack = cpu->S;
    if (!cpu->ram || parent_stack < 0x1f03u || parent_stack > 0x1ffcu)
        return DIRECT_FIELD_CALL_HANDOFF;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + parent_stack + 1u);
    if (caller != 0x838080u && caller != 0x008381a7u)
        return DIRECT_FIELD_CALL_HANDOFF;
    unsigned previous_slot = UINT32_MAX;
    for (unsigned boundary = 0; boundary < 7u * 40u + 2u; ++boundary) {
        if (cpu->S != parent_stack || cpu->PB != 0x83u)
            return DIRECT_FIELD_CALL_HANDOFF;
        uint32_t target;
        uint8_t frame_size = 2u;
        switch (*pc) {
        case 0x83bba1u:
            /* A repeated traversal boundary must have advanced the slot. */
            if (previous_slot != UINT32_MAX && cpu->ram[0xa7u] <= previous_slot)
                return DIRECT_FIELD_CALL_HANDOFF;
            previous_slot = cpu->ram[0xa7u];
            if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompActorSlotPhaseHookOwned))
                continue;
            if (!cpu->m_flag || !cpu->x_flag)
                return DIRECT_FIELD_CALL_HANDOFF;
            target = 0x83ab4fu;
            frame_size = 3u;
            break;
        case 0x83bba5u:
        case 0x83bbd1u:
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorSlotPhaseHookOwned) &&
                !RunDirectActorSlotPhase(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bbcfu:
            if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorSlotPhaseHookOwned))
                continue;
            RunDirectActorSlotChildWidths(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
            if (*pc == 0x83bbd1u)
                continue;
            return DIRECT_FIELD_CALL_HANDOFF;
        case 0x83bbdau:
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorSlotPhaseHookOwned) &&
                !RunDirectActorSlotFinish(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bbbcu:
            if (!RunDirectActorSlotBranch(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bbf2u:
            return RunDirectActorSlotReturn(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, caller)
                ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
        case 0x83bbb9u: target = 0x83bbf3u; break;
        case 0x83bbc9u: target = 0x83c7f8u; break;
        case 0x83bbccu: target = 0x83d508u; break;
        default: return DIRECT_FIELD_CALL_HANDOFF;
        }
        const DirectFieldCallFlow flow = timing->run_call(cpu, pc, target, frame_size,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunActorSlotCall);
        if (flow != DIRECT_FIELD_CALL_NEXT) {
            if (flow == DIRECT_FIELD_CALL_HANDOFF && target == 0x83ab4fu && *pc == target &&
                host->resume_record(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, parent_stack, 0x83bba5u))
                continue;
            if (host->resume_player && flow == DIRECT_FIELD_CALL_HANDOFF && target == 0x83bbf3u && *pc == 0x83ab4fu &&
                cpu->S == parent_stack - 7u &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x83bcc0u &&
                cpu->ram[cpu->S + 4u] == 0x1fu && cpu->ram[cpu->S + 5u] == 0xbcu) {
                host->resume_nested_record(cpu, pc, steps, write_epoch, dynamic_epoch);
                if (*pc == 0x83bc20u) {
                    const DirectFieldCallFlow player = host->resume_player(cpu, pc, steps,
                        step_cap, write_epoch, dynamic_epoch, parent_stack, result);
                    if (player == DIRECT_FIELD_CALL_NEXT)
                        continue;
                    return player;
                }
                return DIRECT_FIELD_CALL_HANDOFF;
            }
            if (host->resume_probe && flow == DIRECT_FIELD_CALL_HANDOFF && target == 0x83bbf3u && *pc == 0x83c0efu) {
                host->resume_probe(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, parent_stack);
                if (host->resume_player) {
                    const DirectFieldCallFlow player = host->resume_player(cpu, pc, steps,
                        step_cap, write_epoch, dynamic_epoch, parent_stack, result);
                    if (player == DIRECT_FIELD_CALL_NEXT)
                        continue;
                    return player;
                }
            }
            return flow;
        }
    }
    return DIRECT_FIELD_CALL_HANDOFF;
}
#endif
