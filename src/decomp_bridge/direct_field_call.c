#include "direct_field_call.h"

#include "frame_paired_calls.h"
#include "frame_return_host.h"
#include "owner_runner_host.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "common_cpu_infra.h"
#include "field_resume.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_clock.h"
#include "native_span_host.h"
#include "native_span_bus.h"

#include <assert.h>
#include <stdlib.h>

static bool TimedFieldCallHasContinuation(uint32_t site, uint32_t target) {
    switch (site) {
    case 0x80efafu:
        return target == 0x80f2f3u;
    case 0x80f058u:
    case 0x80f24bu:
        return target == 0x808e9du;
    case 0x80f2e5u:
        return target == 0x80f338u;
    case 0x818bc7u:
    case 0x81ac67u:
        return target == 0x85ec81u;
    case 0x81a6d5u:
        return target == 0x85dd63u;
    case 0x81b62fu:
        return target == 0x81b705u;
    case 0x828b1cu:
        return target == 0x828b4bu;
    case 0x828b36u:
        return target == 0x829313u;
    case 0x828b39u:
        return target == 0x82c627u;
    case 0x828b3cu:
    case 0x829392u:
    case 0x8297f4u:
    case 0x868b27u:
    case 0x868b3du:
        return target == 0x868b55u;
    case 0x868ed5u:
        return target == 0x808e9du;
    case 0x829327u:
        return target == 0x808878u;
    case 0x829a66u:
        return target == 0x868f1bu;
    case 0x829a6au:
        return target == 0x868f45u;
    case 0x829a6eu:
        return target == 0x868f6fu;
    case 0x829a72u:
        return target == 0x8690c0u;
    case 0x829a76u:
        return target == 0x8690e6u;
    case 0x829a7au:
        return target == 0x8690f9u;
    case 0x829a7eu:
        return target == 0x86911fu;
    case 0x829a8cu:
        return target == 0x828069u;
    case 0x83863eu:
        return target == 0x8eba81u;
    case 0x838642u:
        return target == 0x83ab61u;
    case 0x838645u:
        return target == 0x80ef8eu;
    case 0x83afddu:
        return target == 0x83aeb5u;
    case 0x858a74u:
        return target == 0x858c27u;
    case 0x858a7du:
        return target == 0x858d2eu;
    case 0x858ba4u:
    case 0x858c18u:
        return target == 0x81bd47u;
    case 0x858db0u:
        return target == 0x81be54u;
    default:
        return false;
    }
}

DirectFieldCallFlow Lufia2RunDirectFieldCall(const DirectFieldCallHost *host, CpuState *cpu, uint32_t *pc,
    uint32_t target, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t)) {
    const uint32_t site = *pc;
    const uint8_t opcode = frame_size == 2u ? 0x20u : 0x22u;
    const unsigned length = frame_size + 1u;
    const uint32_t return_pc = site + length;
    if (!DirectFieldBoundaryReady(cpu, site, length, *steps, step_cap) ||
        host->target_excluded(target) || !cpu_dispatch_has_entry(cpu, target) ||
        cpu_dispatch_inline_arg_bytes(target))
        return DIRECT_FIELD_CALL_DECLINED;

    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &rom_offset);
    if (!cart || cart->rom[rom_offset + 1u] != (uint8_t)target ||
        cart->rom[rom_offset + 2u] != (uint8_t)(target >> 8) ||
        (frame_size == 3u && cart->rom[rom_offset + 3u] != (uint8_t)(target >> 16)))
        return DIRECT_FIELD_CALL_DECLINED;

    Interp816 called = registers;
    called.sp -= frame_size;
    called.k = (uint8_t)(target >> 16);
    called.pc = (uint16_t)target;
    const bool timed = Lufia2DecompNeedsTimedCall(site, target, &called);
    if (timed && !TimedFieldCallHasContinuation(site, target))
        return DIRECT_FIELD_CALL_DECLINED;

    RunDirectFieldBoundary(cpu, &registers, site, opcode, frame_size == 2u ? 6u : 8u,
        steps, write_epoch, dynamic_epoch, run_boundary);
    assert(registers.k == called.k && registers.pc == called.pc && registers.sp == called.sp);
    if (timed) {
        *pc = target;
        ++*steps;
        return DIRECT_FIELD_CALL_HANDOFF;
    }

    return host->dispatch(cpu, pc, target, return_pc, frame_size, steps, step_cap,
        write_epoch, dynamic_epoch, result);
}

