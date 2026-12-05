#include "battle_display_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "direct_continuation_runtime.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static bool RunDisplayBoundary(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint32_t site, uint8_t opcode) {
    const unsigned length = opcode == 0x22u ? 4u : 1u;
    if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset))
        return false;
    lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return true;
}

static bool FinishBattleDisplayWait(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, const BattleDisplayChildren *children) {
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                children->counter_wait_owned))
            break;
    }
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeBattleEffectDisplayCommand(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children) {
    const uint16_t stack = cpu->S;
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (!cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D || stack < 0x1f08u || stack > 0x1ff9u ||
        cpu->ram[stack + 3u] != 0xa6u || cpu->ram[stack + 4u] != 0x8au ||
        cpu->ram[stack + 5u] != 0xa8u || cpu->ram[stack + 6u] != 0x8au ||
        lufia2_direct_continuation_runtime.owner_crossed(stack + 4u))
        return false;
    if (*pc == 0x819634u) {
        const uint32_t end = 0x819639u;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, *pc, end))
            return true;
        if (cpu->S != stack + 2u || !RunDisplayBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, end, 0x60u))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        return *pc == 0x818aa7u && (children->resume_effect(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result) ||
            children->run_effect_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result));
    }

    if (*pc != 0x8195f6u)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, *pc, 0x8195f8u))
        return true;
    if (*pc != 0x8195f8u || cpu->S != stack)
        return false;
    if (!RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x8195f8u, 0x22u))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (cpu->S != stack - 3u ||
        !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x859c36u, 0x22u))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85ecdbu || cpu->S != stack - 6u)
        return false;
    if (children->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
        !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x85ecefu, 0x6bu))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x859c3au || cpu->S != stack - 3u)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x859c3au, 0x859c4cu))
        return true;
    if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
        !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x859c4cu, 0x6bu))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x8195fcu || cpu->S != stack)
        return false;
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, *pc, 0x8195feu))
        return true;
    if (cpu->S != stack || !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x8195feu, 0x22u))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x85ec81u || cpu->S != stack - 3u)
        return false;
    if (children->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, 0x819601u, 0x81u))
        return true;
    return FinishBattleDisplayWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        children);
}

static bool ResumeDirectBattleDisplayModeUploads(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children) {
    if (*pc != 0x85ecdbu || cpu->S != 0x1fc4u || cpu->DB != 0x97u ||
        cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859d1fu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != 0x8594e3u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 7u) != 0x81b189u)
        return false;
    static const struct { uint32_t begin, end; uint16_t stack; } returns[] = {
        {0x859d20u, 0x859d32u, 0x1fc7u},
        {0x8594e4u, 0x8594e6u, 0x1fcau},
    };
    if (children->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
        !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x85ecefu, 0x6bu))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    for (unsigned index = 0u; index < sizeof returns / sizeof returns[0]; ++index) {
        if (*pc != returns[index].begin || cpu->S != returns[index].stack)
            return false;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, returns[index].begin, returns[index].end))
            return true;
        if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
            !RunDisplayBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, returns[index].end, 0x6bu))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x81b18au || cpu->S != 0x1fcdu)
        return false;
    const DirectFieldCallFlow setup = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x81bae8u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (setup == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (setup != DIRECT_FIELD_CALL_NEXT || *pc != 0x81b18eu)
        return false;
    const DirectFieldCallFlow upload = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x859dd4u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (upload == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (upload != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ecdbu || cpu->S != 0x1fc7u ||
        cpu->DB != 0x97u || cpu->m_flag || cpu->x_flag)
        return false;
    if (Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x859dd9u) {
        if (children->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
            !RunDisplayBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x85ecefu, 0x6bu))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x859ddau, 0x859decu))
            return true;
        if (*pc != 0x859decu || cpu->S != 0x1fcau)
            return false;
        const DirectFieldCallFlow queued = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x85ecdbu, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, children->second_upload);
        if (queued == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (queued != DIRECT_FIELD_CALL_HANDOFF && queued != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc != 0x859df0u) {
        if (*pc != 0x85ecdbu || cpu->S != 0x1fc7u ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859defu ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != 0x81b191u)
            return false;
        if (children->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
            !RunDisplayBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x85ecefu, 0x6bu))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x859df0u, 0x859e04u))
        return true;
    if (cpu->S != 0x1fcau || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
        !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x859e04u, 0x6bu))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (cpu->S != 0x1fcdu || !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x81b192u, 0x22u))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (children->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x1fcau, 0x81b195u, 0x97u))
        return true;
    return FinishBattleDisplayWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        children);
}

bool Lufia2ResumeBattleDisplayMode(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children) {
    const uint16_t stack = cpu->S;
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (!cpu->ram || stack != 0x1fc9u || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[stack + 1u] != 0x97u || lufia2_direct_continuation_runtime.owner_crossed(stack + 4u))
        return false;
    const uint32_t saved_return = Lufia2DecompStackLongReturn(cpu->ram + stack + 2u);
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + stack + 5u);
    if ((saved_return != 0x81b15bu || parent != 0x81b097u) &&
        (saved_return != 0x81b185u || parent != 0x81b0a1u))
        return false;

    if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818c51u, 0x818c57u))
        return true;
    if (cpu->S != stack + 1u || !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x818c57u, 0x6bu))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == 0x81b15cu) {
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81b15cu, 0x81b173u))
            return true;
        if (lufia2_direct_continuation_runtime.owner_crossed(stack + 7u) ||
            !RunDisplayBoundary(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x81b173u, 0x6bu))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x81b098u, 0x81b09eu))
            return true;
    }
    const uint32_t site = *pc;
    if (site != 0x81b09eu && site != 0x81b186u)
        return false;
    const uint32_t target = site == 0x81b09eu ? 0x81b174u : 0x85948cu;
    const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (site == 0x81b186u)
        return ResumeDirectBattleDisplayModeUploads(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, children);
    if (children->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x1fc6u, 0x818a5bu, 0x7eu))
        return true;
    return FinishBattleDisplayWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        children);
}

bool Lufia2RunBattleDisplayCleanupWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children) {
    const uint32_t site = *pc;
    const DirectFieldCallFlow frame = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (frame == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (frame != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (children->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, 0x1fc6u, site + 3u, 0x97u))
        return true;
    return FinishBattleDisplayWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        children);
}
#endif
