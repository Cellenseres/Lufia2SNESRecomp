#include "field_contact_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"
#include "native_span_bus.h"
#include <string.h>

static int RunDirectFieldIdleReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, false, true, true);
}

static bool RunDirectFieldContactBranch(const DirectContinuationRuntime *timing,
    CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x008381dbu;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        !timing->boundary_ready(cpu, entry, 2u, *steps, cap))
        return false;
    static const uint8_t signature[] = {0xc2u, 0x10u, 0xd0u, 0x1bu};
    Interp816 registers = timing->make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    timing->run_boundary(cpu, &registers, entry, signature[0], 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t branch = 0x008381ddu;
    if (*pc != branch || !timing->boundary_ready(cpu, branch, 2u, *steps, cap))
        return false;
    registers = timing->make_registers(cpu, branch);
    timing->run_boundary(cpu, &registers, branch, signature[2], 2u + !cpu->_flag_Z,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static bool RunDirectFieldPendingBranch(const DirectContinuationRuntime *timing,
    CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x008381fau;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {
        0xadu, 0x22u, 0x06u, 0x89u, 0x40u, 0xf0u, 0x3au,
        0x89u, 0x80u, 0xd0u, 0x36u,
    };
    static const struct { uint8_t offset, length, cycles; } instructions[] = {
        {0u, 3u, 4u}, {3u, 2u, 2u}, {5u, 2u, 2u}, {7u, 2u, 2u}, {9u, 2u, 2u}
    };
    Interp816 registers = timing->make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;
    for (unsigned index = 0u; index < sizeof instructions / sizeof instructions[0]; ++index) {
        const unsigned position = instructions[index].offset;
        const uint32_t site = entry + position;
        if (*pc != site || !timing->boundary_ready(cpu, site, instructions[index].length, *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        registers = timing->make_registers(cpu, site);
        const bool taken = (opcode == 0xf0u && cpu->_flag_Z) || (opcode == 0xd0u && !cpu->_flag_Z);
        timing->run_boundary(cpu, &registers, site, opcode, instructions[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool FieldContactCallerMatches(const CpuState *cpu) {
    return cpu->ram && cpu->S == 0x1ffcu &&
        cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->x_flag &&
        !cpu->D && !cpu->_flag_D && cpu->ram[0x1ffeu] == 0x8eu &&
        cpu->ram[0x1fffu] == 0x80u;
}

bool Lufia2ResumeFieldContact(const FieldContactRuntime *runtime, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = runtime->timing;
    if (*pc == 0x8381dbu) {
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                runtime->owns_trigger_hook) &&
            RunDirectFieldContactBranch(timing, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    } else if (*pc != 0x8381dfu) {
        return false;
    }
    if (*pc == 0x8381dfu && FieldContactCallerMatches(cpu)) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x8381dfu, 0x8381f6u))
            return true;
        if (*pc == 0x8381f6u && cpu->S == 0x1ffbu && cpu->DB == 0x7eu) {
            const DirectFieldCallFlow contact = runtime->contact_tail(cpu, pc, steps,
                cap, write_epoch, dynamic_epoch, 0x1ffdu, 0x808eu, result);
            if (contact == DIRECT_FIELD_CALL_FINISHED ||
                timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
                cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D)
                return runtime->frame_tail(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
        }
    }
    const uint32_t pending_event = 0x008381fau;
    if (*pc == pending_event && !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            runtime->owns_trigger_hook) &&
        RunDirectFieldPendingBranch(timing, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x838205u && FieldContactCallerMatches(cpu)) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x838205u, 0x83822au))
            return true;
        if (*pc == 0x83822au || *pc == 0x83823bu) {
            const DirectFieldCallFlow contact = runtime->contact_tail(cpu, pc, steps,
                cap, write_epoch, dynamic_epoch, 0x1ffdu, 0x808eu, result);
            if (contact == DIRECT_FIELD_CALL_FINISHED ||
                timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
                cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D)
                return runtime->frame_tail(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
        }
    }
    if (runtime->region_tail && (*pc == 0x838265u || *pc == 0x838268u) &&
        runtime->region_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    const uint32_t region = 0x0083823bu;
    if (runtime->region_trigger && *pc == region && cpu->ram && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        cpu->S >= 0x1f1fu && cpu->S <= 0x1ffcu &&
        cpu->ram[cpu->S + 2u] == 0x8eu && cpu->ram[cpu->S + 3u] == 0x80u) {
        if (runtime->region_trigger(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
            cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D)
            return runtime->frame_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2RunFieldIdleBody(const FieldContactRuntime *runtime, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = runtime->timing;
    const uint32_t entry = 0x008380cdu;
    const uint32_t stop = 0x00838102u;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->emulation ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f20u || cpu->S > 0x1ffdu || cpu->ram[cpu->S + 1u] != 0xdau ||
        cpu->ram[cpu->S + 2u] != 0x81u)
        return false;

    static const uint8_t signature[] = {
        0xadu, 0xa8u, 0x09u, 0x89u, 0x08u, 0xd0u, 0x2eu,
        0xadu, 0x22u, 0x06u, 0x89u, 0x88u, 0xd0u, 0x27u,
        0xadu, 0xb7u, 0x05u, 0x89u, 0x07u, 0xd0u, 0x20u,
        0xadu, 0xb5u, 0x05u, 0x89u, 0xa2u, 0xd0u, 0x19u,
        0xadu, 0xaau, 0x17u, 0xd0u, 0x14u,
        0xadu, 0x9bu, 0x09u, 0x89u, 0x80u, 0xd0u, 0x0du,
        0xa2u, 0u, 0xbfu, 0x57u, 0xd0u, 0x7fu, 0x30u, 0x05u,
        0xe8u, 0xe0u, 0x08u, 0xd0u, 0xf5u,
    };
    static const uint8_t lengths[sizeof signature] = {
        [0x00] = 3u, [0x03] = 2u, [0x05] = 2u,
        [0x07] = 3u, [0x0a] = 2u, [0x0c] = 2u,
        [0x0e] = 3u, [0x11] = 2u, [0x13] = 2u,
        [0x15] = 3u, [0x18] = 2u, [0x1a] = 2u,
        [0x1c] = 3u, [0x1f] = 2u, [0x21] = 3u,
        [0x24] = 2u, [0x26] = 2u, [0x28] = 2u,
        [0x2a] = 4u, [0x2e] = 2u, [0x30] = 1u,
        [0x31] = 2u, [0x33] = 2u,
    };
    Interp816 registers = timing->make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || memcmp(cart->rom + offset, signature, sizeof signature))
        return false;

    for (unsigned index = 0u; index < 58u && *pc != stop; ++index) {
        const uint32_t site = *pc;
        if (site < entry || site >= stop)
            return false;
        const unsigned position = site - entry;
        const unsigned length = lengths[position];
        if (!length || !timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        const bool taken = (opcode == 0xd0u && !cpu->_flag_Z) || (opcode == 0x30u && cpu->_flag_N);
        const unsigned cycles = opcode == 0xadu ? 4u : opcode == 0xbfu ? 5u : 2u + taken;
        registers = timing->make_registers(cpu, site);
        timing->run_boundary(cpu, &registers, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != stop || timing->owner_crossed(cpu->S + 2u) ||
        !timing->boundary_ready(cpu, stop, 1u, *steps, cap))
        return false;
    registers = timing->make_registers(cpu, stop);
    if (!Lufia2DecompPlainRomOpcode(&registers, stop, 0x60u, 1u, &offset))
        return false;
    timing->run_boundary(cpu, &registers, stop, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectFieldIdleReturn);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return runtime->contact_tail && Lufia2ResumeFieldContact(runtime, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
}
static bool FieldFrameTailReady(const CpuState *cpu, uint32_t pc) {
    return pc == 0x83808fu && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D;
}

bool Lufia2RunFieldContactRoutes(const FieldContactRoutes *routes, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const FieldContactRuntime *contact = routes->contact;
    const DirectContinuationRuntime *timing = contact->timing;
    if (*pc == 0x80cbccu)
        return routes->event_timer_slot(cpu, pc, steps, timing->step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x80cbaeu && cpu->PB == 0x80u && cpu->ram &&
        cpu->S >= 0x1f03u && cpu->S <= 0x1ffcu) {
        const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
        if (caller != 0x8381ceu && caller != 0x0083823au)
            return false;
        const long step_cap = timing->step_cap();
        if (routes->resume_event_timer(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if (FieldFrameTailReady(cpu, *pc))
            return contact->frame_tail(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
        if (routes->region_tail && (*pc == 0x838265u || *pc == 0x838268u || *pc == 0x83827du) &&
            routes->region_tail(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
            return true;
        if (routes->owns_region_hook && *pc == 0x83826bu &&
            timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, routes->owns_region_hook))
            return routes->run_region_script(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    }
    if (*pc == 0x8381cfu) {
        const long cap = timing->step_cap();
        routes->select_contact(cpu, pc, steps, cap, write_epoch, dynamic_epoch);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == 0x8381fau && cpu->ram && cpu->S == 0x1ffcu &&
            cpu->PB == 0x83u && cpu->DB == 0x83u && cpu->m_flag && !cpu->x_flag &&
            !cpu->D && !cpu->_flag_D && cpu->ram[0x1ffeu] == 0x8eu &&
            cpu->ram[0x1fffu] == 0x80u) {
            const DirectFieldCallFlow tail = contact->contact_tail(cpu, pc, steps,
                cap, write_epoch, dynamic_epoch, 0x1ffdu, 0x808eu, result);
            if (tail == DIRECT_FIELD_CALL_FINISHED ||
                timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (FieldFrameTailReady(cpu, *pc))
                return contact->frame_tail(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
        }
    }
    if (*pc == 0x8381dfu &&
        Lufia2ResumeFieldContact(contact, cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x8381d8u && cpu->PB == 0x83u && cpu->DB == 0x83u &&
        cpu->ram && cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        cpu->S >= 0x1f1fu && cpu->S <= 0x1ffcu &&
        cpu->ram[cpu->S + 2u] == 0x8eu && cpu->ram[cpu->S + 3u] == 0x80u) {
        const long cap = timing->step_cap();
        const DirectFieldCallFlow idle = timing->run_call(cpu, pc, 0x8380cdu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, routes->contact_opcode);
        if (idle == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (idle == DIRECT_FIELD_CALL_HANDOFF &&
            Lufia2RunFieldIdleBody(contact, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (idle == DIRECT_FIELD_CALL_NEXT &&
            Lufia2ResumeFieldContact(contact, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        return FieldFrameTailReady(cpu, *pc) &&
            contact->frame_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    return false;
}

static FieldRegionRouteFlow FieldRegionResult(bool finished) {
    return finished ? FIELD_REGION_ROUTE_FINISHED : FIELD_REGION_ROUTE_INCOMPLETE;
}

FieldRegionRouteFlow Lufia2RunFieldRegionRoutes(const FieldRegionRoutes *routes, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const FieldContactRuntime *contact = routes->contact;
    const DirectContinuationRuntime *timing = contact->timing;
    if (routes->run_script_call) {
        if (*pc == 0x83b747u || *pc == 0x83b711u)
            return FieldRegionResult(routes->run_script_call(cpu, pc, steps, timing->step_cap(),
                write_epoch, dynamic_epoch, result));
        if (contact->region_tail && (*pc == 0x83827du || *pc == 0x838281u || *pc == 0x838285u ||
            *pc == 0x83828cu || *pc == 0x838295u || *pc == 0x83829bu || *pc == 0x83829eu))
            return FieldRegionResult(contact->region_tail(cpu, pc, steps, timing->step_cap(),
                write_epoch, dynamic_epoch, result));
        const uint32_t script_select = 0x83826bu;
        if (*pc == script_select &&
            routes->run_region_hook(cpu, pc, steps, write_epoch, dynamic_epoch, routes->owns_region_hook))
            return FieldRegionResult(routes->run_script_call(cpu, pc, steps, timing->step_cap(),
                write_epoch, dynamic_epoch, result));

        const uint32_t region_call = *pc;
        if ((region_call == 0x838265u || region_call == 0x838268u) &&
            cpu->PB == 0x83u && cpu->DB == 0x7eu && cpu->m_flag && !cpu->x_flag &&
            !cpu->D && !cpu->_flag_D && cpu->ram && cpu->S >= 0x1f20u &&
            cpu->S <= 0x1ffcu && cpu->ram[cpu->S + 1u] == 0x83u) {
            const long cap = timing->step_cap();
            const uint32_t target = region_call == 0x838265u ? 0x83b66eu : 0x83b747u;
            const DirectFieldCallFlow flow = timing->run_call(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, routes->run_region_boundary);
            if (flow == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return FIELD_REGION_ROUTE_FINISHED;
            if (flow == DIRECT_FIELD_CALL_NEXT && *pc == script_select)
                routes->run_region_hook(cpu, pc, steps, write_epoch, dynamic_epoch, routes->owns_region_hook);
            return FieldRegionResult(routes->run_script_call(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result));
        }
    }

    if (*pc != 0x8380cdu && *pc != 0x83808fu && !(contact->region_trigger && *pc == 0x83823bu))
        return FIELD_REGION_ROUTE_CONTINUE;

    const long cap = timing->step_cap();
    if (*pc == 0x8380cdu && Lufia2RunFieldIdleBody(contact, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return FIELD_REGION_ROUTE_FINISHED;
    if (contact->contact_tail && *pc == 0x8381f6u && cpu->ram && cpu->S == 0x1ffbu &&
        cpu->PB == 0x83u && cpu->DB == 0x7eu && cpu->m_flag && !cpu->x_flag &&
        !cpu->D && !cpu->_flag_D && cpu->ram[0x1ffcu] == 0x83u &&
        cpu->ram[0x1ffeu] == 0x8eu && cpu->ram[0x1fffu] == 0x80u) {
        const long contact_cap = timing->step_cap();
        const DirectFieldCallFlow tail = contact->contact_tail(cpu, pc, steps,
            contact_cap, write_epoch, dynamic_epoch, 0x1ffdu, 0x808eu, result);
        if (tail == DIRECT_FIELD_CALL_FINISHED ||
            timing->finish_wait(cpu, *pc, *steps, contact_cap, result))
            return FIELD_REGION_ROUTE_FINISHED;
        if (contact->region_tail && (*pc == 0x838265u || *pc == 0x838268u || *pc == 0x83826bu ||
            *pc == 0x83827du || *pc == 0x838285u || *pc == 0x83829eu) &&
            contact->region_tail(cpu, pc, steps, contact_cap, write_epoch, dynamic_epoch, result))
            return FIELD_REGION_ROUTE_FINISHED;
    }
    if (contact->region_trigger && *pc == 0x83823bu &&
        contact->region_trigger(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return FIELD_REGION_ROUTE_FINISHED;
    return FieldRegionResult(FieldFrameTailReady(cpu, *pc) &&
        routes->frame_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result));
}
#endif