bool Lufia2RunDirectFieldReturn(const DirectFieldReturnHost *host, CpuState *cpu, uint32_t *pc, long *steps, int *result) {
    const uint32_t site = 0x839012u;
    const uint32_t target = 0x838007u;
    if (!host->ready(cpu, site, target))
        return false;

    Interp816 registers = {0};
    host->sync_registers(cpu, &registers);
    registers.mem = cpu;
    registers.sp += 2u;
    registers.pc = (uint16_t)(1u + (cpu->ram[0x1ffeu] | (cpu->ram[0x1fffu] << 8)));
    if (Lufia2FieldResumeReturn(&registers, site) != target ||
        Lufia2DecompNeedsTimedCall(site, target, &registers))
        return false;
    registers.sp = cpu->S;
    registers.pc = (uint16_t)site;
    registers.read = lufia2_native_span_bus.read;
    registers.write = lufia2_native_span_bus.write;
    registers.read_word = host->read_word;
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x60u, 1u, &rom_offset))
        return false;

    host->run_return(cpu, &registers, site, target);
    *pc = target;
    ++*steps;
    if (cpu->master_cycles >= *lufia2_native_span_timing.deadline)
        return false;

    return host->dispatch(cpu, pc, target, result);
}

static RecompReturn DispatchPairedFieldTarget(CpuState *cpu, uint32_t target, uint32_t return_pc,
    uint8_t frame_size, long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const FrameReturnHost *frame = &lufia2_frame_return_host;
    const FramePairedCallHost *paired = &lufia2_paired_call_host;
    const NativeOwnerRunnerHost *owner = &lufia2_owner_runner_host;
    if (*frame->apu_pending_master >= frame->apu_flush_threshold())
        frame->flush_apu(cpu);

    const int auto_quiescent = *paired->auto_quiescent;
    const FramePairedCallContext previous = *paired->context;
    const uint32_t previous_return = *paired->return_pc;
    const bool tracked = steps && FramePairedCallTracks(target);
    OwnerBounceScope saved = EnterOwnerBounce();
    ++*owner->bounce_count;
    if (tracked) {
        *paired->auto_quiescent = 1;
        *paired->context = (FramePairedCallContext){cpu, target & 0x7fffffu,
            FramePairedCallBlocked(target, false, true, false, step_cap - *steps),
            steps, write_epoch, dynamic_epoch};
        *paired->return_pc = return_pc;
    }
    *owner->next_deadline = 0;
    const RecompReturn returned = cpu_dispatch_pc_paired(cpu, target, frame_size);
    if (tracked) {
        *paired->context = previous;
        *paired->return_pc = previous_return;
        *paired->auto_quiescent = auto_quiescent;
    }
    /* The paired dispatch releases its bridge owner on return. */
    saved.owner = 0;
    LeaveOwnerBounce(saved);
    return returned;
}

static DirectFieldCallFlow ResolvePairedFieldReturn(CpuState *cpu, uint32_t *pc, int *result, RecompReturn returned) {
    const NativeOwnerRunnerHost *owner = &lufia2_owner_runner_host;
    if (returned == RECOMP_RETURN_NORMAL)
        return DIRECT_FIELD_CALL_NEXT;
    if (*owner->unwind_active) {
        *result = 1;
        if (*owner->unwind_owner != *owner->bridge_depth)
            return DIRECT_FIELD_CALL_FINISHED;
        *pc = *owner->unwind_pc;
        *owner->unwind_active = 0;
        *owner->unwind_owner = 0;
        if (!*owner->unwind_deadline)
            return DIRECT_FIELD_CALL_HANDOFF;
        *owner->unwind_deadline = 0;
        *owner->resume_pc = *pc;
    } else {
        if (returned == RECOMP_RETURN_SKIP_1 && !owner->owner_crossed(cpu->S))
            return DIRECT_FIELD_CALL_NEXT;
        *result = 0;
    }
    owner->flush_apu(cpu);
    return DIRECT_FIELD_CALL_FINISHED;
}

