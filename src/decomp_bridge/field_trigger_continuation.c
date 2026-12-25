#include "field_trigger_continuation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <assert.h>

static void RunFieldTriggerOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    uint32_t site, uint8_t opcode, unsigned cycles, long *steps, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int (*run)(Interp816 *, uint32_t, uint8_t)) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, site, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

bool Lufia2RunFieldTriggerExitStep(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const bool restore_status = *pc == 0x83829eu;
    const uint8_t opcode = restore_status ? 0x28u : 0x60u;
    if (!timing->boundary_ready(cpu, *pc, 1u, *steps, step_cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, opcode, 1u, &rom_offset))
        return false;
    RunFieldTriggerOpcode(cpu, &registers, pc, *pc, opcode, restore_status ? 4u : 6u,
        steps, write_epoch, dynamic_epoch, restore_status
            ? Lufia2DecompRunFrameRegisterBoundary : Lufia2DecompRunFrameWaitBoundary);
    return true;
}

static bool RunFieldTriggerRegionOwner(const FieldTriggerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!host->resume_region_owner || !Lufia2DecompFieldRegionEntry(*pc))
        return false;
    const FieldRegionOwnerFlow flow = host->resume_region_owner(cpu, pc, steps, cap, write_epoch,
        dynamic_epoch, false, false, result);
    if (flow == FIELD_REGION_OWNER_FINISHED)
        return true;
    return flow == FIELD_REGION_OWNER_CONTINUE && *pc == 0x83b66eu && host->resume_region_script &&
        host->resume_region_script(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static DirectFieldCallFlow RunDirectFieldTriggerReturn(const FieldTriggerHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack,
    uint16_t return_word, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (cpu->PB != 0x83u || cpu->S != parent_stack - 1u)
        return DIRECT_FIELD_CALL_HANDOFF;
    if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldRegionHookOwned)) {
        if (!host->resume_graphics || *pc != 0x83823bu)
            return DIRECT_FIELD_CALL_HANDOFF;
        if (timing->run_instructions(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result, 0x83823bu, 0x838265u))
            return DIRECT_FIELD_CALL_FINISHED;
        if (*pc == 0x83823bu)
            return DIRECT_FIELD_CALL_HANDOFF;
    }
    if (RunFieldTriggerRegionOwner(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
        return DIRECT_FIELD_CALL_FINISHED;
    if (*pc != 0x83829eu || cpu->S != parent_stack - 1u ||
        !Lufia2RunFieldTriggerExitStep(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
        return DIRECT_FIELD_CALL_HANDOFF;
    if (*pc != 0x83829fu || cpu->S != parent_stack ||
        cpu->ram[parent_stack + 1u] != (uint8_t)return_word ||
        cpu->ram[parent_stack + 2u] != (uint8_t)(return_word >> 8) ||
        !Lufia2RunFieldTriggerExitStep(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
        return DIRECT_FIELD_CALL_HANDOFF;
    assert(*pc == 0x830000u + return_word + 1u && cpu->S == parent_stack + 2u);
    return DIRECT_FIELD_CALL_NEXT;
}

int Lufia2RunFieldContactOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (site == 0x8381d8u)
        return Lufia2DecompRunDirectCallWithWidths(
            registers, site, opcode, 0x8380cdu, false, true, true);
    if (site == 0x8381f6u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x83b8bfu, false);
    if (site == 0x83822au)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x83c0efu, false);
    if (site == 0x838233u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x80e722u, true);
    if (site == 0x838237u)
        return Lufia2DecompRunDirectCall(registers, site, opcode, 0x80cbaeu, true);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static DirectFieldCallFlow RunDirectPendingFieldTrigger(const FieldTriggerHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x83822au || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->D || cpu->_flag_D ||
        !cpu->m_flag || cpu->x_flag)
        return DIRECT_FIELD_CALL_HANDOFF;
    DirectFieldCallFlow flow = timing->run_call(cpu, pc, 0x83c0efu, 2u,
        steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunFieldContactOpcode);
    if (host->resume_player_probe && flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83c0efu && cpu->ram &&
        cpu->S == 0x1ffau && cpu->ram[0x1ffbu] == 0x2cu && cpu->ram[0x1ffcu] == 0x82u &&
        cpu->ram[0x1ffeu] == 0x8eu && cpu->ram[0x1fffu] == 0x80u) {
        host->resume_player_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
        if (*pc == 0x83822du && cpu->S == 0x1ffcu)
            flow = DIRECT_FIELD_CALL_NEXT;
    }
    if (flow != DIRECT_FIELD_CALL_NEXT)
        return flow == DIRECT_FIELD_CALL_DECLINED ? DIRECT_FIELD_CALL_HANDOFF : flow;

    static const uint8_t load_index[] = {0xa2u, 0xa0u};
    for (unsigned index = 0u; index < sizeof load_index / sizeof load_index[0]; ++index) {
        const uint32_t site = 0x83822du + 3u * index;
        if (*pc != site || cpu->x_flag ||
            !timing->boundary_ready(cpu, site, 3u, *steps, step_cap))
            return DIRECT_FIELD_CALL_HANDOFF;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, load_index[index], 3u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0u) || Lufia2CodeByteDiffers(cart, offset + 2u, 0u))
            return DIRECT_FIELD_CALL_HANDOFF;
        RunFieldTriggerOpcode(cpu, &registers, pc, site, load_index[index], 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    }
    flow = timing->run_call(cpu, pc, 0x80e722u, 3u,
        steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunFieldContactOpcode);
    if (flow != DIRECT_FIELD_CALL_NEXT)
        return flow == DIRECT_FIELD_CALL_DECLINED ? DIRECT_FIELD_CALL_HANDOFF : flow;
    flow = timing->run_call(cpu, pc, 0x80cbaeu, 3u,
        steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunFieldContactOpcode);
    return flow == DIRECT_FIELD_CALL_DECLINED ? DIRECT_FIELD_CALL_HANDOFF : flow;
}

DirectFieldCallFlow Lufia2RunFieldContactTail(const FieldTriggerHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack,
    uint16_t return_word, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc == 0x8381f6u) {
        const DirectFieldCallFlow contact = timing->run_call(cpu, pc, 0x83b8bfu, 2u,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunFieldContactOpcode);
        if (contact != DIRECT_FIELD_CALL_NEXT)
            return contact;
        if (cpu->S != parent_stack - 2u || cpu->ram[cpu->S + 1u] != 0x83u ||
            !timing->boundary_ready(cpu, *pc, 1u, *steps, step_cap))
            return DIRECT_FIELD_CALL_HANDOFF;
        Interp816 registers = timing->make_registers(cpu, *pc);
        unsigned rom_offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0xabu, 1u, &rom_offset))
            return DIRECT_FIELD_CALL_HANDOFF;
        RunFieldTriggerOpcode(cpu, &registers, pc, *pc, 0xabu, 4u,
            steps, write_epoch, dynamic_epoch, Lufia2RunFieldContactOpcode);
    }
    if (*pc == 0x8381fau) {
        const bool prepared = timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned);
        if (!prepared && host->resume_graphics && timing->run_instructions(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result, 0x8381fau, 0x83822au))
            return DIRECT_FIELD_CALL_FINISHED;

    }
    if (*pc == 0x83822au) {
        const DirectFieldCallFlow pending = RunDirectPendingFieldTrigger(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
        if (pending != DIRECT_FIELD_CALL_NEXT) {
            if (!host->resume_event_timer || pending != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x80cbaeu || cpu->PB != 0x80u ||
                cpu->S != parent_stack - 4u ||
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x83823au)
                return pending;
            if (host->resume_event_timer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return DIRECT_FIELD_CALL_FINISHED;
            if (*pc != 0x83823bu || cpu->S != parent_stack - 1u)
                return DIRECT_FIELD_CALL_HANDOFF;

        }
    }
    if (host->resume_return && *pc == 0x83823bu)
        return RunDirectFieldTriggerReturn(host, cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, parent_stack, return_word, result);
    return DIRECT_FIELD_CALL_HANDOFF;
}

bool Lufia2RunFieldContactSelection(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x8381cfu || cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->ram ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned))
        return true;

    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } checks[] = {
        {0x8381cfu, 0x09a7u, 0xadu, 3u, 4u},
        {0x8381d2u, 0x0001u, 0x89u, 2u, 2u},
        {0x8381d4u, 0x0024u, 0xf0u, 2u, 2u},
        {0x8381d6u, 0x0010u, 0xe2u, 2u, 3u},
    };
    for (unsigned index = 0u; index < sizeof checks / sizeof checks[0]; ++index) {
        const uint32_t site = checks[index].site;
        if (*pc != site)
            break;
        const uint8_t opcode = checks[index].opcode;
        const unsigned length = checks[index].length;
        if (!timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte) {
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(checks[index].operand >> (8u * (byte - 1u)))))
                return false;
        }
        const unsigned cycles = checks[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        RunFieldTriggerOpcode(cpu, &registers, pc, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    }
    return *pc == 0x8381d8u || *pc == 0x8381fau;
}

