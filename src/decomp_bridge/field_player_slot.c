#include "field_player_slot.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_player_continuation.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <assert.h>

static bool RunPlayerSlotEpilogue(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const bool change_width = *pc == 0x83bc25u;
    const unsigned length = change_width ? 2u : 1u;
    const uint8_t opcode = change_width ? 0xe2u : 0x60u;
    if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, length, *steps, step_cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, opcode, length, &rom_offset);
    if (!cart || (change_width && Lufia2CodeByteDiffers(cart, rom_offset + 1u, 0x10u)))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, *pc, opcode, change_width ? 3u : 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return true;
}

static bool RunPlayerSlotSkip(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t site = 0x83bc20u;
    if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 2u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x80u, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 3u))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, 0x80u, 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = 0x830000u | registers.pc;
    ++*steps;
    return *pc == 0x83bc25u;
}

DirectFieldCallFlow Lufia2RunPlayerSlotContinuation(CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    uint16_t parent_stack, int *result) {
    unsigned frame_depth = *pc == 0x83bc20u ? 2u : 4u;
    if (Lufia2FieldPlayerItemRegionSite(*pc))
        frame_depth = *pc == 0x8eb63bu ? 7u : 8u;
    if (!cpu->ram || parent_stack < 0x1f07u || cpu->S != parent_stack - frame_depth)
        return DIRECT_FIELD_CALL_HANDOFF;
    const uint8_t *const frames = cpu->ram + parent_stack - 3u;
    for (unsigned boundary = 0; boundary < 10u; ++boundary) {
        if (Lufia2FieldPlayerItemRegionSite(*pc)) {
            if (Lufia2ResumeFieldPlayerItemRegion(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result, 0x83c217u))
                return DIRECT_FIELD_CALL_FINISHED;
            if (*pc != 0x83c217u)
                return DIRECT_FIELD_CALL_HANDOFF;
        }
        if (cpu->PB != 0x83u || frames[2] != 0xbbu || frames[3] != 0xbbu)
            return DIRECT_FIELD_CALL_HANDOFF;
        uint32_t target;
        switch (*pc) {
        case 0x83c202u: case 0x83c206u: case 0x83c217u: case 0x83c243u:
            if (cpu->S != parent_stack - 4u ||
                !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompPlayerStepHookOwned))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83c245u:
            if (cpu->S != parent_stack - 4u || frames[0] != 0x24u || frames[1] != 0xbcu ||
                !RunPlayerSlotEpilogue(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bc20u:
            if (cpu->S != parent_stack - 2u || !cpu->m_flag || cpu->x_flag ||
                !RunPlayerSlotSkip(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bc25u:
            if (cpu->S != parent_stack - 2u ||
                !RunPlayerSlotEpilogue(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            continue;
        case 0x83bc27u:
            if (cpu->S != parent_stack - 2u ||
                !RunPlayerSlotEpilogue(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
                return DIRECT_FIELD_CALL_HANDOFF;
            assert(cpu->S == parent_stack && *pc == 0x83bbbcu);
            return DIRECT_FIELD_CALL_NEXT;
        case 0x83c1feu: target = 0x8ebbafu; break;
        case 0x83c20fu: target = 0x83d350u; break;
        case 0x83c213u: target = 0x8eb63bu; break;
        default: return DIRECT_FIELD_CALL_HANDOFF;
        }
        if (cpu->S != parent_stack - 4u)
            return DIRECT_FIELD_CALL_HANDOFF;
        const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, 3u,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (flow == DIRECT_FIELD_CALL_HANDOFF && target == 0x8eb63bu && Lufia2FieldPlayerItemRegionSite(*pc))
            continue;
        if (flow != DIRECT_FIELD_CALL_NEXT)
            return flow;
    }
    return DIRECT_FIELD_CALL_HANDOFF;
}
bool Lufia2ResumePlayerSlotEpilogue(PlayerSlotTraversal resume_slots, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || cpu->PB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffau)
        return false;
    const uint16_t parent_stack = cpu->S + 2u;
    if (cpu->ram[parent_stack - 1u] != 0xbbu || cpu->ram[parent_stack] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + parent_stack + 1u) != 0x838080u)
        return false;
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (!RunPlayerSlotSkip(cpu, pc, steps, cap, write_epoch, dynamic_epoch) ||
        !RunPlayerSlotEpilogue(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch) || *pc != 0x83bc27u ||
        !RunPlayerSlotEpilogue(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
        return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
    assert(cpu->S == parent_stack && *pc == 0x83bbbcu);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const DirectFieldCallFlow resumed = resume_slots(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
    return resumed == DIRECT_FIELD_CALL_FINISHED ||
        lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}
#endif
