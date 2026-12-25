#include "field_screen_continuation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_item_notice_frame.h"
#include "boundary_opcode.h"
#include "field_graphics_spans.h"
#include "field_text_continuation.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_span_clock.h"
#include "render_transfer_spans.h"

static int RunDirectScenePaletteSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    long tail_steps;
    int cycles;
    if (site == 0x80f351u)
        cycles = Lufia2DecompRunForwardBlockMove(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, &tail_steps);
    else if (site == 0x80f354u)
        cycles = Lufia2DecompRunFieldMetatile(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, &tail_steps);
    else
        return 0;
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

bool Lufia2ResumeScenePalette(const FieldScreenHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if ((!(*pc >= 0x80f1f0u && *pc <= 0x80f2f2u) &&
         !(*pc >= 0x80f338u && *pc <= 0x80f35au)) ||
        cpu->PB != 0x80u || !cpu->ram || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f05u || cpu->S > 0x1ffcu)
        return false;
    if (*pc < 0x80f2e5u &&
        timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x80f1f0u, 0x80f2e5u))
        return true;
    if (*pc == 0x80f24bu) {
        const uint16_t stack = cpu->S;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x808e9du, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x808e9du || cpu->S + 3u != stack)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x808e9du, 0x808eefu))
            return true;
        if (*pc >= 0x808eefu && *pc <= 0x808f92u &&
            host->resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x80f24fu || cpu->S != stack)
            return false;
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x80f24fu, 0x80f2e5u))
            return true;
    }
    if (*pc == 0x80f2e5u) {
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x80f338u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_HANDOFF && child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc >= 0x80f338u && *pc <= 0x80f35au &&
        (cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u) ||
         Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x80f2e8u))
        return false;
    while (*pc >= 0x80f338u && *pc <= 0x80f35au) {
        if (!timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, *pc, &registers, &opcode) ||
            (opcode == 0x6bu && *pc != 0x80f35au))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectScenePaletteSpan);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x80f2e9u, 0x80f2f2u))
        return true;
    if (*pc != 0x80f2f2u || cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u) ||
        !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset))
        return false;
    timing->run_boundary(cpu, &registers, *pc, 0x6bu, 6u, steps,
        write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static int RunDirectFieldScreenShakeCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x848145u, false, true, true);
}

DirectFieldCallFlow Lufia2ResumeIdleScreenEffects(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const uint32_t exit = 0x8480bfu;
    const bool item_notice = Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fe6u) &&
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) == 0x8381a0u && !cpu->ram[0x1261u];
    if (*pc != 0x848000u || !cpu->ram || cpu->PB != 0x84u || (cpu->DB != 0x83u && !item_notice) ||
        !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1262u] || stack < 0x1f08u || stack > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x809c75u ||
        timing->owner_crossed(stack + 3u))
        return DIRECT_FIELD_CALL_HANDOFF;
    const uint8_t effects = cpu->ram[0x1261u];
    if (effects && effects != 0x04u && effects != 0x88u)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (effects == 0x04u) {
        const uint32_t shake_call = 0x848007u;
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, *pc, shake_call))
            return DIRECT_FIELD_CALL_FINISHED;
        if (*pc != shake_call || cpu->S != stack)
            return DIRECT_FIELD_CALL_HANDOFF;
        const DirectFieldCallFlow shake = timing->run_call(cpu, pc, 0x848145u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectFieldScreenShakeCall);
        if (shake == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return DIRECT_FIELD_CALL_FINISHED;
        if (shake != DIRECT_FIELD_CALL_NEXT || *pc != shake_call + 3u || cpu->S != stack)
            return DIRECT_FIELD_CALL_HANDOFF;
    }
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, *pc, exit))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != exit || cpu->S != stack ||
        !timing->boundary_ready(cpu, exit, 1u, *steps, cap))
        return DIRECT_FIELD_CALL_HANDOFF;
    Interp816 registers = timing->make_registers(cpu, exit);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, exit, 0x6bu, 1u, &offset))
        return DIRECT_FIELD_CALL_HANDOFF;
    timing->run_accounted_span(cpu, &registers, pc, 0x6bu, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    return *pc == 0x809c76u && cpu->S == stack + 3u ?
        DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}

static int RunDirectFieldRaiseBrightnessCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x8480e6u, false, true, true);
}

static DirectFieldCallFlow RunDirectFieldBrightness(const FieldScreenHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t call = 0x809c72u;
    const uint32_t entry = 0x848000u;
    const uint32_t raise = 0x848011u;
    const uint32_t tail = 0x848014u;
    const uint32_t return_site = 0x8480bfu;
    if (*pc != call || !cpu->ram || cpu->DB != 0x83u || !cpu->x_flag ||
        cpu->ram[0x1261u] != 0x02u || cpu->ram[0x1262u] ||
        host->bounce_target_excluded(entry) ||
        !timing->boundary_ready(cpu, call, 4u, *steps, cap))
        return DIRECT_FIELD_CALL_DECLINED;
    Interp816 registers = timing->make_registers(cpu, call);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, call, 0x22u, 4u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x00u) ||
        Lufia2CodeByteDiffers(cart, offset + 2u, 0x80u) || Lufia2CodeByteDiffers(cart, offset + 3u, 0x84u))
        return DIRECT_FIELD_CALL_DECLINED;

    const uint16_t stack = cpu->S;
    timing->run_boundary(cpu, &registers, call, 0x22u, 8u,
        steps, write_epoch, dynamic_epoch, Lufia2RunDirectTextOpcode);
    *pc = entry;
    ++*steps;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, entry, raise))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != raise)
        return DIRECT_FIELD_CALL_HANDOFF;
    const DirectFieldCallFlow child = timing->run_call(cpu, pc, 0x8480e6u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectFieldRaiseBrightnessCall);
    if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != tail || cpu->S + 3u != stack)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, tail, return_site))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != return_site || !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
        return DIRECT_FIELD_CALL_HANDOFF;
    registers = timing->make_registers(cpu, *pc);
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset))
        return DIRECT_FIELD_CALL_HANDOFF;
    timing->run_accounted_span(cpu, &registers, pc, 0x6bu, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    return *pc == 0x809c76u && cpu->S == stack ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_HANDOFF;
}

bool Lufia2RunFieldScreenTick(const FieldScreenHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if ((*pc != 0x809c72u && *pc != 0x809c76u) || cpu->PB != 0x80u || !cpu->ram ||
        cpu->S < 0x1f08u || cpu->S > 0x1ffcu ||
        !cpu->m_flag || cpu->D || cpu->_flag_D)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
    if (caller != 0x838076u && caller != 0x8381a0u)
        return false;

    const long step_cap = timing->step_cap();
    DirectFieldCallFlow effects = DIRECT_FIELD_CALL_NEXT;
    if (*pc == 0x809c72u) {
        effects = RunDirectFieldBrightness(host, cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
        if (effects == DIRECT_FIELD_CALL_DECLINED)
            effects = timing->run_call(cpu, pc, 0x848000u, 3u,
                steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunDirectTextOpcode);
        if (effects == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x848000u)
            effects = Lufia2ResumeIdleScreenEffects(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
    }
    if (effects == DIRECT_FIELD_CALL_FINISHED ||
        timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (effects != DIRECT_FIELD_CALL_NEXT || *pc != 0x809c76u)
        return false;

    DirectFieldCallFlow timers = timing->run_call(cpu, pc, 0x80c21au, 2u,
        steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunDirectTextOpcode);
    if (timers == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80c21au)
        timers = host->resume_window_timer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    if (timers == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (timers != DIRECT_FIELD_CALL_NEXT || *pc != 0x809c79u)
        return false;
    const DirectFieldCallFlow text = Lufia2RunDirectFieldText(cpu, pc, steps, step_cap,
        write_epoch, dynamic_epoch, result);
    return text == DIRECT_FIELD_CALL_FINISHED ||
        timing->finish_wait(cpu, *pc, *steps, step_cap, result);
}

static int RunDirectRecoveryAnimationCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x838682u, false, true, true);
}

static int RunDirectRecoveryActorSlotCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x83bb93u, true, true, true);
}

static bool FieldAnimationReady(const CpuState *cpu) {
    const bool item_notice = Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fecu);
    return cpu->PB == 0x83u && (cpu->DB == 0x83u || item_notice) &&
        cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D;
}

