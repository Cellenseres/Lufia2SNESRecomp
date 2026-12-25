#include "field_player_continuation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_item_notice_frame.h"
#include "boundary_opcode.h"
#include "direct_rom_tail.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
static int RunDirectPlayerCellTailOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (opcode == 0x6bu)
        return Lufia2DecompRunReturn(registers, site, opcode, true, true, false);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static bool RunDirectPlayerCellTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83fb74u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffcu || cpu->X == 0xffffu ||
        lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x0083bda5u)
        return false;
    static const struct {
        uint32_t site;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } cell[] = {
        {0x83fb74u, 0x20u, 0xc2u, 2u, 3u},
        {0x83fb76u, 0x007f0000u, 0xbfu, 4u, 6u},
        {0x83fb7au, 0x03ffu, 0x29u, 3u, 3u},
        {0x83fb7du, 0u, 0x18u, 1u, 2u},
        {0x83fb7eu, 0x007fd03eu, 0x6fu, 4u, 6u},
        {0x83fb82u, 0u, 0xaau, 1u, 2u},
        {0x83fb83u, 0x20u, 0xe2u, 2u, 3u},
        {0x83fb85u, 0u, 0x7bu, 1u, 2u},
        {0x83fb86u, 0x007f0000u, 0xbfu, 4u, 5u},
        {0x83fb8au, 0u, 0x6bu, 1u, 6u},
    };
    for (unsigned index = 0u; index < sizeof cell / sizeof cell[0]; ++index) {
        const uint32_t site = cell[index].site;
        const unsigned length = cell[index].length;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, cell[index].opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(cell[index].operand >> (8u * (byte - 1u)))))
                return false;
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, cell[index].opcode, cell[index].cycles,
            steps, write_epoch, dynamic_epoch, RunDirectPlayerCellTailOpcode);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
