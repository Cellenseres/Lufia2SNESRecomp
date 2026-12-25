#include "nmi_runtime_entry.h"
#include "code_fetch.h"

#include "direct_nmi_runtime.h"
#include "frame_return_host.h"
#include "frame_returns.h"
#include "nmi_owner.h"
#include "nmi_prologue_sequence.h"
#include "nmi_resume.h"
#include "owner_runner_host.h"

#include <stdlib.h>

#if defined(LUFIA2_HAVE_DIRECT_NMI_UPLOAD)
#include "frame_paired_calls.h"
#include "nmi_child_call.h"

#include <assert.h>

extern uint64_t g_interp_bridge_write_epoch;
extern unsigned long long g_interp_bridge_steps;
extern int snes_frame_counter;
#endif

#if defined(LUFIA2_HAVE_DIRECT_NMI_CALLBACKS)
#include "battle_effect_commands.h"
#include "nmi_callback_sequence.h"
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static bool RunNmiEntryHook(CpuState *cpu, uint32_t *pc, InterpPreOpcodeHook hook) {
    const int blocked = *lufia2_frame_return_host.interrupt_blocked;
    const unsigned budget = *lufia2_nmi_entry_host.poll_budget;
    *lufia2_frame_return_host.interrupt_blocked = 0;
    *lufia2_frame_return_host.auto_quiescent = 0;
    *lufia2_nmi_entry_host.batch_allowed = 0;
    *lufia2_nmi_entry_host.poll_budget = 0u;
    hook(cpu, *pc);
    *lufia2_frame_return_host.interrupt_blocked = blocked;
    *lufia2_nmi_entry_host.poll_budget = budget;
    if (!*lufia2_nmi_entry_host.redirect_valid)
        return false;
    *pc = *lufia2_nmi_entry_host.redirect_pc;
    *lufia2_nmi_entry_host.redirect_valid = 0;
    return true;
}

#endif

long Lufia2DecompRunDirectNmiEntry(CpuState *cpu, uint32_t *pc) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    return 0;
#else
    static int trace_pc = -1;
    if (trace_pc < 0)
        trace_pc = getenv("SNESRECOMP_INTERP_PCTRACE") != NULL;
    if (cpu != lufia2_nmi_entry_host.cpu || !cpu->ram || !g_snes || !g_snes->inNmi ||
        g_snes->inIrq || cpu->emulation || g_snes->ram != cpu->ram ||
        *lufia2_owner_runner_host.bridge_depth != 1 || *lufia2_owner_runner_host.bounce_owner ||
        *lufia2_nmi_entry_host.bus_timing_active || *lufia2_nmi_entry_host.redirect_valid ||
        trace_pc || lufia2_nmi_entry_host.instruction_trace() || lufia2_nmi_entry_host.step_cap() < 3 ||
        !Lufia2DecompFrameRangeAllows(*pc, 0x808649u, Lufia2DecompNmiResumeHookOwned))
        return 0;

    return Lufia2RunDirectNmiPrologue(cpu, pc, RunNmiEntryHook);
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_NMI_UPLOAD)
#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static long NmiEntryStepCap(void) {
    return lufia2_nmi_entry_host.step_cap();
}

static void BeginNmiBusTiming(CpuState *cpu) {
    *lufia2_nmi_entry_host.bus_master = 0u;
    *lufia2_nmi_entry_host.bus_cycles = 0u;
    *lufia2_nmi_entry_host.bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
}

static uint8_t BeginDirectNmiOpcode(CpuState *cpu, uint32_t site) {
    /* Match the untimed fetch before the timed opcode accesses. */
    const uint8_t opcode = Lufia2FetchOpcode(cpu, site);
    lufia2_nmi_entry_host.record_opcode(site, snes_frame_counter, cpu->S, opcode);
    BeginNmiBusTiming(cpu);
    return opcode;
}

static void FinishDirectNmiOpcode(CpuState *cpu, Interp816 *registers, unsigned cycles) {
    *lufia2_nmi_entry_host.bus_timing_active = 0;
    const unsigned internal = cycles > *lufia2_nmi_entry_host.bus_cycles ? cycles - *lufia2_nmi_entry_host.bus_cycles : 0u;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, *lufia2_nmi_entry_host.bus_master + (uint64_t)internal * 6u);
    lufia2_owner_runner_host.write_registers(registers, cpu);
}

static Interp816 MakeDirectNmiRegisters(CpuState *cpu, uint32_t site, bool writes) {
    Interp816 registers = {0};
    lufia2_owner_runner_host.read_registers(cpu, &registers);
    registers.pc = (uint16_t)site;
    registers.mem = cpu;
    registers.read = lufia2_nmi_entry_host.read;
    if (writes)
        registers.write = lufia2_nmi_entry_host.write;
    return registers;
}

static void RunDirectNmiStackOpcode(CpuState *cpu, Interp816 *registers, uint32_t site);