DirectFieldCallFlow Lufia2DispatchPairedFieldCall(CpuState *cpu, uint32_t *pc, uint32_t target,
    uint32_t return_pc, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const RecompReturn returned = DispatchPairedFieldTarget(cpu, target, return_pc, frame_size,
        steps, step_cap, write_epoch, dynamic_epoch);
    ++*steps;
    const DirectFieldCallFlow flow = ResolvePairedFieldReturn(cpu, pc, result, returned);
    if (flow == DIRECT_FIELD_CALL_NEXT)
        *pc = return_pc;
    return flow;
}

bool Lufia2DispatchPairedFieldReturn(CpuState *cpu, uint32_t *pc, uint32_t target, int *result) {
    const RecompReturn returned = DispatchPairedFieldTarget(cpu, target, 0u, 0u, NULL, 0, NULL, NULL);
    return ResolvePairedFieldReturn(cpu, pc, result, returned) == DIRECT_FIELD_CALL_FINISHED;
}

bool Lufia2DirectFieldReturnReady(CpuState *cpu, uint32_t site, uint32_t target) {
    const DirectFieldAdmissionHost *admission = &lufia2_field_admission_host;
    const NativeOwnerRunnerHost *owner = &lufia2_owner_runner_host;
    const FrameReturnHost *frame = &lufia2_frame_return_host;
    const uint64_t deadline = *lufia2_native_span_timing.deadline;
    static int traced = -1;
    if (traced < 0)
        traced = getenv("SNESRECOMP_INTERP_PCTRACE") || getenv("SNESRECOMP_INTERP_DTRACE") ||
            getenv("SNESRECOMP_WLOG_STATE") || getenv("SNESRECOMP_CYC_WATCH") ||
            getenv("SNESRECOMP_IBRWATCH");
    return !(traced || admission->trace_enabled() || *owner->bounce_hook ||
        cpu != &g_cpu || !cpu->ram || !g_snes || g_snes->ram != cpu->ram ||
        g_snes->inNmi || g_snes->inIrq || cpu->PB != 0x83u || cpu->S != 0x1ffdu ||
        *owner->bridge_depth != 1 || *admission->scheduler_depth != 1 || *owner->bounce_owner ||
        *owner->unwind_active || *admission->redirect_valid || *frame->bus_timing_active ||
        !deadline || cpu->master_cycles >= deadline ||
        admission->step_cap() < 2 || !admission->yield_bounce_enabled() ||
        !Lufia2DecompFrameRangeQuiet(site, site + 1u) ||
        admission->target_excluded(target) || !cpu_dispatch_has_entry(cpu, target) ||
        cpu_dispatch_inline_arg_bytes(target) || FramePairedCallTracks(target));
}

bool Lufia2DirectFieldBoundaryReadyWithHook(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap, FieldBoundaryHookOwned owns_hook) {
    const DirectFieldAdmissionHost *admission = &lufia2_field_admission_host;
    const NativeOwnerRunnerHost *owner = &lufia2_owner_runner_host;
    const FrameReturnHost *frame = &lufia2_frame_return_host;
    if (steps >= step_cap || cpu->master_cycles >= *lufia2_native_span_timing.deadline ||
        g_snes->inNmi || g_snes->inIrq || g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        cpu->emulation || cpu->S < 0x1f03u || cpu->S > 0x1fffu ||
        *owner->bounce_hook || *frame->bus_timing_active ||
        *admission->redirect_valid || *owner->unwind_active || lufia2_paired_call_host.context->cpu)
        return false;
    const FieldBoundaryHookOwned registered = admission->owner_for_site ? admission->owner_for_site(site) : NULL;
    return Lufia2DecompFrameRangeAllows(site, site + length, registered ? registered : owns_hook);
}

bool DirectFieldBoundaryReady(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap) {
    return Lufia2DirectFieldBoundaryReadyWithHook(cpu, site, length, steps, step_cap, NULL);
}

bool FinishDirectWait(CpuState *cpu, uint32_t pc, long steps, long step_cap, int *result) {
    const uint64_t deadline = *lufia2_native_span_timing.deadline;
    if (steps >= step_cap || !deadline || cpu->master_cycles < deadline)
        return false;

    const NativeOwnerRunnerHost *owner = &lufia2_owner_runner_host;
    *owner->resume_pc = pc;
    cpu_mirrors_to_p(cpu);
    owner->flush_apu(cpu);
    *result = 1;
    return true;
}
#endif
