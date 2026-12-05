#include "battle_frame_upkeep.h"
#include "battle_display_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_counter_continuation.h"
#include "battle_result_continuation.h"
#include "boundary_opcode.h"
#include "direct_continuation_runtime.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

bool Lufia2DecompTurnDisplayRegionHookOwned(uint32_t, InterpPreOpcodeHook);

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
    return RunBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
               children->counter_wait_owned) ||
           lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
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

static bool FinishBattleDisplayModeQueue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children, uint16_t stack) {
    if (*pc != 0x85ecdbu || cpu->S != stack - 5u || cpu->DB != 0x97u ||
        cpu->m_flag || cpu->x_flag ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859d1fu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != 0x8594e3u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 7u) != 0x81b189u)
        return false;
    static const struct { uint32_t begin, end; uint8_t pop; } returns[] = {
        {0x859d20u, 0x859d32u, 3u},
        {0x8594e4u, 0x8594e6u, 6u},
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
        if (*pc != returns[index].begin || cpu->S != stack - 5u + returns[index].pop)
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
    return false;
}

static bool ResumeDirectBattleDisplayModeUploads(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children, uint16_t stack) {
    if (*pc == 0x85ecdbu &&
        FinishBattleDisplayModeQueue(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, children, stack))
        return true;
    if (*pc != 0x81b18au || cpu->S != stack + 4u)
        return false;
    cpu->PB = 0x81u;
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
    if (upload != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ecdbu || cpu->S != stack - 2u ||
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
        if (*pc == 0x859ddau &&
            !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompTurnDisplayRegionHookOwned) &&
            lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x859ddau, 0x859decu))
            return true;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x859decu || cpu->S != stack + 1u)
            return false;
        const DirectFieldCallFlow queued = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x85ecdbu, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, children->second_upload);
        if (queued == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (queued != DIRECT_FIELD_CALL_HANDOFF && queued != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc != 0x859df0u) {
        if (*pc != 0x85ecdbu || cpu->S != stack - 2u ||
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
    if (*pc == 0x859df0u &&
        !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompTurnDisplayRegionHookOwned) &&
        lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x859df0u, 0x859e04u))
        return true;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (cpu->S != stack + 1u || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
        !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x859e04u, 0x6bu))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (cpu->S != stack + 4u || !RunDisplayBoundary(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, 0x81b192u, 0x22u))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (children->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack + 1u, 0x81b195u, 0x97u))
        return true;
    return FinishBattleDisplayWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        children);
}

static bool BattleDisplayActionFrameMatches(const CpuState *cpu, uint16_t stack, uint8_t expected_bank) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!cpu->ram || (stack != 0x1fc9u && stack != 0x1fccu && stack != 0x1fcdu) ||
        cpu->PB != 0x81u || cpu->DB != expected_bank || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || timing->owner_crossed(stack + 4u))
        return false;
    const uint8_t saved_bank = cpu->ram[stack + 1u];
    if (saved_bank != 0x97u && (stack == 0x1fc9u || saved_bank != 0x84u))
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 2u);
    const uint32_t parent = Lufia2DecompStackLongReturn(cpu->ram + stack + 5u);
    return (caller == 0x81b15bu && parent == 0x81b097u) ||
        (caller == 0x81b185u && parent == 0x81b0a1u);
}

bool Lufia2ResumeBattleDisplayMode(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children) {
    const uint16_t stack = cpu->S;
    const long cap = lufia2_direct_continuation_runtime.step_cap();
    if (!BattleDisplayActionFrameMatches(cpu, stack, 0x97u))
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
    if (site == 0x81b186u &&
        (child == DIRECT_FIELD_CALL_HANDOFF || (child == DIRECT_FIELD_CALL_NEXT && *pc == 0x81b18au)))
        return ResumeDirectBattleDisplayModeUploads(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, children, stack);
    if (child != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (children->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, 0x818a5bu, 0x7eu))
        return true;
    return FinishBattleDisplayWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        children);
}

bool Lufia2RunBattleDisplayCleanupWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children) {
    const uint32_t site = *pc;
    const uint16_t stack = cpu->S;
    const DirectFieldCallFlow frame = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (frame == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (frame != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (children->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, site + 3u, 0x97u))
        return true;
    return FinishBattleDisplayWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        children);
}

static bool RunDirectBattleSpriteUploadReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint32_t site) {
    return *pc == site &&
        Lufia2RunBattleResultReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x6bu);
}

