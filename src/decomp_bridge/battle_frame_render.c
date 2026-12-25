#include "battle_frame_render.h"
#include "rom_code_guard.h"
#include "battle_frame_upkeep.h"
#include "battle_result_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_counter_continuation.h"
#include "boundary_opcode.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <string.h>

bool Lufia2DecompSpriteOverlayHookOwned(uint32_t, InterpPreOpcodeHook);

bool Lufia2RunBattleSwirlFramePrefix(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x848c65u || cpu->PB != 0x84u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } setup[] = {
        {0x848c65u, 0x0020u, 0xc2u, 2u, 3u},
        {0x848c67u, 0u, 0xa5u, 2u, 4u},
        {0x848c69u, 0u, 0x1au, 1u, 2u},
        {0x848c6au, 0u, 0x1au, 1u, 2u},
        {0x848c6bu, 0x00ffu, 0x29u, 3u, 3u},
        {0x848c6eu, 0u, 0x85u, 2u, 4u},
        {0x848c70u, 0u, 0x18u, 1u, 2u},
        {0x848c71u, 0x0050u, 0x69u, 3u, 3u},
        {0x848c74u, 0x00ffu, 0x29u, 3u, 3u},
        {0x848c77u, 0u, 0xaau, 1u, 2u},
        {0x848c78u, 4u, 0xa5u, 2u, 4u},
        {0x848c7au, 0u, 0x18u, 1u, 2u},
        {0x848c7bu, 8u, 0x69u, 3u, 3u},
        {0x848c7eu, 0x00ffu, 0x29u, 3u, 3u},
        {0x848c81u, 4u, 0x85u, 2u, 4u},
        {0x848c83u, 0x0020u, 0xe2u, 2u, 3u},
        {0x848c85u, 0x211bu, 0x8fu, 4u, 5u},
        {0x848c89u, 0u, 0xebu, 1u, 3u},
        {0x848c8au, 0x211bu, 0x8fu, 4u, 5u},
        {0x848c8eu, 0u, 0xa0u, 3u, 3u},
    };
    for (unsigned index = 0u; index < sizeof setup / sizeof setup[0]; ++index) {
        const uint32_t site = setup[index].site;
        const unsigned length = setup[index].length;
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = setup[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(setup[index].operand >> (8u * (byte - 1u)))))
                return false;
        timing->run_boundary(cpu, &registers, site, opcode, setup[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    const uint32_t row_entry = 0x848c91u;
    while (*pc == row_entry &&
        timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSwirlRimHookOwned)) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != row_entry || !timing->boundary_ready(cpu, row_entry, 4u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, row_entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, row_entry, 0xbfu, 4u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\xed\x84\x80", 3u))
        return false;
    timing->run_boundary(cpu, &registers, row_entry, 0xbfu, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeBattleFrameSprites(const BattleFrameRenderHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t parent = cpu->S;
    if (*pc != 0x81b5c4u || !cpu->ram || parent > 0x1fd9u || cpu->PB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const uint32_t setup_caller = Lufia2DecompStackLongReturn(cpu->ram + parent + 4u);
    const uint32_t display_return = Lufia2DecompStackLongReturn(cpu->ram + parent + 7u);
    const bool display_stack = (parent >= 0x1fa7u && parent <= 0x1fa8u) ||
        (parent >= 0x1fbfu && parent <= 0x1fc1u);
    const bool chained_display = display_stack && setup_caller == 0x8195c1u &&
        (display_return == 0xa64f8fu || display_return == 0xa64fbbu);
    const bool alternate_display = (parent == 0x1fbcu || parent == 0x1fbfu || parent == 0x1fc0u) &&
        setup_caller == 0x819ba0u &&
        (display_return == 0xa64fe7u || display_return == 0xa6506bu || display_return == 0xa65097u);
    const bool display = cpu->DB == 0x81u &&
        ((parent == 0x1fbcu && setup_caller == 0x8195c1u) ||
         ((chained_display || alternate_display) &&
          Lufia2DecompStackLongReturn(cpu->ram + parent + 10u) == 0x8aa88au));
    const bool command =
        (setup_caller == 0x81c775u || setup_caller == 0x81c7beu ||
         setup_caller == 0x81c7d7u || setup_caller == 0x81cb75u) &&
        cpu->ram[parent + 7u] == 0xa0u &&
        cpu->ram[parent + 8u] == 0x88u;
    const bool opening = (setup_caller == 0x81c75fu || command) &&
        Lufia2DecompStackLongReturn(cpu->ram + parent + 7u) == 0x5488a0u &&
        Lufia2DecompStackLongReturn(cpu->ram + parent + 10u) == 0xff0088u;
    const bool queued = setup_caller == 0x81cbf0u &&
        Lufia2DecompStackLongReturn(cpu->ram + parent + 7u) == 0xa0c7fau &&
        Lufia2DecompStackLongReturn(cpu->ram + parent + 10u) == 0x885488u;
    const bool setup = cpu->DB == 0x97u &&
        ((parent == 0x1fd8u && setup_caller == 0x8181e2u) ||
         (parent == 0x1fd6u && (setup_caller == 0x81c75fu || setup_caller == 0x818745u ||
             setup_caller == 0x818917u || command)) ||
         (parent == 0x1fd9u && opening) || (parent == 0x1fd7u && queued));
    const bool animation = setup_caller == 0x85e684u &&
        Lufia2BattleAnimationWaitCaller(cpu, parent + 6u, setup_caller + 1u);
    const bool dimming = setup_caller == 0x81c354u;
    const bool fade = (parent == 0x1fd8u || parent == 0x1fd9u) &&
        (dimming || setup_caller == 0x81c333u) &&
        Lufia2BattleFadeCallerMatches(cpu, parent + 6u, dimming);
    if (!setup && !fade && parent > 0x1fd5u)
        return false;
    const bool party = parent == 0x1fd5u;
    if (party) {
        const bool command_tile = cpu->DB == 0x97u && setup_caller == 0x81ccebu &&
            cpu->ram[parent + 7u] == 0xbfu && cpu->ram[parent + 8u] == 0xcau &&
            !timing->owner_crossed(parent + 6u);
        if ((cpu->DB != 0x81u || setup_caller != 0x81c333u) &&
            (cpu->DB != 0x97u || setup_caller != 0x81c354u) && !command_tile)
            return false;
    }
    const bool script_context = parent == 0x1faeu && cpu->DB == 0x7eu &&
        setup_caller == 0x818bcau && cpu->ram[parent + 7u] == 0x85u;
    bool script = false;
    if (script_context) {
        const uint32_t child_return = Lufia2DecompStackLongReturn(cpu->ram + parent + 8u);
        const uint32_t action_return = Lufia2DecompStackLongReturn(cpu->ram + parent + 11u);
        script = (child_return == 0x81b185u && action_return == 0x81b0a1u) ||
            (child_return == 0x81b15bu && action_return == 0x81b097u);
    }
    if ((!display && !party && !fade && !animation && !script && (parent < 0x1fc3u || (cpu->DB != 0x7eu && cpu->DB != 0x97u))) ||
        Lufia2DecompStackLongReturn(cpu->ram + parent + 1u) != 0x85ec8eu)
        return false;
    const long cap = timing->step_cap();
    while (*pc >= 0x81b5a3u && *pc <= 0x81b7d8u) {
        const uint32_t site = *pc;
        if (cpu->S < parent - 10u || cpu->S > parent ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        if (site == 0x81b680u &&
            timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSpriteOverlayHookOwned)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x22u || opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S + 2u > parent || timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (site != 0x81b704u || cpu->S != parent || timing->owner_crossed(cpu->S + 3u))))
            return false;
        if (opcode == 0x20u) {
            const uint32_t target = site == 0x81b5c6u ? 0x81b5a3u : 0x81b705u;
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT ||
                (child == DIRECT_FIELD_CALL_HANDOFF && *pc == target))
                continue;
            if (child != DIRECT_FIELD_CALL_DECLINED || site != 0x81b5c6u)
                return false;
        }
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, host->run_sprite_batch);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x85ec8fu || cpu->S != parent + 3u || !cpu->m_flag || cpu->x_flag)
        return false;
    if ((!host->decision_owned || !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->decision_owned)) &&
        timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x85ec8fu, 0x85ec94u))
        return true;
    if (host->sprite_wait_owned)
        return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, host->sprite_wait_owned);
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeBattleSwirlRows(const BattleFrameRenderHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    const uint16_t stack = cpu->S;
    if (*pc != 0x848c95u || cpu->PB != 0x84u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->Y >= 0x40u || (cpu->Y & 1u))
        return false;
    while (*pc >= 0x848c91u && *pc < 0x848d3fu) {
        const uint32_t site = *pc;
        if (cpu->S != stack || !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        if ((site == 0x848c91u &&
                timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSwirlRimHookOwned)) ||
            ((site == 0x848cddu || site == 0x848ce7u || site == 0x848cf3u) &&
                timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSwirlHdmaHookOwned))) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x6bu || opcode == 0x40u)
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x848d3fu || cpu->S != stack)
        return false;
    const DirectFieldCallFlow wait = timing->run_call(cpu, pc, 0x848d4du, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (wait == DIRECT_FIELD_CALL_FINISHED)
        return true;
    if (host->swirl_wait_owned && wait == DIRECT_FIELD_CALL_HANDOFF && cpu->S + 2u == stack) {
        while (*pc == 0x848d4du || *pc == 0x848d4fu || *pc == 0x848d51u) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->swirl_wait_owned))
                continue;
            if (*pc != 0x848d4du || !cpu->m_flag || cpu->D ||
                !timing->boundary_ready(cpu, *pc, 2u, *steps, cap))
                break;
            Interp816 registers = timing->make_registers(cpu, *pc);
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0xa5u, 2u, &offset);
            if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x40u) || BoundarySkipsInstruction(&registers))
                break;
            timing->run_boundary(cpu, &registers, *pc, 0xa5u, 3u, steps,
                write_epoch, dynamic_epoch, host->run_wait_boundary);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
        }
    }
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}
#endif