const DirectNmiRuntime lufia2_direct_nmi_runtime = {
    .make_registers = MakeDirectNmiRegisters,
    .step_cap = NmiEntryStepCap,
    .begin_opcode = BeginDirectNmiOpcode,
    .finish_opcode = FinishDirectNmiOpcode,
    .run_stack_opcode = RunDirectNmiStackOpcode,
};

static void RunDirectNmiStackOpcode(CpuState *cpu, Interp816 *registers, uint32_t site) {
    const uint8_t opcode = BeginDirectNmiOpcode(cpu, site);
    const unsigned cycles = Lufia2DecompNmiRunCallBoundary(registers, site, opcode, 1, 0, 0);
    assert(cycles == (opcode == 0x22u ? 8u : opcode == 0x40u ? 7u : 6u));
    FinishDirectNmiOpcode(cpu, registers, cycles);
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static int DispatchNmiPairedChild(CpuState *cpu, uint32_t *pc, long *steps,
    uint32_t target, uint32_t return_pc, uint8_t frame_size, bool tracked) {
    const NativeOwnerRunnerHost *owner = &lufia2_owner_runner_host;
    const OwnerBounceScope saved = CaptureOwnerBounce();
    const int auto_quiescent = *lufia2_frame_return_host.auto_quiescent;
    const FramePairedCallContext previous = *lufia2_paired_call_host.context;
    const uint32_t previous_return = *lufia2_paired_call_host.return_pc;
    uint64_t write_epoch = g_interp_bridge_write_epoch;
    uint64_t dynamic_epoch = *lufia2_frame_return_host.dynamic_progress_epoch;
    if (*lufia2_frame_return_host.apu_pending_master >= lufia2_frame_return_host.apu_flush_threshold())
        lufia2_frame_return_host.flush_apu(cpu);
    ActivateOwnerBounce();
    ++*owner->bounce_count;
    if (tracked) {
        *lufia2_frame_return_host.auto_quiescent = 0;
        *lufia2_paired_call_host.context = (FramePairedCallContext){cpu, target & 0x7fffffu, false,
            steps, &write_epoch, &dynamic_epoch};
        *lufia2_paired_call_host.return_pc = UINT32_MAX;
    }
    *owner->next_deadline = 0;
    const RecompReturn returned = cpu_dispatch_pc_paired(cpu, target, frame_size);
    if (tracked) {
        *lufia2_paired_call_host.context = previous;
        *lufia2_paired_call_host.return_pc = previous_return;
        *lufia2_frame_return_host.auto_quiescent = auto_quiescent;
    }
    LeaveOwnerBounce(saved);
    *pc = return_pc;
    ++*steps;
    if (returned == RECOMP_RETURN_NORMAL)
        return 0;
    if (*lufia2_owner_runner_host.unwind_active) {
        if (*owner->unwind_owner != *lufia2_owner_runner_host.bridge_depth)
            return 1;
        *pc = *owner->unwind_pc;
        *lufia2_owner_runner_host.unwind_active = 0;
        *owner->unwind_owner = 0;
        if (!*owner->unwind_deadline)
            return 0;
        *owner->unwind_deadline = 0;
        *owner->resume_pc = *pc;
    } else if (returned == RECOMP_RETURN_SKIP_1 && !owner->owner_crossed(cpu->S)) {
        return 0;
    }
    lufia2_frame_return_host.flush_apu(cpu);
    return 1;
}

static bool NmiCallSchedulerClear(void) {
    return !*lufia2_owner_runner_host.bounce_hook && !*lufia2_nmi_entry_host.scheduler_depth && !*lufia2_owner_runner_host.unwind_active;
}

static void RecordNmiCallGap(CpuState *cpu, uint32_t site, uint32_t target) {
    lufia2_nmi_entry_host.record_call_gap(cpu, site, target);
}

static int NmiChildTargetExcluded(uint32_t target) {
    return lufia2_nmi_entry_host.target_excluded(target);
}

const NmiChildCallHost lufia2_nmi_child_call_host = {
    .scheduler_clear = NmiCallSchedulerClear,
    .target_excluded = NmiChildTargetExcluded,
    .record_gap = RecordNmiCallGap,
    .dispatch_child = DispatchNmiPairedChild,
#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
    .use_child_boundaries = true,
#endif
};
#endif

#if defined(LUFIA2_HAVE_DIRECT_NMI_CALLBACKS) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
static InterpPreOpcodeHook NativeNmiTimedHook(uint32_t pc) {
    const FrameReturnHook *registered = FindFrameReturnHook(pc);
    if (!registered)
        return NULL;
    const InterpPreOpcodeHook hook = registered->hook;
    if (Lufia2DecompNmiResumeHookOwned(pc, hook) || Lufia2DecompNmiTimedHookEnd(pc, hook) ||
        Lufia2DecompNmiBattleHookOwned(pc, hook))
        return hook;
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_PAIRS) && \
    defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK) && defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
    if (Lufia2DecompNmiScrollPairHookOwned(pc, hook))
        return hook;
#endif
    return NULL;
}

bool Lufia2BridgeRunDirectNmiOwnedHook(CpuState *cpu, uint32_t *pc, long *steps) {
    const InterpPreOpcodeHook hook = NativeNmiTimedHook(*pc);
    if (!hook)
        return false;
    const int blocked = *lufia2_frame_return_host.interrupt_blocked;
    const int interrupt_owner = *lufia2_nmi_entry_host.interrupt_owner;
    *lufia2_frame_return_host.interrupt_blocked = 0;
    *lufia2_nmi_entry_host.interrupt_owner = lufia2_nmi_entry_host.hook_has_owner(
        *pc, 1, 0, lufia2_nmi_entry_host.step_cap() - *steps);
    const bool advanced = *lufia2_nmi_entry_host.interrupt_owner && RunNmiEntryHook(cpu, pc, hook);
    *lufia2_nmi_entry_host.interrupt_owner = interrupt_owner;
    *lufia2_frame_return_host.interrupt_blocked = blocked;
    if (advanced) {
        Lufia2DecompFrameReturnContinue(steps, 0, NULL, NULL);
        ++*steps;
    }
    return advanced;
}
#endif

#if defined(LUFIA2_HAVE_DIRECT_NMI_CALLBACKS)
bool Lufia2DecompDirectNmiContinuationAvailable(void) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    return false;
#else
    static int observed = -1;
    if (observed < 0)
        observed = getenv("SNESRECOMP_INTERP_PCTRACE") || getenv("SNESRECOMP_INTERP_DTRACE") ||
            getenv("SNESRECOMP_WLOG_STATE") || getenv("SNESRECOMP_CYC_WATCH") ||
            getenv("SNESRECOMP_IBRWATCH");
    return !observed && !lufia2_nmi_entry_host.instruction_trace() && !g_interp_bridge_pc_hook &&
        !lufia2_frame_return_host.observers_active() && !*lufia2_nmi_entry_host.scheduler_depth &&
        *lufia2_owner_runner_host.bridge_depth == 1 && !*lufia2_owner_runner_host.bounce_owner &&
        !*lufia2_nmi_entry_host.redirect_valid && !*lufia2_nmi_entry_host.bus_timing_active;
#endif
}

#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
bool Lufia2BridgeRunDirectNmiBattleMessage(CpuState *cpu, uint32_t *pc, long *steps) {
    const uint32_t site = *pc;
    const uint16_t stack = cpu->S;
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x85u || stack < 0x1f02u || stack >= 0x1ffcu ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled || *lufia2_nmi_entry_host.deadline ||
        lufia2_nmi_entry_host.step_cap() - *steps < 11 || cpu->ram[stack + 1u] != 0x3bu || cpu->ram[stack + 2u] != 0x8fu)
        return false;

    Interp816 registers = {0};
    lufia2_owner_runner_host.read_registers(cpu, &registers);
    registers.pc = (uint16_t)site;
    registers.mem = cpu;
    registers.read = lufia2_nmi_entry_host.read;
    registers.write = lufia2_nmi_entry_host.write;
    registers.read_word = lufia2_nmi_entry_host.read_word;
    registers.write_word = lufia2_nmi_entry_host.write_word;

    const uint64_t instruction_start = g_interp_bridge_steps;
    const uint64_t previous_coprocessor_clock = cpu->coprocessor_master_cycles;
    const int frame = snes_frame_counter;
    const uint8_t opcode = Lufia2BattleMessageTickOpcode(site);
    BeginNmiBusTiming(cpu);
    long tail_steps;
    const int cycles = Lufia2DecompRunBattleMessageTick(&registers, cpu, site, opcode,
        *lufia2_frame_return_host.dynamic_progress_epoch, g_interp_bridge_write_epoch, &tail_steps, true);
    *lufia2_nmi_entry_host.bus_timing_active = 0;
    if (!cycles) {
        cpu->coprocessor_master_cycles = previous_coprocessor_clock;
        return false;
    }

    lufia2_nmi_entry_host.record_opcode(site, frame, stack, opcode);
    lufia2_owner_runner_host.write_registers(&registers, cpu);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    *steps += (long)(g_interp_bridge_steps - instruction_start);
    return true;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
bool Lufia2DecompResumeDirectNmiDisplay(Interp816 *registers, CpuState *cpu, long *steps) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)registers;
    (void)cpu;
    (void)steps;
    return false;
#else
    uint32_t display_pc = 0x808664u;
    long display_steps = *steps + 1;
    lufia2_owner_runner_host.write_registers(registers, cpu);
    if (Lufia2DecompRunDirectNmiCallbacks(cpu, &display_pc, &display_steps))
        return true;
    if (display_pc != 0x808664u) {
        lufia2_owner_runner_host.read_registers(cpu, registers);
        registers->pc = (uint16_t)display_pc;
        *steps = display_steps - 1;
    }
    return false;
#endif
}
#endif

#endif
#endif