FieldScreenRouteFlow Lufia2RunFieldScreenRoutes(const FieldScreenRoutes *routes, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc == 0x838198u && cpu->PB == 0x83u && cpu->m_flag && cpu->x_flag &&
        Lufia2DecompIsWramByte(((uint32_t)cpu->DB << 16) | 0x17acu)) {
        static const DirectFieldTextStep prefix[] = {
            {0x838198u, 0x00ffu, 0xa9u, 2u, 2u},
            {0x83819au, 0x17acu, 0x8du, 3u, 4u},
        };
        const long step_cap = timing->step_cap();
        for (unsigned index = 0u; index < sizeof prefix / sizeof prefix[0]; ++index) {
            if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
                return FIELD_SCREEN_ROUTE_FINISHED;
            if (*pc != prefix[index].site ||
                !Lufia2RunDirectTextStep(cpu, &prefix[index], pc, steps, step_cap, write_epoch, dynamic_epoch))
                break;
        }
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return FIELD_SCREEN_ROUTE_FINISHED;
        if (*pc != 0x83819du)
            return FIELD_SCREEN_ROUTE_INCOMPLETE;
        const DirectFieldCallFlow flow = timing->run_call(cpu, pc, 0x809c72u, 3u,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunDirectTextOpcode);
        if (flow == DIRECT_FIELD_CALL_FINISHED ||
            timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return FIELD_SCREEN_ROUTE_FINISHED;
    }
    const bool field_tick_entry = *pc == 0x809c72u;
    if (field_tick_entry && Lufia2RunFieldScreenTick(routes->screen, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return FIELD_SCREEN_ROUTE_FINISHED;
    if (*pc == 0x838077u && cpu->S == 0x1fffu && cpu->PB == 0x83u && cpu->DB == 0x83u) {
        if (timing->run_services(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return FIELD_SCREEN_ROUTE_FINISHED;
        if (routes->resume_region && (*pc == 0x838265u || *pc == 0x838268u) &&
            routes->resume_region(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result))
            return FIELD_SCREEN_ROUTE_FINISHED;
        if (routes->resume_player_probe && *pc == 0x83c0efu && cpu->S == 0x1ff4u && cpu->ram &&
            cpu->ram[0x1ff5u] == 0x2au && cpu->ram[0x1ff6u] == 0xbdu) {
            routes->resume_player_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
            if (*pc == 0x83bd2bu && cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->D)
                return routes->resume_movement_probe(cpu, pc, steps, write_epoch, dynamic_epoch, result)
                    ? FIELD_SCREEN_ROUTE_FINISHED : FIELD_SCREEN_ROUTE_INCOMPLETE;
        }
        return FIELD_SCREEN_ROUTE_INCOMPLETE;
    }
    if (field_tick_entry && *pc != 0x8381a1u)
        return FIELD_SCREEN_ROUTE_INCOMPLETE;
    if (*pc == 0x8381a1u && FieldAnimationReady(cpu)) {
        const long cap = timing->step_cap();
        const DirectFieldCallFlow animated = timing->run_call(cpu, pc, 0x838682u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryAnimationCall);
        if (animated == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return FIELD_SCREEN_ROUTE_FINISHED;
    }
    if (*pc == 0x8381a4u && FieldAnimationReady(cpu)) {
        const long cap = timing->step_cap();
        const DirectFieldCallFlow actors = timing->run_call(cpu, pc, 0x83bb93u, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryActorSlotCall);
        if (actors == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return FIELD_SCREEN_ROUTE_FINISHED;
        if (routes->resume_actor_slots && actors == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83bb93u) {
            if (routes->resume_actor_slots(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return FIELD_SCREEN_ROUTE_FINISHED;
            if (routes->resume_reward && *pc == 0x8ec2aeu)
                return routes->resume_reward(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)
                    ? FIELD_SCREEN_ROUTE_FINISHED : FIELD_SCREEN_ROUTE_INCOMPLETE;
        }
        return FIELD_SCREEN_ROUTE_INCOMPLETE;
    }
    return FIELD_SCREEN_ROUTE_CONTINUE;
}
#endif
