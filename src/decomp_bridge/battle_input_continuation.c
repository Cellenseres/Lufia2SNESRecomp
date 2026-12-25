#include "battle_input_continuation.h"
#include "rom_code_guard.h"
#include "battle_result_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <assert.h>

#include "battle_input_clock.h"
#include "direct_continuation_runtime.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static bool RunBattleInputOpcode(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode,
    unsigned length, uint16_t operand, unsigned cycles,
    int (*run)(Interp816 *, uint32_t, uint8_t)) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t site = *pc;
    if (!timing->boundary_ready(cpu, site, length, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
    if (!cart)
        return false;
    for (unsigned byte = 1u; byte < length; ++byte) {
        if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(operand >> (8u * (byte - 1u)))))
            return false;
    }
    cycles += opcode == 0xf0u && cpu->_flag_Z;
    timing->run_boundary(cpu, &registers, site, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return true;
}

static DirectFieldCallFlow RunDirectBattleInputFilter(CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const struct {
        uint32_t pc;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
        bool accumulator_8_bit;
    } body[] = {
        {0x85ec9au, 0x057cu, 0xadu, 3u, 4u, true},
        {0x85ec9du, 0x002fu, 0xf0u, 2u, 2u, true},
        {0x85ec9fu, 0x0047u, 0xa5u, 2u, 3u, true},
        {0x85eca1u, 0x004bu, 0x25u, 2u, 3u, true},
        {0x85eca3u, 0x0010u, 0x29u, 2u, 2u, true},
        {0x85eca5u, 0x0027u, 0xf0u, 2u, 2u, true},
        {0x85ecceu, 0x0020u, 0xc2u, 2u, 3u, true},
        {0x85ecd0u, 0x0046u, 0xa5u, 2u, 4u, false},
        {0x85ecd2u, 0x004au, 0x25u, 2u, 4u, false},
        {0x85ecd4u, 0x004au, 0x14u, 2u, 7u, false},
        {0x85ecd6u, 0x00ddu, 0x85u, 2u, 4u, false},
        {0x85ecd8u, 0x0020u, 0xe2u, 2u, 3u, false},
    };
    for (unsigned retired = 0; *pc != 0x85ecdau && retired < sizeof body / sizeof body[0]; ++retired) {
        unsigned index = 0;
        while (index < sizeof body / sizeof body[0] && body[index].pc != *pc)
            ++index;
        if (index == sizeof body / sizeof body[0])
            return DIRECT_FIELD_CALL_HANDOFF;
        const uint8_t opcode = body[index].opcode;
        if (cpu->m_flag != body[index].accumulator_8_bit ||
            !RunBattleInputOpcode(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch,
                opcode, body[index].length, body[index].operand,
                body[index].cycles,
                Lufia2DecompRunNativeRomControl))
            return DIRECT_FIELD_CALL_HANDOFF;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return DIRECT_FIELD_CALL_FINISHED;
    }
    return *pc == 0x85ecdau ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}

static bool RunDirectBattleEffectFrameEnd(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    if (*pc != 0x818bcbu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } frame_end[] = {
        {0x818bcbu, 0x1493u, 0xeeu, 3u, 6u},
        {0x818bceu, 0x1becu, 0xadu, 3u, 4u},
        {0x818bd1u, 0x0003u, 0xf0u, 2u, 2u},
        {0x818bd3u, 0x8a76u, 0x4cu, 3u, 3u},
    };
    for (unsigned index = 0u; index < sizeof frame_end / sizeof frame_end[0]; ++index) {
        const uint32_t site = frame_end[index].site;
        if (*pc != site ||
            !RunBattleInputOpcode(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                frame_end[index].opcode, frame_end[index].length, frame_end[index].operand,
                frame_end[index].cycles,
                Lufia2DecompRunNativeRomControl))
            return index != 0u;
    }
    return true;
}

static bool ResumeBattleInputSlots(const BattleInputHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result) {
    if (!host->slot_owned || *pc != 0x818a7eu)
        return false;
    if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->slot_owned))
        return host->run_slot_head(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (!host->begin_slot_owned || *pc != 0x818a8cu ||
        !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->begin_slot_owned))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (!host->dispatch_owned || *pc != 0x818a95u ||
        !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->dispatch_owned))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return host->run_effect_command &&
        host->run_effect_command(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2RunBattleInput(const BattleInputHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long step_cap = lufia2_direct_continuation_runtime.step_cap();
    if (!host->scheduler_ready(cpu, *pc))
        return false;

    const uint16_t stack = cpu->S;
    const uint32_t after_return = Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) + 1u;
    const bool animation = Lufia2BattleAnimationWaitCaller(cpu, stack + 3u, after_return) != 0u;
    const bool known_caller = ((after_return >> 16) == 0x81u && (uint16_t)after_return >= 0x8000u) ||
        after_return == 0x85e7bbu || after_return == 0x859665u || animation;
    if (!known_caller)
        return false;
    if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompBattleInputHookOwned)) {
        const DirectFieldCallFlow flow = RunDirectBattleInputFilter(
            cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        if (flow != DIRECT_FIELD_CALL_NEXT)
            return flow == DIRECT_FIELD_CALL_FINISHED;
    }

    if (*pc != 0x85ecdau || cpu->S != stack || cpu->PB != 0x85u ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, step_cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &rom_offset))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, *pc, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    assert(*pc == after_return && cpu->S == stack + 3u);
    ++*steps;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (!host->frame_return_owned || *pc != 0x818bcbu ||
        (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->frame_return_owned) &&
         !RunDirectBattleEffectFrameEnd(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch)))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (*pc != 0x818a76u ||
        !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->frame_return_owned))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    return ResumeBattleInputSlots(host, cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}

bool Lufia2RunBattleResultInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81dea2u || cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || (cpu->DB != 0x81u && cpu->DB != 0x7eu))
        return false;
    const long step_cap = lufia2_direct_continuation_runtime.step_cap();
    if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompBattleResultHookOwned)) {
        return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result);
    }

    static const struct {
        uint32_t site;
        uint8_t opcode;
        uint8_t operand;
        uint8_t cycles;
    } check[] = {
        {0x81dea2u, 0xa5u, 0xddu, 3u},
        {0x81dea4u, 0x89u, 0xa0u, 2u},
        {0x81dea6u, 0xf0u, 0xf6u, 2u},
    };
    for (unsigned index = 0u; index < sizeof check / sizeof check[0]; ++index) {
        const uint32_t site = check[index].site;
        if (*pc != site ||
            !RunBattleInputOpcode(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch,
                check[index].opcode, 2u, check[index].operand,
                check[index].cycles,
                Lufia2DecompRunNativeRomControl))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return false;
}

#endif