static bool ResumeDirectPlayerMovementCaller(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    const uint16_t actor_stack = stack + 4u;
    if (*pc != 0x83bcbbu || !cpu->ram || stack != 0x1ff8u ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[stack + 1u] != 0x1fu ||
        cpu->ram[stack + 2u] != 0xbcu || cpu->ram[stack + 3u] != 0xbbu ||
        cpu->ram[stack + 4u] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + actor_stack + 1u) != 0x838080u)
        return false;
    static const DirectRomStep clear_slot = {0x83bcbbu, 0xa7u, 0x64u, 2u, 3u};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &clear_slot, 1u))
        return true;
    if (*pc != 0x83bcbdu)
        return false;
    const DirectFieldCallFlow record = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83ab4fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (record == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (record != DIRECT_FIELD_CALL_NEXT &&
        (record != DIRECT_FIELD_CALL_HANDOFF ||
            !lufia2_field_player_continuation_host.resume_record(cpu, pc, steps, cap, write_epoch, dynamic_epoch, stack, 0x83bcc1u)))
        return false;
    lufia2_field_player_continuation_host.finish_record_caller(cpu, pc, steps, write_epoch, dynamic_epoch);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83bc20u)
        return false;
    const DirectFieldCallFlow player = lufia2_field_player_continuation_host.run_player_slot(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, actor_stack, result);
    if (player == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (player != DIRECT_FIELD_CALL_NEXT)
        return false;
    const DirectFieldCallFlow actors = lufia2_field_player_continuation_host.run_actor_slots(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
    if (actors == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return actors == DIRECT_FIELD_CALL_NEXT && *pc == 0x838081u &&
        lufia2_direct_continuation_runtime.run_services(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif

static bool ResumeDirectPlayerMovementTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (!cpu->ram || stack != 0x1ff6u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0xbau || cpu->ram[stack + 2u] != 0xbcu)
        return false;
    while (*pc >= 0x83bdcau && *pc <= 0x83bdfbu) {
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x83bdcau, 0x83bdfcu))
            return true;
        const uint32_t site = *pc;
        uint32_t target;
        uint8_t frame_size = 3u;
        switch (site) {
        case 0x83bdd8u: case 0x83bdf1u: target = 0x83ab4fu; break;
        case 0x83bde8u: target = 0x83d350u; break;
        case 0x83bdecu: target = 0x83c7c7u; frame_size = 2u; break;
        case 0x83bdfbu: {
            static const DirectRomStep tail = {0x83bdfbu, 0u, 0x60u, 1u, 6u};
            if (lufia2_direct_continuation_runtime.owner_crossed(stack + 2u))
                return false;
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u))
                return true;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
            return ResumeDirectPlayerMovementCaller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
            return false;
#endif
        }
        default: return false;
        }
        const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (child != DIRECT_FIELD_CALL_HANDOFF || target != 0x83ab4fu ||
            !lufia2_field_player_continuation_host.resume_record(cpu, pc, steps, cap, write_epoch, dynamic_epoch, stack,
                site + 4u))
            return false;
    }
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectPlayerMovementCommit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ff6u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const DirectRomStep facing[] = {
        {0x83bdbau, 8u, 0xa9u, 2u, 2u},
        {0x83bdbcu, 0x05b5u, 0x0cu, 3u, 6u},
        {0x83bdbfu, 0xffu, 0xa9u, 2u, 2u},
        {0x83bdc1u, 0x1272u, 0x8du, 3u, 4u},
    };
    if (*pc == 0x83bdb6u) {
        const DirectFieldCallFlow action = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83d350u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (action == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (action != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    for (unsigned index = 0u; index < sizeof facing / sizeof facing[0]; ++index) {
        if (*pc != facing[index].site)
            continue;
        if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                facing + index, sizeof facing / sizeof facing[0] - index))
            return true;
        break;
    }
    if (*pc == 0x83bdc4u) {
        const DirectFieldCallFlow step = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83c180u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (step == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (step != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc != 0x83bdc7u)
        return false;
    const DirectFieldCallFlow acknowledge = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83c0fau, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (acknowledge == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return acknowledge == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectPlayerMovementTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool RunDirectPlayerCellDirection(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83bda6u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const struct {
        uint32_t site;
        uint8_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } direction[] = {
        {0x83bda6u, 5u, 0xc9u, 2u, 2u},
        {0x83bda8u, 0x0au, 0xd0u, 2u, 2u},
        {0x83bdaau, 0x22u, 0xa5u, 2u, 3u},
        {0x83bdacu, 1u, 0xc9u, 2u, 2u},
        {0x83bdaeu, 4u, 0xd0u, 2u, 2u},
        {0x83bdb0u, 8u, 0xa9u, 2u, 2u},
        {0x83bdb2u, 2u, 0x80u, 2u, 3u},
        {0x83bdb4u, 0x22u, 0xa5u, 2u, 3u},
    };
    for (unsigned index = 0u; index < sizeof direction / sizeof direction[0]; ++index) {
        const uint32_t site = direction[index].site;
        if (*pc != site)
            continue;
        const unsigned length = direction[index].length;
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = direction[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, direction[index].operand))
            return false;
        const unsigned clocks = direction[index].cycles + (opcode == 0xd0u && !cpu->_flag_Z);
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, opcode, clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return ResumeDirectPlayerMovementCommit(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

static int RunDirectPlayerFacingCellCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83fb12u, true, true, registers->xf);
}

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
static bool ResumeDirectPlayerLeaderAction(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83be9au || stack != 0x1ff6u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x7au || cpu->ram[stack + 2u] != 0xbcu)
        return false;

    while (*pc >= 0x83be9au && *pc < 0x83bf13u) {
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x83be9au, 0x83bf13u))
            return true;
        const uint32_t site = *pc;
        uint32_t target;
        unsigned width = 2u;
        switch (site) {
        case 0x83be9au: target = 0x80e817u; width = 3u; break;
        case 0x83bea0u: target = 0x83c32du; break;
        case 0x83bea6u: target = 0x83d3a1u; width = 3u; break;
        case 0x83beb0u: target = 0x8ec05fu; width = 3u; break;
        case 0x83bebdu: target = 0x83ba06u; break;
        case 0x83becbu: target = 0x83bb08u; break;
        case 0x83bed3u: target = 0x83bf33u; break;
        case 0x83bedcu: target = 0x83fb8bu; break;
        case 0x83beeau: target = 0x83bfb4u; break;
        case 0x83beffu: target = 0x83c40eu; break;
        default: return false;
        }
        if (cpu->S != stack)
            return false;
        const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, width,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (child != DIRECT_FIELD_CALL_HANDOFF || site != 0x83bed3u)
            return false;

        if (*pc == 0x83c0efu && cpu->S == stack - 4u)
            lufia2_field_player_continuation_host.resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
        if (*pc == 0x83c0f9u && cpu->S == stack - 4u &&
            cpu->ram[stack - 3u] == 0x35u && cpu->ram[stack - 2u] == 0xbfu) {
            static const DirectRomStep probe_return = {0x83c0f9u, 0u, 0x60u, 1u, 6u};
            if (lufia2_direct_continuation_runtime.owner_crossed(stack - 2u))
                return false;
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &probe_return, 1u))
                return true;
        }
        if (*pc != 0x83bf36u || cpu->S != stack - 2u ||
            cpu->ram[stack - 1u] != 0xd5u || cpu->ram[stack] != 0xbeu)
            return false;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x83bf36u, 0x83bf39u))
            return true;
        if (*pc != 0x83bf39u)
            return false;
        const DirectFieldCallFlow cell = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83fb12u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerFacingCellCall);
        if (cell == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (cell != DIRECT_FIELD_CALL_NEXT || *pc != 0x83bf3du || cpu->S != stack - 2u ||
            lufia2_direct_continuation_runtime.owner_crossed(stack))
            return false;
        static const DirectRomStep cell_return = {0x83bf3du, 0u, 0x60u, 1u, 6u};
        if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &cell_return, 1u))
            return true;
        if (*pc != 0x83bed6u)
            return false;
    }
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectPlayerFacingCellReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83bf3du || stack != 0x1ff4u || !cpu->ram || cpu->PB != 0x83u ||
        cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff5u] != 0x92u || cpu->ram[0x1ff6u] != 0xbeu ||
        cpu->ram[0x1ff7u] != 0x7au || cpu->ram[0x1ff8u] != 0xbcu ||
        cpu->ram[0x1ff9u] != 0x1fu || cpu->ram[0x1ffau] != 0xbcu ||
        cpu->ram[0x1ffbu] != 0xbbu || cpu->ram[0x1ffcu] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838080u)
        return false;
    static const uint32_t returns[] = {0x83bf3du, 0x83bf13u};
    for (unsigned index = 0u; index < sizeof returns / sizeof returns[0]; ++index) {
        const uint32_t site = returns[index];
        if (*pc != site || cpu->S != stack + 2u * index ||
            lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        if (BoundarySkipsInstruction(&registers) ||
            !Lufia2DecompPlainRomOpcode(&registers, site, 0x60u, 1u, &offset))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (index != 0u)
            break;

        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x83be93u, 0x83be95u))
            return true;
        if (*pc != 0x83be95u)
            return false;
        const DirectFieldCallFlow buttons = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83867bu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (buttons == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (buttons != DIRECT_FIELD_CALL_NEXT || *pc != 0x83be98u)
            return false;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x83be98u, 0x83be9au))
            return true;
        if (*pc == 0x83be9au &&
            ResumeDirectPlayerLeaderAction(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }

    if (*pc != 0x83bc7bu)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x83bc7bu, 0x83bcb8u))
        return true;
    if (*pc != 0x83bcb8u)
        return false;
    const DirectFieldCallFlow movement = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83bcc8u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (movement == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return movement == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectPlayerMovementCaller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

static bool RunDirectPlayerFacingCellProbe(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x83bf36u;
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (*pc != site || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->D || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 3u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0xadu, 3u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x92u) || Lufia2CodeByteDiffers(cart, offset + 2u, 0x06u))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, 0xadu, 4u, steps, write_epoch, dynamic_epoch,
        Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83bf39u)
        return false;
    const DirectFieldCallFlow cell = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83fb12u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerFacingCellCall);
    if (cell == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    return cell == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectPlayerFacingCellReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
}

static int RunDirectPlayerCellProbeCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site == 0x83fb71u)
        return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83f9d4u, false, true, registers->xf);
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83fb71u, true, true, registers->xf);
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
static bool ResumeDirectPlayerMapCell(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x83fb71u || !cpu->ram || (stack != 0x1ff3u && stack != 0x1ff1u && stack != 0x1fe6u))
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 1u);
    const bool item_notice = Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fe6u) && caller == 0x838284u;
    if (!item_notice && (stack != 0x1ff3u ||
            (caller != 0x83bd0au && caller != 0x83bd2eu && caller != 0x83bda5u && caller != 0x83c255u && caller != 0x83c2bcu)) &&
        (stack != 0x1ff1u ||
            (caller != 0x83be07u && caller != 0x83c423u && caller != 0x83c255u && caller != 0x83c2bcu)))
        return false;
    const DirectFieldCallFlow offset = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83f9d4u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerCellProbeCall);
    if (offset == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (offset == DIRECT_FIELD_CALL_HANDOFF && item_notice && *pc == 0x83f9d4u &&
        Lufia2ResumeFieldPlayerTerrainOffset(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (offset != DIRECT_FIELD_CALL_NEXT && (!item_notice || *pc != 0x83fb74u || cpu->S != stack))
        return false;
    while (*pc >= 0x83fb74u && *pc <= 0x83fb8au) {
        const uint32_t site = *pc;
        if (cpu->S > stack || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        registers.write_word = lufia2_field_player_continuation_host.write_word;
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !lufia2_direct_continuation_runtime.find_opcode(cpu, site, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x40u ||
            (opcode == 0x6bu && (site != 0x83fb8au || cpu->S != stack || lufia2_direct_continuation_runtime.owner_crossed(stack + 3u))))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeFieldPlayerNoticeCell(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    return cpu->S == 0x1fe6u && ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool PlayerItemNoticeWaitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x8eb552u || pc == 0x8eb554u) && Lufia2DecompFramePollHookIsNative(hook);
}

static bool PlayerItemNoticeFrameCounterOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x83900eu || pc == 0x839010u) && Lufia2DecompFramePollHookIsNative(hook);
}

static bool RunPlayerItemNoticePoll(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    bool (*owns_hook)(uint32_t, InterpPreOpcodeHook)) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    while (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook)) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumePlayerItemNoticeCounter(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc != 0x83900eu && *pc != 0x839010u) || !Lufia2ItemNoticeRecoveryFrame(cpu, 0x1feau) ||
        cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag ||
        cpu->ram[0x1febu] != 0x97u || cpu->ram[0x1fecu] != 0x81u)
        return false;
    return RunPlayerItemNoticePoll(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, PlayerItemNoticeFrameCounterOwned);
}

static bool ResumePlayerMovementAfterItemRegion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