DirectFieldCallFlow Lufia2RunFieldTriggerFront(const FieldTriggerHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t return_word, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t parent_stack = cpu->S;
    if (!cpu->ram || cpu->PB != 0x83u || parent_stack < 0x1f20u || parent_stack > 0x1ffdu ||
        cpu->ram[parent_stack + 1u] != (uint8_t)return_word ||
        cpu->ram[parent_stack + 2u] != (uint8_t)(return_word >> 8) ||
        !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned) || *pc != 0x8381cbu)
        return DIRECT_FIELD_CALL_HANDOFF;

    const DirectFieldCallFlow timers = timing->run_call(cpu, pc, 0x80cbaeu, 3u,
        steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (timers != DIRECT_FIELD_CALL_NEXT) {
        if (!host->resume_event_timer || timers != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x80cbaeu ||
            cpu->PB != 0x80u || cpu->S != parent_stack - 4u ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x8381ceu)
            return timers;
        if (host->resume_event_timer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return DIRECT_FIELD_CALL_FINISHED;
        if (cpu->S != parent_stack - 1u)
            return DIRECT_FIELD_CALL_HANDOFF;

    }

    if (!Lufia2RunFieldContactSelection(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch)) {
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return DIRECT_FIELD_CALL_FINISHED;
        return DIRECT_FIELD_CALL_HANDOFF;
    }
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return DIRECT_FIELD_CALL_FINISHED;

    if (*pc == 0x8381d8u) {
        const DirectFieldCallFlow idle = timing->run_call(cpu, pc, 0x8380cdu, 2u,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2RunFieldContactOpcode);
        if (idle != DIRECT_FIELD_CALL_NEXT) {
            if (!host->resume_idle || idle != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x8380cdu ||
                return_word != 0x81b5u || cpu->S != parent_stack - 3u)
                return idle;
            if (host->resume_idle(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
                return DIRECT_FIELD_CALL_FINISHED;

        } else if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompFieldTriggerFrontHookOwned)) {
            return DIRECT_FIELD_CALL_HANDOFF;
        }
    }
    return Lufia2RunFieldContactTail(host, cpu, pc, steps, step_cap, write_epoch,
        dynamic_epoch, parent_stack, return_word, result);
}

bool Lufia2ResumeFieldRegionTrigger(const FieldTriggerHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x83823bu || !cpu->ram || cpu->S > 0x1ffcu ||
        cpu->ram[cpu->S + 2u] != 0x8eu || cpu->ram[cpu->S + 3u] != 0x80u ||
        timing->owner_crossed(cpu->S + 3u))
        return false;
    const DirectFieldCallFlow flow = RunDirectFieldTriggerReturn(host, cpu, pc, steps,
        step_cap, write_epoch, dynamic_epoch, cpu->S + 1u, 0x808eu, result);
    if (flow == DIRECT_FIELD_CALL_FINISHED ||
        timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    const uint32_t region_entry = 0x83823bu;
    if (flow != DIRECT_FIELD_CALL_HANDOFF || *pc != region_entry ||
        cpu->PB != 0x83u || cpu->DB != 0x83u)
        return false;
    static const struct {
        uint32_t operand;
        uint16_t address;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } region[] = {
        {0x005b5u, 0x823bu, 0xadu, 3u, 4u},
        {0x00010u, 0x823eu, 0x89u, 2u, 2u},
        {0x0005cu, 0x8240u, 0xf0u, 2u, 2u},
        {0x00622u, 0x8242u, 0xadu, 3u, 4u},
        {0x00080u, 0x8245u, 0x89u, 2u, 2u},
        {0x00055u, 0x8247u, 0xd0u, 2u, 2u},
        {0x7fd0a1u, 0x8249u, 0xafu, 4u, 5u},
        {0x00008u, 0x824du, 0x89u, 2u, 2u},
        {0x0004du, 0x824fu, 0xd0u, 2u, 2u},
        {0x00010u, 0x8251u, 0xa9u, 2u, 2u},
        {0x005b5u, 0x8253u, 0x1cu, 3u, 6u},
        {0x006bau, 0x8256u, 0xadu, 3u, 4u},
        {0x0008fu, 0x8259u, 0x85u, 2u, 3u},
        {0x006e2u, 0x825bu, 0xadu, 3u, 4u},
        {0x00091u, 0x825eu, 0x85u, 2u, 3u},
        {0x00000u, 0x8260u, 0x8bu, 1u, 3u},
        {0x0007eu, 0x8261u, 0xa9u, 2u, 2u},
        {0x00000u, 0x8263u, 0x48u, 1u, 3u},
        {0x00000u, 0x8264u, 0xabu, 1u, 4u},
    };
    for (unsigned index = 0u; index < sizeof region / sizeof region[0]; ++index) {
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        const uint32_t site = 0x830000u | region[index].address;
        if (*pc != site)
            break;
        const uint8_t opcode = region[index].opcode;
        const unsigned length = region[index].length;
        if (!cpu->m_flag || (region[index].address >= 0x8251u && cpu->D) ||
            !timing->boundary_ready(cpu, site, length, *steps, step_cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte) {
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(region[index].operand >> (8u * (byte - 1u)))))
                return false;
        }
        const bool taken = (opcode == 0xf0u && cpu->_flag_Z) ||
            (opcode == 0xd0u && !cpu->_flag_Z);
        RunFieldTriggerOpcode(cpu, &registers, pc, site, opcode, region[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    }
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (RunFieldTriggerRegionOwner(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
        return true;
    for (unsigned child = 0u; host->resume_region_children && child < 2u; ++child) {
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        const uint32_t call = *pc;
        if (call != 0x838265u && call != 0x838268u)
            break;
        if (cpu->PB != 0x83u || cpu->DB != 0x7eu || !cpu->m_flag || cpu->x_flag ||
            cpu->D || cpu->_flag_D || !cpu->ram || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
            cpu->ram[cpu->S + 1u] != 0x83u)
            break;
        const uint32_t target = call == 0x838265u ? 0x83b66eu : 0x83b747u;
        const DirectFieldCallFlow child_flow = timing->run_call(cpu, pc, target, 2u,
            steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (child_flow == DIRECT_FIELD_CALL_FINISHED)
            return true;
        if (child_flow != DIRECT_FIELD_CALL_NEXT)
            break;
    }
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    const uint32_t status = 0x83829eu;
    const uint16_t saved_stack = cpu->S;
    if (*pc != status || cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->ram ||
        saved_stack > 0x1ffcu || cpu->ram[saved_stack + 2u] != 0x8eu ||
        cpu->ram[saved_stack + 3u] != 0x80u || timing->owner_crossed(saved_stack + 3u))
        return false;
    if (!Lufia2RunFieldTriggerExitStep(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    const uint32_t return_site = 0x83829fu;
    if (*pc != return_site || cpu->S != saved_stack + 1u ||
        !Lufia2RunFieldTriggerExitStep(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch))
        return false;
    return timing->finish_wait(cpu, *pc, *steps, step_cap, result);
}
#endif
