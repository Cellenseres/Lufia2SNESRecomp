#include "field_map_recovery.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "actor_slot_traversal.h"
#include "direct_rom_tail.h"
#include "field_fade_continuation.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "field_trigger_continuation.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_wait.h"

#include <string.h>

static int RunDirectRecoveryFieldService(Interp816 *registers, uint32_t site, uint8_t opcode) {
    const bool near_call = site == 0x008381a8u;
    const uint32_t target = near_call ? 0x0083e03eu :
        site == 0x008381abu ? 0x008ebd77u : 0x0083a21au;
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, target, !near_call, true, true);
}

static int RunDirectRecoveryTriggerCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x008381c6u, false, true, true);
}

static bool ResumeItemNoticeTrigger(const FieldMapRecoveryHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x8381c6u || !Lufia2ItemNoticeRecoveryFrame(cpu, 0x1feau) ||
        cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1febu] != 0xb5u || cpu->ram[0x1fecu] != 0x81u)
        return false;
    static const DirectRomStep trigger_prefix[] = {
        {0x8381c6u, 0u, 0x08u, 1u, 3u},
        {0x8381c7u, 0x20u, 0xe2u, 2u, 3u},
        {0x8381c9u, 0x10u, 0xc2u, 2u, 3u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            trigger_prefix, sizeof trigger_prefix / sizeof *trigger_prefix))
        return true;
    while (*pc >= 0x8381cbu && *pc < 0x83829eu) {
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x8381c6u, 0x83829eu))
            return true;
        if (*pc == 0x8381cbu) {
            const DirectFieldCallFlow timer = timing->run_call(cpu, pc, 0x80cbaeu, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (timer == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (timer == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu && host->resume_event_timer &&
                host->resume_event_timer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x8381cfu)
                return false;
            cpu->PB = 0x83u;
            continue;
        }
        if (*pc == 0x83826bu && timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompFieldRegionHookOwned))
            continue;
        if (*pc == 0x83827du) {
            static const DirectRomStep restore_bank = {0x83827du, 0u, 0xabu, 1u, 4u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &restore_bank, 1u))
                return true;
            if (*pc != 0x83827eu)
                return false;
        }
        if (*pc == 0x838265u || *pc == 0x838268u || *pc == 0x83827eu || *pc == 0x838281u) {
            const uint32_t target = *pc == 0x838265u ? 0x83b66eu : *pc == 0x838268u ? 0x83b747u :
                *pc == 0x83827eu ? 0x83c0efu : 0x83fb71u;
            const uint8_t frame_size = *pc == 0x838281u ? 3u : 2u;
            const DirectFieldCallFlow region = timing->run_call(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
            if (region == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (region == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83827du && cpu->S == 0x1fe8u)
                continue;
            if (region == DIRECT_FIELD_CALL_HANDOFF && target == 0x83c0efu && *pc == target && host->resume_probe) {
                host->resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
                if (*pc == 0x838281u && cpu->S == 0x1fe9u)
                    continue;
            }
            if (region == DIRECT_FIELD_CALL_HANDOFF && target == 0x83fb71u && *pc == target && host->resume_item_notice_cell) {
                if (host->resume_item_notice_cell(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838285u && cpu->S == 0x1fe9u)
                    continue;
            }
            if (region != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        if (*pc == 0x8381f6u) {
            const DirectFieldCallFlow contact = timing->run_call(cpu, pc, 0x83b8bfu, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2RunFieldContactOpcode);
            if (contact == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (contact != DIRECT_FIELD_CALL_NEXT || *pc != 0x8381f9u)
                return false;
            continue;
        }
        if (*pc != 0x8381d8u)
            break;
        const DirectFieldCallFlow idle = timing->run_call(cpu, pc, 0x8380cdu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2RunFieldContactOpcode);
        if (idle == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (idle == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x8380cdu && cpu->S == 0x1fe7u) {
            if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, 0x8380cdu, 0x838102u))
                return true;
        }
        if (*pc == 0x838102u && cpu->S == 0x1fe7u && !timing->owner_crossed(cpu->S + 2u)) {
            static const DirectRomStep idle_return = {0x838102u, 0u, 0x60u, 1u, 6u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &idle_return, 1u))
                return true;
        }
        if (*pc != 0x8381dbu || cpu->S != 0x1fe9u)
            return false;
    }
    if (*pc != 0x83829eu || cpu->S != 0x1fe9u ||
        !Lufia2RunFieldTriggerExitStep(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
        return false;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83829fu || cpu->S != 0x1feau || timing->owner_crossed(cpu->S + 2u) ||
        !Lufia2RunFieldTriggerExitStep(cpu, pc, steps, cap, write_epoch, dynamic_epoch))
        return false;
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

static int RunDirectRecoveryTailOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    if (opcode == 0x6bu)
        return Lufia2DecompRunReturn(registers, site, opcode, true, registers->mf, true);
    return Lufia2DecompRunNativeRomControl(registers, site, opcode);
}

static bool ResumeDirectRecoveryTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const bool item_notice = Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fecu);
    const uint8_t expected_bank = item_notice ? 0x7eu : 0x83u;
    if (*pc != 0x8381b6u || cpu->PB != 0x83u || cpu->DB != expected_bank ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f20u || stack > 0x1ffbu || timing->owner_crossed(stack + 4u))
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 2u);
    if (!item_notice && caller != 0x838512u && caller != 0x8385d0u &&
        (caller != 0x8ec2adu || stack != 0x1fecu))
        return false;

    const DirectFieldCallFlow effects = timing->run_call(cpu, pc, 0x83aeb5u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryTailOpcode);
    if (effects == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (item_notice && effects == DIRECT_FIELD_CALL_HANDOFF &&
        Lufia2ResumeItemNoticeColourEffects(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if ((!item_notice && effects != DIRECT_FIELD_CALL_NEXT) || *pc != 0x8381b9u || cpu->S != stack)
        return false;

    static const struct {
        uint32_t site, operand;
        uint8_t opcode, length, cycles;
    } tail[] = {
        {0x8381b9u, 0x17acu, 0xadu, 3u, 4u},
        {0x8381bcu, 0xffu, 0xc9u, 2u, 2u},
        {0x8381beu, 4u, 0xf0u, 2u, 2u},
        {0x8381c0u, 0x80953bu, 0x22u, 4u, 8u},
        {0x8381c4u, 0u, 0x28u, 1u, 4u},
        {0x8381c5u, 0u, 0x6bu, 1u, 6u},
    };
    for (unsigned index = 0u; index < sizeof tail / sizeof tail[0]; ++index) {
        const uint32_t site = tail[index].site;
        if (*pc > site)
            continue;
        const uint8_t opcode = tail[index].opcode;
        const unsigned length = tail[index].length;
        if (*pc != site || cpu->PB != 0x83u || cpu->DB != expected_bank ||
            (site < 0x8381c5u && !cpu->m_flag) ||
            cpu->S != stack + (site == 0x8381c5u) ||
            !timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        if (opcode == 0x22u) {
            const DirectFieldCallFlow sound = timing->run_call(cpu, pc, tail[index].operand, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryTailOpcode);
            if (sound == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            const bool notice_return = item_notice && *pc == 0x8381c4u && cpu->S == stack &&
                (sound == DIRECT_FIELD_CALL_NEXT || sound == DIRECT_FIELD_CALL_HANDOFF);
            if (notice_return && cpu->PB == 0x80u)
                cpu->PB = 0x83u;
            if (sound != DIRECT_FIELD_CALL_NEXT && !notice_return)
                return false;
            continue;
        }
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(tail[index].operand >> (8u * (byte - 1u)))))
                return false;
        const unsigned cycles = tail[index].cycles + (opcode == 0xf0u && registers.z);
        timing->run_boundary(cpu, &registers, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, RunDirectRecoveryTailOpcode);
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeMapRecoveryWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t expected_stack,
    uint32_t caller, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (!cpu->ram || cpu->PB != 0x83u || stack != expected_stack ||
        cpu->ram[stack + 1u] != 0x97u || cpu->ram[stack + 2u] != 0x81u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != caller)
        return false;
    while (*pc == 0x83900eu || *pc == 0x839010u) {
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeCounterWaitHookOwned))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static bool ResumeDirectMapRecoveryLoop(const FieldMapRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = *pc;
    if ((entry != 0x838513u && entry != 0x8385d1u) || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag != (entry == 0x8385d1u) ||
        cpu->D || cpu->_flag_D || cpu->S != 0x1ffdu)
        return false;

    static const uint8_t signature[] = {0xadu, 0x81u, 0x05u, 0xd0u, 0xf7u};
    unsigned offset;
    Interp816 registers = timing->make_registers(cpu, entry);
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature) ||
        !timing->boundary_ready(cpu, entry, 3u, *steps, cap))
        return false;
    timing->run_boundary(cpu, &registers, entry, signature[0], 4u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;

    const uint32_t branch = entry + 3u;
    if (*pc != branch || !timing->boundary_ready(cpu, branch, 2u, *steps, cap))
        return false;
    registers = timing->make_registers(cpu, branch);
    timing->run_boundary(cpu, &registers, branch, signature[3], 2u + !registers.z,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != entry - 4u)
        return false;
    const DirectFieldCallFlow recovery = timing->run_call(cpu, pc, 0x838192u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (recovery == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (host->resume_wait && recovery == DIRECT_FIELD_CALL_HANDOFF)
        return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            0x1ff7u, entry - 1u, result);
    return false;
}


bool Lufia2ResumeFieldReloadCaller(const FieldMapRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!cpu->ram || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->D || cpu->_flag_D ||
        cpu->S != 0x1ffdu || !cpu->m_flag || cpu->ram[0x1ffeu] != 0x33u || cpu->ram[0x1fffu] != 0x80u)
        return false;
    while (*pc >= 0x83859au && *pc <= 0x8385cdu) {
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                0x83859au, 0x8385ceu))
            return true;
        const uint32_t site = *pc;
        uint32_t target;
        uint8_t frame_size = 3u;
        switch (site) {
        case 0x8385afu:
            if (!host->owns_map_poll || !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    host->owns_map_poll))
                return false;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        case 0x83859au: target = 0x83c0efu; frame_size = 2u; break;
        case 0x8385a5u: target = 0x80e722u; break;
        case 0x8385a9u: target = 0x80cbaeu; break;
        case 0x8385cdu: target = 0x838192u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (child != DIRECT_FIELD_CALL_HANDOFF)
            return false;
        if (host->resume_probe && site == 0x83859au && *pc == 0x83c0efu) {
            host->resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
            if (*pc == 0x83859du)
                continue;
        }
        if (site == 0x8385a9u && host->timer_frame_matches(cpu, cpu->S + (*pc != 0x80cbaeu ? 2u : 0u))) {
            if (*pc == 0x80cbaeu) {
                if (host->resume_event_timer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
            } else if (*pc >= 0x80cbbdu && *pc <= 0x80cc25u &&
                host->run_event_timer_body(cpu, pc, steps, cap, write_epoch, dynamic_epoch, true, result)) {
                return true;
            }
            if (*pc == 0x8385adu)
                continue;
        }
        if (host->resume_wait && site == 0x8385cdu)
            return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                0x1ff7u, 0x8385d0u, result);
        return false;
    }
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}
bool Lufia2ResumeRecoveryActorSlotStart(const FieldMapRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t entry = 0x83bb93u;
    const bool item_notice = Lufia2ItemNoticeActorSlotFrame(cpu);
    if (*pc != entry || cpu->PB != 0x83u || (cpu->DB != 0x83u && !item_notice) ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x008381a7u)
        return false;
    bool prepared = timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_actor_slot);
    if (!prepared && item_notice) {
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, entry, 0x83bba1u))
            return true;
        prepared = *pc == 0x83bba1u;
    }
    if (prepared) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == 0x83bba1u) {
            const DirectFieldCallFlow flow = host->run_actor_slots(
                cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (flow == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t service = 0x008381a8u;
            if (flow != DIRECT_FIELD_CALL_NEXT || *pc != service || cpu->PB != 0x83u ||
                !cpu->m_flag || !cpu->x_flag)
                return false;
            const DirectFieldCallFlow next = timing->run_call(cpu, pc, 0x0083e03eu, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryFieldService);
            if (next == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t resource = 0x008381abu;
            if (next != DIRECT_FIELD_CALL_NEXT || *pc != resource || cpu->PB != 0x83u ||
                !cpu->m_flag || !cpu->x_flag)
                return false;
            const DirectFieldCallFlow loaded = timing->run_call(cpu, pc, 0x008ebd77u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryFieldService);
            if (loaded == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t field_actor = 0x008381afu;
            /* The paired resource call can leave its mirrored bank in PB. */
            if (loaded != DIRECT_FIELD_CALL_NEXT || *pc != field_actor ||
                (cpu->PB != 0x83u && cpu->PB != 0x8eu) || !cpu->m_flag || !cpu->x_flag)
                return false;
            const DirectFieldCallFlow updated = timing->run_call(cpu, pc, 0x0083a21au, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryFieldService);
            if (updated == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t trigger = 0x008381b3u;
            if (updated == DIRECT_FIELD_CALL_NEXT && *pc == trigger &&
                cpu->PB == 0x83u && (cpu->DB == 0x83u || item_notice) &&
                cpu->m_flag && cpu->x_flag && !cpu->D && !cpu->_flag_D) {
                const DirectFieldCallFlow checked = timing->run_call(cpu, pc, 0x008381c6u, 2u,
                    steps, cap, write_epoch, dynamic_epoch, result, RunDirectRecoveryTriggerCall);
                if (checked == DIRECT_FIELD_CALL_FINISHED)
                    return true;
                if (checked == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x8381c6u) {
                    if (item_notice && ResumeItemNoticeTrigger(host, cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result))
                        return true;
                    if (!item_notice && host->run_trigger_front && host->run_trigger_front(cpu, pc, steps,
                            cap, write_epoch, dynamic_epoch, 0x81b5u, result) == DIRECT_FIELD_CALL_FINISHED)
                        return true;
                }
            }
            if (ResumeDirectRecoveryTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (item_notice && *pc == 0x8eb7a9u && host->resume_item_notice &&
                host->resume_item_notice(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (ResumeDirectMapRecoveryLoop(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (Lufia2ResumeMapFadeComplete(host->fade, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (Lufia2ResumeMapLateFadeReturn(host->fade, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            return timing->finish_wait(cpu, *pc, *steps, cap, result);
        }
        return false;
    }
    static const struct {
        uint8_t offset;
        uint32_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } preparation[] = {
        {0u, 0x007fd0feu, 0xafu, 4u, 5u},
        {4u, 6u, 0xf0u, 2u, 2u},
        {6u, 1u, 0xa9u, 2u, 2u},
        {8u, 0x007fe216u, 0x8fu, 4u, 5u},
        {12u, 0xa7u, 0x64u, 2u, 3u},
    };
    for (unsigned index = 0u; index < sizeof preparation / sizeof preparation[0]; ++index) {
        const uint32_t site = entry + preparation[index].offset;
        if (*pc != site)
            continue;
        const unsigned length = preparation[index].length;
        if (!timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = preparation[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(preparation[index].operand >> (8u * (byte - 1u)))))
                return false;
        const unsigned clocks = preparation[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        timing->run_boundary(cpu, &registers, site, opcode, clocks,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeRewardRecovery(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8ec2aeu || !cpu->ram || cpu->S != 0x1ff0u ||
        cpu->PB != 0x8eu || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x8ec198u)
        return false;
    static const DirectRomStep counter[] = {
        {0x8ec2aeu, 0x42u, 0xa5u, 2u, 3u},
        {0x8ec2b0u, 0xc8u, 0xc9u, 2u, 2u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            counter, sizeof counter / sizeof counter[0]))
        return true;
    if (*pc != 0x8ec2b2u)
        return false;
    const DirectRomStep repeat = {0x8ec2b2u, 0xf6u, 0x90u, 2u, 2u + !cpu->_flag_C};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &repeat, 1u))
        return true;
    if (*pc != 0x8ec2aau)
        return false;
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const DirectFieldCallFlow recovery = timing->run_call(cpu, pc, 0x838192u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (recovery == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return recovery == DIRECT_FIELD_CALL_HANDOFF &&
        Lufia2ResumeMapRecoveryWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            0x1feau, 0x8ec2adu, result);
}
#endif