static bool RunPlayerItemNoticeBody(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    while (*pc >= 0x8eb784u && *pc < 0x8eb7ccu) {
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x8eb784u, 0x8eb7ccu))
            return true;
        if (*pc == 0x8eb7ccu)
            break;
        uint32_t target;
        switch (*pc) {
        case 0x8eb784u: target = 0x80c8d5u; break;
        case 0x8eb79au: target = 0x83f559u; break;
        case 0x8eb7a5u: target = 0x838192u; break;
        case 0x8eb7abu: target = 0x8eb142u; break;
        case 0x8eb7b3u: target = 0x8eb149u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 3u, steps, cap,
            write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && target == 0x838192u)
            return ResumePlayerItemNoticeCounter(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
        cpu->PB = 0x8eu;
    }
    if (*pc != 0x8eb7ccu || cpu->S != 0x1ff0u || timing->owner_crossed(cpu->S + 2u))
        return false;
    static const DirectRomStep notice_return = {0x8eb7ccu, 0u, 0x60u, 1u, 6u};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &notice_return, 1u))
        return true;
    if (*pc != 0x8eb721u || cpu->S != 0x1ff2u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x8eb721u, 0x8eb739u))
        return true;
    if (*pc != 0x8eb739u || cpu->S != 0x1ff3u || cpu->DB != 0x83u || timing->owner_crossed(cpu->S + 3u))
        return false;
    static const DirectRomStep region_return = {0x8eb739u, 0u, 0x6bu, 1u, 6u};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &region_return, 1u))
        return true;
    return ResumePlayerMovementAfterItemRegion(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeFieldPlayerNoticeBody(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8eb7a9u || !cpu->ram || cpu->S != 0x1ff0u || cpu->PB != 0x8eu || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff1u] != 0x20u || cpu->ram[0x1ff2u] != 0xb7u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff4u) != 0x83bd61u)
        return false;
    return RunPlayerItemNoticeBody(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeFieldPlayerNoticeFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    if ((*pc != 0x8eb552u && *pc != 0x8eb554u) || !cpu->ram || cpu->S != 0x1feeu || cpu->PB != 0x8eu || cpu->DB != 0x8bu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1fefu] != 0x83u || cpu->ram[0x1ff0u] != 0xb7u ||
        cpu->ram[0x1ff1u] != 0x20u || cpu->ram[0x1ff2u] != 0xb7u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff4u) != 0x83bd61u)
        return false;
    if (RunPlayerItemNoticePoll(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, PlayerItemNoticeWaitHookOwned))
        return true;
    if (*pc != 0x8eb556u || timing->owner_crossed(cpu->S + 2u))
        return false;
    static const DirectRomStep wait_return = {0x8eb556u, 0u, 0x60u, 1u, 6u};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &wait_return, 1u))
        return true;
    if (*pc != 0x8eb784u || cpu->S != 0x1ff0u)
        return false;
    return RunPlayerItemNoticeBody(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumePlayerItemRegionNotice(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x8eb5fbu || !cpu->ram || cpu->PB != 0x8eu || !cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x8eb76fu ||
        cpu->ram[stack + 4u] != 0x20u || cpu->ram[stack + 5u] != 0xb7u ||
        timing->owner_crossed(stack + 3u))
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x8eb5fbu, 0x8eb63au))
        return true;
    if (*pc != 0x8eb63au || cpu->S != stack)
        return false;
    static const DirectRomStep name_return = {0x8eb63au, 0u, 0x6bu, 1u, 6u};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &name_return, 1u))
        return true;
    if (*pc != 0x8eb770u || cpu->S != stack + 3u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x8eb770u, 0x8eb781u))
        return true;
    if (*pc != 0x8eb781u)
        return false;
    const DirectFieldCallFlow wait = timing->run_call(cpu, pc, 0x8eb550u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (wait == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if ((*pc != 0x8eb552u && *pc != 0x8eb554u) || cpu->S != stack + 1u ||
        cpu->ram[cpu->S + 1u] != 0x83u || cpu->ram[cpu->S + 2u] != 0xb7u)
        return false;
    return RunPlayerItemNoticePoll(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, PlayerItemNoticeWaitHookOwned);
}

static bool ResumePlayerItemRegionRecord(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    while (*pc >= 0x8eb6e4u && *pc < 0x8eb739u) {
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x8eb6e4u, 0x8eb739u))
            return true;
        uint32_t target;
        unsigned frame_size = 2u;
        switch (*pc) {
        case 0x8eb6efu: case 0x8eb6fdu: case 0x8eb706u: case 0x8eb724u: case 0x8eb727u:
            target = 0x8eb7cdu;
            break;
        case 0x8eb715u: target = 0x82fb1fu; frame_size = 3u; break;
        case 0x8eb71eu: target = 0x8eb760u; break;
        case 0x8eb733u: target = 0x83f559u; frame_size = 3u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && target == 0x8eb760u && cpu->S + 5u == stack)
            return ResumePlayerItemRegionNotice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
        cpu->PB = 0x8eu;
    }
    return false;
}

bool Lufia2ResumeFieldPlayerItemRegion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint32_t return_pc) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const bool start_probe = *pc == 0x8eb63bu;
    const uint16_t stack = cpu->S - (start_probe ? 1u : 0u);
    const bool movement = stack == 0x1ff2u && return_pc == 0x83bd62u;
    const bool slot = stack == 0x1ff4u && return_pc == 0x83c217u;
    if (!Lufia2FieldPlayerItemRegionSite(*pc) || (!movement && !slot) || !cpu->ram ||
        cpu->PB != 0x8eu || cpu->D || cpu->_flag_D || !cpu->m_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 2u) != return_pc - 1u)
        return false;
    if (start_probe) {
        if (cpu->DB != 0x83u)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x8eb63bu, 0x8eb653u))
            return true;
        if (*pc != 0x8eb653u || cpu->S != stack)
            return false;
    }
    if (cpu->DB != 0x7eu || cpu->x_flag || cpu->ram[stack + 1u] != 0x83u)
        return false;
    if (*pc == 0x8eb653u && timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x8eb653u, 0x8eb739u))
        return true;
    if (*pc == 0x8eb6e0u && cpu->S == stack) {
        const DirectFieldCallFlow record = timing->run_call(cpu, pc, 0x80c12eu, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (record == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (record != DIRECT_FIELD_CALL_NEXT || *pc != 0x8eb6e4u || cpu->S != stack)
            return false;
        cpu->PB = 0x8eu;
        if (ResumePlayerItemRegionRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }
    const uint32_t site = 0x8eb739u;
    if (*pc != site || cpu->S != stack + 1u || cpu->DB != 0x83u ||
        lufia2_direct_continuation_runtime.owner_crossed(stack + 4u) || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return false;
    lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, 0x6bu, steps, cap, write_epoch, dynamic_epoch, NULL);
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectPlayerMovementCellExit(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83be04u || cpu->S != 0x1ff4u || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const DirectFieldCallFlow cell = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83fb71u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (cell == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (cell == DIRECT_FIELD_CALL_HANDOFF &&
        ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x83be08u || cpu->S != 0x1ff4u)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x83be08u, 0x83be32u))
        return true;
    const DirectRomStep return_to_movement = {0x83be32u, 0u, 0x60u, 1u, 6u};
    if (*pc != return_to_movement.site || cpu->S != 0x1ff4u ||
        lufia2_direct_continuation_runtime.owner_crossed(0x1ff6u) || cpu->ram[0x1ff5u] != 0x76u ||
        cpu->ram[0x1ff6u] != 0xbdu)
        return false;
    return Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
        result, &return_to_movement, 1u);
}

static bool ResumeDirectPlayerSecondaryProbe(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83c0efu || !cpu->ram || cpu->S != 0x1ff2u ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff5u] != 0x84u ||
        cpu->ram[0x1ff6u] != 0xbdu || cpu->ram[0x1ff7u] != 0xbau ||
        cpu->ram[0x1ff8u] != 0xbcu)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const uint64_t before = cpu->master_cycles;
        if (site == 0x83c0efu && cpu->S == 0x1ff2u) {
            lufia2_field_player_continuation_host.resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
        } else if (site == 0x83ab4fu) {
            if (cpu->S != 0x1ff1u ||
                Lufia2DecompStackLongReturn(cpu->ram + 0x1ff2u) != 0x83c068u ||
                !lufia2_field_player_continuation_host.resume_record(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x1ff4u, 0x83c069u))
                return false;
        } else if (site == 0x83c078u) {
            if (cpu->S != 0x1ff4u || lufia2_direct_continuation_runtime.owner_crossed(0x1ff6u))
                return false;
            static const DirectRomStep tail = {0x83c078u, 0u, 0x60u, 1u, 6u};
            return Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u);
        } else if (site >= 0x83c01fu && site < 0x83c078u) {
            uint32_t target;
            unsigned frame_size = 3u;
            switch (site) {
            case 0x83c021u: case 0x83c035u: target = 0x83fb12u; break;
            case 0x83c027u: target = 0x83c079u; break;
            case 0x83c030u: target = 0x83c0efu; frame_size = 2u; break;
            case 0x83c039u: target = 0x83fb9fu; frame_size = 2u; break;
            case 0x83c04fu: target = 0x80dcdau; break;
            case 0x83c065u: target = 0x83ab4fu; break;
            case 0x83c06du: target = 0x83d350u; break;
            case 0x83c073u: target = 0x848766u; break;
            default:
                if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                        write_epoch, dynamic_epoch, result, 0x83c01fu, 0x83c078u))
                    return true;
                if (*pc == site)
                    return false;
                continue;
            }
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (child == DIRECT_FIELD_CALL_DECLINED)
                return false;
        } else {
            return false;
        }
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->master_cycles == before)
            return false;
    }
}

static bool ResumeDirectPlayerMovementRegionTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    while (*pc >= 0x83bd6bu && *pc < 0x83bd96u && cpu->S == 0x1ff6u) {
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x83bd6bu, 0x83bd96u))
            return true;
        uint32_t target;
        unsigned frame_size = 2u;
        switch (*pc) {
        case 0x83bd74u: target = 0x83bdfcu; break;
        case 0x83bd82u: target = 0x83c01cu; break;
        case 0x83bd8fu: target = 0x83d350u; frame_size = 3u; break;
        default:
            return ResumeDirectPlayerMovementTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        }
        const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && target == 0x83bdfcu &&
            *pc == 0x83c0efu && cpu->S == 0x1ff2u &&
            cpu->ram[0x1ff3u] == 0x03u && cpu->ram[0x1ff4u] == 0xbeu) {
            lufia2_field_player_continuation_host.resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
            if (ResumeDirectPlayerMovementCellExit(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x83bd77u && cpu->S == 0x1ff6u)
                continue;
        }
        if (child == DIRECT_FIELD_CALL_HANDOFF && target == 0x83c01cu) {
            if (ResumeDirectPlayerSecondaryProbe(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x83bd85u && cpu->S == 0x1ff6u)
                continue;
        }
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    return ResumeDirectPlayerMovementTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectPlayerMovementRegion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc == 0x83fb71u && ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x83bd2fu || cpu->S != 0x1ff6u)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x83bd2fu, 0x83bd45u))
        return true;
    if (*pc != 0x83bd44u)
        return false;
    const DirectFieldCallFlow movement = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83fb12u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerFacingCellCall);
    if (movement == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (movement != DIRECT_FIELD_CALL_NEXT || *pc != 0x83bd48u)
        return false;
    const DirectFieldCallFlow probe = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83fb8bu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (probe == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (probe != DIRECT_FIELD_CALL_NEXT || *pc != 0x83bd4bu)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x83bd4bu, 0x83bd5bu))
        return true;
    if (*pc != 0x83bd5au)
        return false;
    const DirectFieldCallFlow action = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83d350u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (action == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (action != DIRECT_FIELD_CALL_NEXT || *pc != 0x83bd5eu)
        return false;
    const DirectFieldCallFlow vehicle = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x8eb63bu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (vehicle == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (vehicle == DIRECT_FIELD_CALL_HANDOFF &&
        Lufia2ResumeFieldPlayerItemRegion(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x83bd62u))
        return true;
    return ResumePlayerMovementAfterItemRegion(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumePlayerMovementAfterItemRegion(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83bd62u)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x83bd62u, 0x83bd68u))
        return true;
    if (*pc != 0x83bd67u)
        return ResumeDirectPlayerMovementTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    const DirectFieldCallFlow terrain = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x8ebbafu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (terrain == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (terrain != DIRECT_FIELD_CALL_NEXT)
        return false;
    return ResumeDirectPlayerMovementRegionTail(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeFieldPlayerMovementProbe(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    const DirectFieldCallFlow cell = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83fb71u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectPlayerCellProbeCall);
    if (cell == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return ResumeDirectPlayerMovementRegion(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE) && defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
static bool ResumeDirectPlayerInteraction(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    const bool selected_item = *pc == 0x83c252u;
    if (!cpu->ram || cpu->S != (selected_item ? 0x1ff6u : 0x1ff2u) ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff7u] != (selected_item ? 0xaeu : 0x7au) || cpu->ram[0x1ff8u] != 0xbcu ||
        cpu->ram[0x1ff9u] != 0x1fu || cpu->ram[0x1ffau] != 0xbcu ||
        cpu->ram[0x1ffbu] != 0xbbu || cpu->ram[0x1ffcu] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838080u)
        return false;
    if (!selected_item) {
        const uint16_t inner = cpu->ram[0x1ff3u] | (uint16_t)cpu->ram[0x1ff4u] << 8;
        const uint16_t outer = cpu->ram[0x1ff5u] | (uint16_t)cpu->ram[0x1ff6u] << 8;
        if ((inner != 0xc410u || outer != 0xbf01u) && (inner != 0xc3f9u || outer != 0xbf06u))
            return false;
    }

    for (;;) {
        const uint32_t site = *pc;
        const uint64_t before = cpu->master_cycles;
        if (site == 0x83c0efu) {
            lufia2_field_player_continuation_host.resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
        } else if (site == 0x83bf3du || site == 0x83bf13u || site == 0x83c3f6u ||
                   site == 0x83c40du || site == 0x83c43fu || site == 0x83c441u ||
                   site == 0x83c289u || site == 0x83c2fdu || site == 0x83c32cu || site == 0x83c33cu) {
            if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u))
                return false;
            const DirectRomStep tail = {site, 0u, 0x60u, 1u, 6u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u))
                return true;
        } else if (site == 0x83ab4fu) {
            const uint16_t record_stack = selected_item ? 0x1ff1u : 0x1fecu;
            if (cpu->S != record_stack ||
                Lufia2DecompStackLongReturn(cpu->ram + record_stack + 1u) != 0x83c333u ||
                !lufia2_field_player_continuation_host.resume_record(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, record_stack + 3u, 0x83c334u))
                return false;
        } else if (site == 0x83fb71u) {
            if (ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
        } else if ((site == 0x83bc7bu || (selected_item && site == 0x83bcafu)) && cpu->S == 0x1ff8u) {
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x83bc7bu, 0x83bcbbu))
                return true;
            return ResumeDirectPlayerMovementCaller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        } else {
            uint32_t target;
            uint8_t frame_size = 2u;
            switch (site) {
            case 0x83bf04u: target = 0x83c3dcu; break;
            case 0x83bf09u: target = 0x83c375u; break;
            case 0x83bf0fu: target = 0x83c24fu; break;
            case 0x83bf33u: case 0x83c3e3u: case 0x83c417u: target = 0x83c0efu; break;
            case 0x83bf39u: target = 0x83fb12u; frame_size = 3u; break;
            case 0x83c3e6u: case 0x83c3eeu: case 0x83c411u: case 0x83c41au: target = 0x83f988u; break;
            case 0x83c3ebu: case 0x83c3f7u: case 0x83c40eu: target = 0x83bf33u; break;
            case 0x83c407u: target = 0x83fb51u; frame_size = 3u; break;
            case 0x83c252u: case 0x83c2b9u: case 0x83c420u: target = 0x83fb71u; frame_size = 3u; break;
            case 0x83c270u: target = 0x83c692u; break;
            case 0x83c28cu: case 0x83c29du: target = 0x83c311u; break;
            case 0x83c296u: case 0x83c2b1u: target = 0x83c2feu; break;
            case 0x83c2a8u: target = 0x80e722u; frame_size = 3u; break;
            case 0x83c2b6u: target = 0x83c0efu; break;
            case 0x83c2c9u: target = 0x83c33du; break;
            case 0x83c2ceu: target = 0x83c32du; break;
            case 0x83c2d4u: target = 0x83d3a1u; frame_size = 3u; break;
            case 0x83c2dau: target = 0x83df87u; frame_size = 3u; break;
            case 0x83c2f5u: target = 0x83fcb4u; break;
            case 0x83c2fau: target = 0x83c7c7u; break;
            case 0x83c312u: target = 0x83c32du; break;
            case 0x83c318u: target = 0x83d3a1u; frame_size = 3u; break;
            case 0x83c31du: target = 0x83df87u; frame_size = 3u; break;
            case 0x83c330u: target = 0x83ab4fu; frame_size = 3u; break;
            default:
                if ((site >= 0x83bf02u && site <= 0x83bf13u) ||
                    (site >= 0x83bf33u && site <= 0x83bf3du)) {
                    const uint32_t start = site < 0x83bf33u ? 0x83bf02u : 0x83bf33u;
                    const uint32_t end = site < 0x83bf33u ? 0x83bf14u : 0x83bf3eu;
                    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, start, end))
                        return true;
                } else if (site >= 0x83c3dcu && site < 0x83c442u) {
                    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, 0x83c3dcu, 0x83c442u))
                        return true;
                } else if (site >= 0x83c252u && site <= 0x83c2fdu) {
                    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, 0x83c252u, 0x83c2feu))
                        return true;
                } else if (site >= 0x83c311u && site <= 0x83c33cu) {
                    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, 0x83c311u, 0x83c33du))
                        return true;
                } else {
                    return false;
                }
                if (*pc == site)
                    return false;
                continue;
            }
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (child == DIRECT_FIELD_CALL_DECLINED)
                return false;
        }
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->master_cycles == before)
            return false;
    }
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_PROBE)
static bool ResumeDirectPlayerCellFollowup(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x83bcf2u, 0x83f988u, 2u}, {0x83bcf9u, 0x83fb12u, 3u},
        {0x83bcfdu, 0x83f988u, 2u}, {0x83bd07u, 0x83fb71u, 3u},
        {0x83bd1bu, 0x83d87du, 2u}, {0x83bd28u, 0x83c0efu, 2u},
        {0x83bd2bu, 0x83fb71u, 3u}, {0x83bd9cu, 0x83fc69u, 2u},
        {0x83bd9fu, 0x83c0efu, 2u}, {0x83bda2u, 0x83fb71u, 3u},
    };
    if (!cpu->ram || *pc != 0x83bcf2u || cpu->S != 0x1ff6u ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff7u] != 0xbau || cpu->ram[0x1ff8u] != 0xbcu)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        if (cpu->S != 0x1ff6u || cpu->PB != 0x83u || cpu->DB != 0x83u)
            return false;
        if (site == 0x83bd2fu)
            return ResumeDirectPlayerMovementRegion(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (site == 0x83bda6u)
            return RunDirectPlayerCellDirection(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (site >= 0x83bdb6u && site <= 0x83bdc7u)
            return ResumeDirectPlayerMovementCommit(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        if (site >= 0x83bdcau && site <= 0x83bdfbu)
            return ResumeDirectPlayerMovementTail(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        unsigned index = 0u;
        while (index < sizeof calls / sizeof calls[0] && calls[index].site != site)
            ++index;
        if (index < sizeof calls / sizeof calls[0]) {
            const uint32_t target = calls[index].target;
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target,
                calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch,
                result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
            if (child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            if (*pc == 0x83fb71u && target == 0x83fb71u) {
                if (ResumeDirectPlayerMapCell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            } else if (*pc == 0x83c0efu && target == 0x83c0efu) {
                lufia2_field_player_continuation_host.resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
                if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
            }
            if (*pc == site + calls[index].frame_size + 1u)
                continue;
            return false;
        }
        const uint64_t before = cpu->master_cycles;
        if (site > 0x83bcf2u && site < 0x83bd2bu) {
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x83bcf2u, 0x83bd2bu))
                return true;
        } else if (site >= 0x83bd96u && site < 0x83bdb6u) {
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, 0x83bd96u, 0x83bdb6u))
                return true;
        }
        if (cpu->master_cycles == before)
            return false;
    }
}
#endif

