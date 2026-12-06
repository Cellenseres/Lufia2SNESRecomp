#include "field_region_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "direct_field_call.h"
#include "direct_rom_tail.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static int RunDirectFieldEventStart(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site == 0x83b722u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x83b727u, true);
    return Lufia2DecompRunReturn(registers, site, opcode, false, registers->mf, registers->xf);
}

static bool ResumeDirectFieldEventStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83b722u || cpu->S != 0x1ff9u ||
        cpu->ram[0x1ffau] != 0x7cu || cpu->ram[0x1ffbu] != 0x82u)
        return false;
    const DirectFieldCallFlow event = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83b727u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectFieldEventStart);
    if (event == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (event != DIRECT_FIELD_CALL_NEXT || *pc != 0x83b726u || cpu->S != 0x1ff9u ||
        lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) || !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, *pc, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectFieldEventStart);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool RunFieldScriptSelectorLoad(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t site = 0x83826bu;
    if (*pc != site || !Lufia2DirectFieldBoundaryReadyWithHook(cpu, site, 3u, *steps, cap,
            Lufia2DecompFieldRegionHookOwned))
        return false;
    Interp816 registers;
    uint8_t opcode;
    if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) || opcode != 0xadu)
        return false;
    timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    return *pc == 0x83826eu;
}

