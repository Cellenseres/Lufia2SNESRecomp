#include "scheduler_admission.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "common_cpu_infra.h"
#include "frame_return_host.h"
#include "native_span_clock.h"
#include "owner_runner_host.h"
#include "snes/snes.h"

#include <stdlib.h>

static bool SchedulerUsesActiveCpu(const CpuState *cpu) {
    return cpu == &g_cpu && g_snes && cpu->ram && g_snes->ram == cpu->ram;
}

static bool SchedulerAtRoot(void) {
    const NativeOwnerRunnerHost *owner = &lufia2_owner_runner_host;
    return *owner->bridge_depth == 1 && *lufia2_field_admission_host.scheduler_depth == 1 && !*owner->bounce_owner;
}

static bool SchedulerQuiet(void) {
    return !lufia2_field_admission_host.trace_enabled() && !*lufia2_field_admission_host.pc_trace;
}

bool Lufia2SchedulerWaitHasHook(uint32_t pc, FieldBoundaryHookOwned owns) {
    const FrameReturnHook *registered = FindFrameReturnHook(pc);
    return registered && owns(pc, registered->hook);
}

bool Lufia2SchedulerObserversActive(void) {
    return g_interp_bridge_pc_hook || lufia2_frame_return_host.observers_active();
}

bool Lufia2SchedulerObserved(void) {
    return Lufia2SchedulerObserversActive() || !SchedulerQuiet();
}

bool Lufia2SchedulerInterruptsIdle(void) {
    return !g_snes->inNmi && !g_snes->inIrq && !g_snes->hIrqEnabled && !g_snes->vIrqEnabled;
}

bool Lufia2MenuWaitSchedulerReady(CpuState *cpu) {
    return SchedulerUsesActiveCpu(cpu) && cpu->PB == 0x86u && !cpu->emulation &&
        Lufia2SchedulerInterruptsIdle() && SchedulerAtRoot() && !*lufia2_owner_runner_host.unwind_active &&
        *lufia2_native_span_timing.deadline && SchedulerQuiet() && !Lufia2SchedulerObserversActive();
}

bool Lufia2MenuInputSchedulerReady(CpuState *cpu) {
    return SchedulerUsesActiveCpu(cpu) && cpu->PB == 0x82u && cpu->m_flag == 1u && !cpu->x_flag &&
        !cpu->emulation && SchedulerAtRoot() && !*lufia2_owner_runner_host.unwind_active &&
        *lufia2_native_span_timing.deadline && SchedulerQuiet() && !Lufia2SchedulerObserversActive();
}

bool Lufia2FieldFrameReturnReady(CpuState *cpu) {
    return SchedulerUsesActiveCpu(cpu) && cpu->PB == 0x83u && SchedulerAtRoot() &&
        cpu->S <= 0x1ffdu && !lufia2_owner_runner_host.owner_crossed(cpu->S + 2u);
}

bool Lufia2WorldFrameOwnerAvailable(void) {
    return SchedulerAtRoot() && !*lufia2_owner_runner_host.unwind_active && !*lufia2_frame_return_host.bus_timing_active;
}

bool Lufia2WorldSchedulerWaitReady(void) {
    return Lufia2WorldFrameOwnerAvailable() && !Lufia2SchedulerObserved();
}

bool Lufia2BattleInputSchedulerReady(CpuState *cpu, uint32_t pc) {
    const FieldBoundaryHookOwned owns = lufia2_field_admission_host.battle_input_owned;
    return SchedulerUsesActiveCpu(cpu) && cpu->PB == 0x85u && !cpu->D && cpu->m_flag == 1u &&
        !cpu->x_flag && !cpu->emulation && cpu->S >= 0x1f03u && cpu->S <= 0x1ffcu &&
        Lufia2SchedulerInterruptsIdle() && SchedulerAtRoot() && !*lufia2_owner_runner_host.unwind_active &&
        *lufia2_native_span_timing.deadline && SchedulerQuiet() && !lufia2_frame_return_host.observers_active() &&
        owns && Lufia2SchedulerWaitHasHook(pc, owns);
}

bool Lufia2FrameCounterSchedulerReady(CpuState *cpu, uint32_t poll) {
    return SchedulerUsesActiveCpu(cpu) && cpu->PB == poll >> 16 && !cpu->emulation && Lufia2SchedulerInterruptsIdle() &&
        SchedulerAtRoot() && !*lufia2_owner_runner_host.unwind_active && !*lufia2_field_admission_host.redirect_valid &&
        *lufia2_native_span_timing.deadline && SchedulerQuiet();
}

bool Lufia2NameEntryCounterReady(CpuState *cpu) {
    return Lufia2FrameCounterSchedulerReady(cpu, 0x8293c8u) && !Lufia2SchedulerObserversActive();
}

bool Lufia2MapReloadDecompressionReady(void) {
    const DirectFieldAdmissionHost *admission = &lufia2_field_admission_host;
    return g_snes && *lufia2_owner_runner_host.bridge_depth == 1 && *admission->scheduler_depth == 1 &&
        SchedulerQuiet() && !Lufia2SchedulerObserversActive() && !getenv("SNESRECOMP_INTERP_DTRACE") &&
        !getenv("SNESRECOMP_WLOG_STATE") && !getenv("SNESRECOMP_NO_POLLGATE");
}
#endif