static bool RunDirectBattleSpriteUpload(const BattleDisplayChildren *children, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint32_t target, uint32_t caller, uint16_t stack) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc == 0x85ecdbu && cpu->S == stack - 6u && !cpu->m_flag && !cpu->x_flag &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == target + 3u &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) == caller + 3u) {
        if (children->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (!RunDirectBattleSpriteUploadReturn(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, 0x85ecefu))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    const uint32_t return_site = target + 22u;
    if (*pc != target + 4u || cpu->S != stack - 3u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != caller + 3u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, target + 4u, return_site))
        return true;
    if (!RunDirectBattleSpriteUploadReturn(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, return_site))
        return false;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeBattleDisplaySpriteUpload(const BattleDisplayChildren *children, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    const uint16_t stack = cpu->S;
    if (!BattleDisplayActionFrameMatches(cpu, stack, 0x97u))
        return false;

    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818befu, 0x818bfbu))
        return true;
    while (*pc >= 0x818bfbu && *pc < 0x818c01u) {
        if (children->effect_clear_owned && *pc == 0x818bfbu && timing->run_hook(cpu, pc, steps, write_epoch,
                dynamic_epoch, children->effect_clear_owned)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        const uint32_t site = *pc;
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !timing->find_opcode(cpu, site, &opcode))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    static const struct { uint32_t begin, site, target; uint8_t frame; } calls[] = {
        {0x818c01u, 0x818c13u, 0x81b974u, 2u},
        {0x818c16u, 0x818c27u, 0x859c08u, 3u},
        {0x818c2bu, 0x818c2bu, 0x859bf1u, 3u},
        {0x818c2fu, 0x818c36u, 0x81b9afu, 3u},
        {0x818c3au, 0x818c3eu, 0x81c2c0u, 2u},
        {0x818c41u, 0x818c41u, 0x859aaau, 3u},
        {0x818c45u, 0x818c45u, 0x858a2fu, 3u},
        {0x818c49u, 0x818c49u, 0x859abcu, 3u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        const uint32_t site = calls[index].site;
        if (*pc != calls[index].begin || cpu->S != stack)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, calls[index].begin, site))
            return true;
        if (*pc != site)
            return false;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, calls[index].target,
            calls[index].frame, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunAotCallSite);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && (site == 0x818c27u || site == 0x818c2bu)) {
            if (RunDirectBattleSpriteUpload(children, cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, calls[index].target, site, stack))
                return true;
            if (*pc != site + 4u)
                return false;
        } else if (child != DIRECT_FIELD_CALL_NEXT) {
            return false;
        }
    }
    if (*pc != 0x818c4du || cpu->S != stack)
        return false;
    return Lufia2RunBattleDisplayCleanupWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, children);
}

bool Lufia2ResumeBattleDisplayCleanup(const BattleDisplayChildren *children, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (!BattleDisplayActionFrameMatches(cpu, stack, 0x7eu))
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x818bd6u, 0x818be3u))
        return true;
    if (*pc != 0x818be3u || cpu->S != stack || cpu->DB != 0x97u)
        return false;
    const DirectFieldCallFlow prepared = timing->run_call(cpu, pc, 0x858a39u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (prepared == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (prepared != DIRECT_FIELD_CALL_NEXT || *pc != 0x818be7u || cpu->S != stack)
        return false;
    const DirectFieldCallFlow rendered = timing->run_call(cpu, pc, 0x858a2fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (rendered == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (rendered != DIRECT_FIELD_CALL_NEXT || *pc != 0x818bebu || cpu->S != stack)
        return false;
    return Lufia2RunBattleDisplayCleanupWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, children);
}

bool Lufia2RunBattleDisplayWaitRoutes(const BattleDisplayWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if ((Lufia2BattleRenderCountdownSite(*pc) || *pc == 0x81c334u || *pc == 0x81c355u || *pc == 0x85ec81u) &&
        host->resume_frame_loop &&
        host->resume_frame_loop(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x81d466u && host->resume_target_frame &&
        host->resume_target_frame(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x85ecdeu && cpu->S == 0x1fd6u && host->resume_second_queue &&
        host->resume_second_queue(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x81cb99u && host->resume_command_draw &&
        host->resume_command_draw(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x818a5cu && host->resume_actor_prelude &&
        host->resume_actor_prelude(host->actor_frame, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return (*pc == 0x8195f6u || *pc == 0x819634u) && host->resume_display_command &&
        host->resume_display_command(cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