static FieldPlayerFlow PlayerFlow(bool finished) {
    return finished ? FIELD_PLAYER_FINISHED : FIELD_PLAYER_INCOMPLETE;
}

FieldPlayerFlow Lufia2DispatchFieldPlayer(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    for (;;) {
        const uint32_t site = *pc;
        const uint64_t clock = cpu->master_cycles;
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
        if (site == 0x83ddcau || site == 0x83dde9u || site == 0x83dccdu) {
            if (Lufia2ResumeFieldPlayerTerrainActor(cpu, pc, steps,
                    lufia2_direct_continuation_runtime.step_cap(), write_epoch, dynamic_epoch, result))
                return FIELD_PLAYER_FINISHED;
        }
#endif
        if (*pc == 0x83f9d4u && Lufia2ResumeFieldPlayerTerrainOffset(cpu, pc, steps,
                lufia2_direct_continuation_runtime.step_cap(), write_epoch, dynamic_epoch, result))
            return FIELD_PLAYER_FINISHED;
        if (*pc == site || cpu->master_cycles <= clock ||
            (*pc != 0x83ddcau && *pc != 0x83dde9u && *pc != 0x83dccdu && *pc != 0x83f9d4u))
            break;
    }
    if (*pc == 0x83bd7cu && cpu->ram && cpu->S == 0x1ff6u &&
        cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->x_flag &&
        !cpu->D && !cpu->_flag_D && cpu->ram[0x1ff7u] == 0xbau &&
        cpu->ram[0x1ff8u] == 0xbcu && cpu->ram[0x1ff9u] == 0x1fu &&
        cpu->ram[0x1ffau] == 0xbcu)
        return PlayerFlow(ResumeDirectPlayerMovementRegionTail(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result));
    if (*pc == 0x83bcf2u)
        return PlayerFlow(ResumeDirectPlayerCellFollowup(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result));
    if (*pc >= 0x83bdb6u && *pc <= 0x83bdc7u)
        return PlayerFlow(ResumeDirectPlayerMovementCommit(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result));
    if (*pc >= 0x83bdcau && *pc <= 0x83bdfbu)
        return PlayerFlow(ResumeDirectPlayerMovementTail(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result));
#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
    if ((*pc == 0x83bf3du || *pc == 0x83c252u) &&
        ResumeDirectPlayerInteraction(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return FIELD_PLAYER_FINISHED;
#endif
    if (*pc == 0x83c0efu) {
        lufia2_field_player_continuation_host.resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
        if (*pc == 0x83be04u) {
            const long cap = lufia2_direct_continuation_runtime.step_cap();
            if (ResumeDirectPlayerMovementCellExit(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return FIELD_PLAYER_FINISHED;
            return PlayerFlow(*pc == 0x83bd77u && cpu->S == 0x1ff6u &&
                ResumeDirectPlayerMovementRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result));
        }
        if (*pc == 0x83bf36u)
            return PlayerFlow(RunDirectPlayerFacingCellProbe(cpu, pc, steps, write_epoch, dynamic_epoch, result));
        if (*pc == 0x83bcf2u)
            return PlayerFlow(ResumeDirectPlayerCellFollowup(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
                write_epoch, dynamic_epoch, result));
        if (*pc == 0x83bd2bu && cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->D)
            return PlayerFlow(Lufia2ResumeFieldPlayerMovementProbe(cpu, pc, steps, write_epoch, dynamic_epoch, result));
        if (*pc == 0x83bda2u && cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->D) {
            const long step_cap = lufia2_direct_continuation_runtime.step_cap();
            const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83fb71u, 3u,
                steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectPlayerCellProbeCall);
            if (flow == DIRECT_FIELD_CALL_FINISHED ||
                lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
                return FIELD_PLAYER_FINISHED;
            if (flow == DIRECT_FIELD_CALL_NEXT && *pc == 0x83bda6u)
                return PlayerFlow(RunDirectPlayerCellDirection(cpu, pc, steps, step_cap,
                    write_epoch, dynamic_epoch, result));
            if (flow != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x83fb71u)
                return FIELD_PLAYER_INCOMPLETE;
            const DirectFieldCallFlow offset = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83f9d4u, 2u,
                steps, step_cap, write_epoch, dynamic_epoch, result, RunDirectPlayerCellProbeCall);
            if (offset == DIRECT_FIELD_CALL_FINISHED ||
                lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
                return FIELD_PLAYER_FINISHED;
            if (offset != DIRECT_FIELD_CALL_NEXT)
                return FIELD_PLAYER_INCOMPLETE;
            if (RunDirectPlayerCellTail(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return FIELD_PLAYER_FINISHED;
            return PlayerFlow(RunDirectPlayerCellDirection(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result));
        }
    }
    return FIELD_PLAYER_DECLINED;
}
#endif