bool Lufia2ResumeFieldRegionTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const FieldRegionContinuationHost *host = &lufia2_field_region_continuation_host;
    if (!cpu->ram || cpu->PB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ffeu] != 0x8eu || cpu->ram[0x1fffu] != 0x80u)
        return false;
    const bool recovery_return = *pc == 0x83828cu || *pc == 0x838295u;
    if (*pc == 0x838281u || *pc == 0x838285u || *pc == 0x83829bu ||
        *pc == 0x83829eu || recovery_return) {
        if (cpu->S != 0x1ffcu || cpu->DB != 0x83u)
            return false;
    } else if (!Lufia2DecompFieldRegionEntry(*pc) || *pc > 0x83827du ||
        cpu->S != 0x1ffbu || cpu->DB != 0x7eu || cpu->ram[0x1ffcu] != 0x83u) {
        return false;
    }
    for (unsigned boundary = 0u; boundary < 8u && Lufia2DecompFieldRegionEntry(*pc); ++boundary) {
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t selector = *pc;
        const bool at_selector = selector == 0x83826bu || selector == 0x838285u;
        /* The frame scheduler gives the selector hook the first chance to run. */
        if (at_selector && lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompFieldRegionHookOwned))
            continue;
        const FieldRegionOwnerFlow owner = host->run_owner(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, false, false, result);
        if (owner == FIELD_REGION_OWNER_FINISHED)
            return true;
        if (owner == FIELD_REGION_OWNER_CONTINUE) {
            if (*pc == 0x83b722u &&
                ResumeDirectFieldEventStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            continue;
        }
        if (*pc != selector)
            break;
        if (at_selector) {
            const uint32_t end = selector == 0x83826bu ? 0x83827au : 0x83829eu;
            if (selector == 0x83826bu) {
                if (!RunFieldScriptSelectorLoad(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
                    return false;
                if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
            }
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, selector, end))
                return true;
            if (*pc != selector)
                continue;
            return false;
        }
        if (*pc == 0x83827du) {
            static const DirectRomStep bank = {0x83827du, 0u, 0xabu, 1u, 4u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &bank, 1u))
                return true;
            if (*pc == 0x83827eu)
                continue;
            return false;
        }
        uint32_t target;
        uint8_t frame_size = 2u;
        switch (*pc) {
        case 0x838265u: target = 0x83b66eu; break;
        case 0x838268u: target = 0x83b747u; break;
        case 0x83827au: target = 0x83b711u; break;
        case 0x83827eu: target = 0x83c0efu; break;
        case 0x838281u: target = 0x83fb71u; frame_size = 3u; break;
        case 0x83829bu: target = 0x838386u; break;
        default: return false;
        }
        const DirectFieldCallFlow cell = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (cell == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (cell == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83b722u) {
            if (ResumeDirectFieldEventStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x83827du)
                continue;
        }
        if (cell != DIRECT_FIELD_CALL_NEXT)
            break;
    }
    if (*pc == 0x83828cu || *pc == 0x838295u) {
        const uint32_t branch = *pc;
        if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, branch, branch + 2u))
            return true;
    }
    if (host->counter_wait_owned && cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->S == 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0xffu && cpu->ram[0x1ff6u] == 0xafu &&
        cpu->ram[0x1ff8u] == 0x89u && cpu->ram[0x1ff9u] == 0x83u) {
        while (*pc == 0x83900eu || *pc == 0x839010u) {
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->counter_wait_owned))
                break;
        }
    }
    if (*pc != 0x83829eu || cpu->S != 0x1ffcu ||
        !host->trigger_exit(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83829fu || cpu->S != 0x1ffdu ||
        !host->trigger_exit(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return *pc == 0x83808fu &&
        host->resume_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectFieldRectangles(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = *pc;
    const bool stairs = entry == 0x83b66eu;
    const bool area = entry == 0x83b747u;
    const uint32_t caller = stairs ? 0x838268u : area ? 0x83826bu : 0x83827du;
    const uint32_t search_site = stairs ? 0x83b674u : area ? 0x83b74fu : 0x83b717u;
    const uint32_t dispatch_site = stairs ? 0u : area ? 0x83b769u : 0x83b722u;
    const uint32_t return_site = stairs ? 0x83b710u : dispatch_site + 4u;
    const uint32_t body_end = stairs ? return_site : dispatch_site;
    if (!cpu->ram || cpu->S != 0x1ff9u || cpu->PB != 0x83u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ffau] != (uint8_t)(caller - 1u) || cpu->ram[0x1ffbu] != 0x82u ||
        cpu->ram[0x1ffcu] != 0x83u || cpu->ram[0x1ffeu] != 0x8eu || cpu->ram[0x1fffu] != 0x80u)
        return false;
    while (*pc != caller) {
        const uint32_t site = *pc;
        if (site == search_site || (stairs && site == 0x83b67fu)) {
            const DirectFieldCallFlow search = timing->run_call(cpu, pc, 0x83b882u, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (search == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (search == DIRECT_FIELD_CALL_DECLINED) {
                if (stairs)
                    return false;
                const DirectRomStep enter_search = {site, 0xb882u, 0x20u, 3u, 6u};
                if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &enter_search, 1u))
                    return true;
            }
        } else if (site == 0x83b8beu || site == return_site || (stairs && site == 0x83b684u)) {
            if (timing->owner_crossed(cpu->S + 2u))
                return false;
            const DirectRomStep return_step = {site, 0u, 0x60u, 1u, 6u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &return_step, 1u))
                return true;
        } else if (site == dispatch_site) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, return_site + 1u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
        } else if (site >= entry && site < body_end) {
            if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                    entry, body_end))
                return true;
        } else if (site >= 0x83b882u && site < 0x83b8beu) {
            if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                    0x83b882u, 0x83b8beu))
                return true;
        } else {
            return false;
        }
        if (*pc == site)
            return false;
    }
    return Lufia2ResumeFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2RunFieldRegionScriptCall(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const FieldRegionContinuationHost *host = &lufia2_field_region_continuation_host;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (host->trigger_exit &&
        (*pc == 0x838268u || *pc == 0x83826bu || *pc == 0x83827du || *pc == 0x83829eu))
        return Lufia2ResumeFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (host->trigger_exit && (*pc == 0x83b66eu || *pc == 0x83b747u || *pc == 0x83b711u))
        return ResumeDirectFieldRectangles(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    const uint32_t call = 0x0083827au;
    if (*pc != call || cpu->PB != 0x83u || cpu->DB != 0x7eu || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || !cpu->ram || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
        cpu->ram[cpu->S + 1u] != 0x83u)
        return false;
    if (host->run_owner) {
        const FieldRegionOwnerFlow owner = host->run_owner(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, false, false, result);
        if (owner != FIELD_REGION_OWNER_DECLINED) {
            if (owner == FIELD_REGION_OWNER_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            return host->trigger_exit &&
                Lufia2ResumeFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        }
    }
    const DirectFieldCallFlow selected = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83b711u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (selected == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (!host->trigger_exit)
        return false;
    if (selected == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83b722u) {
        if (ResumeDirectFieldEventStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        return *pc == 0x83827du &&
            Lufia2ResumeFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    return selected == DIRECT_FIELD_CALL_NEXT &&
        Lufia2ResumeFieldRegionTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif
