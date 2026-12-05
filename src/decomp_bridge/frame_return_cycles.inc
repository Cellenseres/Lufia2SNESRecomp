#include "decomp_bridge/frame_returns.h"
#include <assert.h>
#include <stddef.h>
#include "decomp_bridge/certified_frame_clock.h"
#include "decomp_bridge/runtime_timing.h"

static bool FrameReturnObserversActive(void) {
    return Lufia2NativeObserversActive();
}

const FrameReturnHost lufia2_frame_return_host = {
    .hooks = s_pre_opcode_hooks,
    .hook_count = &s_pre_opcode_hook_count,
    .page_heads = s_pre_opcode_hook_heads,
    .next_slot = s_pre_opcode_hook_next,
    .batch_allowed = &s_frame_return_batch_allowed,
    .bus_timing_active = &s_interp_bus_timing_active,
    .poll_opcode_budget = &s_frame_return_poll_opcode_budget,
    .continuous_read_epoch = &s_interp_continuous_read_epoch,
    .dynamic_progress_epoch = &s_interp_dynamic_progress_epoch,
    .observers_active = FrameReturnObserversActive,
};

bool Lufia2DecompFrameReturnCpuReady(void) {
    return !s_frame_return_interrupt_blocked;
}

void Lufia2DecompFrameReturnWriteByte(CpuState *cpu, uint32_t address, uint8_t value,
                                      bool *progress) {
    const uint64_t before = g_interp_bridge_write_epoch;
    bridge_bus_write(cpu, address, value);
    *progress = before != g_interp_bridge_write_epoch;
}

uint8_t Lufia2DecompFrameReturnReadByte(CpuState *cpu, uint32_t address,
                                        bool *progress) {
    const uint64_t before = s_interp_dynamic_progress_epoch;
    const uint8_t value = bridge_bus_read(cpu, address);
    *progress = before != s_interp_dynamic_progress_epoch;
    return value;
}

uint8_t Lufia2DecompNmiReadJoypadBusy(CpuState *cpu, bool *progress) {
    assert(Lufia2DecompFramePairedCallReady(cpu, 0x808703u));
    const int previous = g_interp_apu_driving;
    g_interp_apu_driving = 1;
    const uint8_t value = Lufia2DecompFrameReturnReadByte(cpu, 0x804212u, progress);
    g_interp_apu_driving = previous;
    return value;
}

uint16_t Lufia2DecompFrameReturnReadWord(CpuState *cpu, uint32_t low, uint32_t high,
                                         bool *progress) {
    const uint64_t before = s_interp_dynamic_progress_epoch;
    uint16_t value;
    if (!bridge_bus_read_word(cpu, low, high, &value)) {
        value = bridge_bus_read(cpu, low);
        value |= (uint16_t)bridge_bus_read(cpu, high) << 8;
    }
    *progress = before != s_interp_dynamic_progress_epoch;
    return value;
}

void Lufia2DecompFrameReturnWriteWord(CpuState *cpu, uint32_t low, uint32_t high,
                                      uint16_t value, bool *progress) {
    const uint64_t before = g_interp_bridge_write_epoch;
    if (!bridge_bus_write_word(cpu, low, high, value, false)) {
        bridge_bus_write(cpu, low, (uint8_t)value);
        bridge_bus_write(cpu, high, (uint8_t)(value >> 8));
    }
    *progress = before != g_interp_bridge_write_epoch;
}

void Lufia2DecompFrameReturnAccountOpcode(CpuState *cpu, unsigned cycles,
                                          uint64_t master, bool progress) {
    Lufia2DecompNmiAccountCycles(cpu, cycles, master);
    if (progress && s_frame_return_auto_quiescent)
        bridge_apu_flush(cpu);
}

bool Lufia2FrameClockBatchAllowed(bool require_quiescence) {
    return s_frame_return_batch_allowed && (!require_quiescence || s_frame_return_auto_quiescent) &&
        !s_interp_bus_timing_active && !Lufia2NativeObserversActive();
}

bool Lufia2FrameClockApuBudgetFits(unsigned budget) {
    return s_apu_pending_master <= UINT64_MAX - budget;
}

bool Lufia2FrameClockCanJoinApu(uint64_t first) {
    if (Lufia2RuntimePlainCartUsesApuFlushEdges()) {
        const uint64_t threshold = bridge_bounce_flush_thresh();
        if (s_apu_pending_master >= threshold || first >= threshold - s_apu_pending_master)
            return false;
    }
    return true;
}

void Lufia2FrameClockAccountApu(CpuState *cpu, uint64_t master, bool progress) {
    /* Same APU accounting as NmiAccountCycles for a certified no-SA1 cart.
     * In particular, relative floating credit is still updated at every
     * original progress flush, never merged across WRAM writes. */
    if (Lufia2RuntimePlainCartUsesApuFlushEdges()) {
        s_apu_pending_master += master;
        if (s_apu_pending_master >= bridge_bounce_flush_thresh())
            bridge_apu_flush(cpu);
    }
    if (progress && s_frame_return_auto_quiescent)
        bridge_apu_flush(cpu);
}

void Lufia2DecompFramePairedAccountSpan(const CpuState *cpu, uint32_t entry,
    unsigned count, unsigned progress_mask) {
    assert(Lufia2DecompFramePairedCallReady(cpu, entry) && count && count <= 32u);
    assert(s_frame_paired_call.steps && s_frame_paired_call.write_epoch &&
        s_frame_paired_call.dynamic_epoch);
    /* Preserve the owning interpreter's checkpoint before a child can yield. */
    *s_frame_paired_call.steps += (long)count;
    if (s_frame_return_auto_quiescent) {
        for (unsigned opcode = 0u; opcode < count && progress_mask;
             ++opcode, progress_mask >>= 1u)
            if (progress_mask & 1u)
                *s_frame_paired_call.steps = (long)(count - opcode - 1u);
        *s_frame_paired_call.write_epoch = g_interp_bridge_write_epoch;
        *s_frame_paired_call.dynamic_epoch = s_interp_dynamic_progress_epoch;
    }
}

int Lufia2DecompFramePairedFieldChild(CpuState *cpu, uint32_t target,
    uint32_t site, uint8_t frame_size, uint32_t *return_pc) {
    _Static_assert(LUFIA2_FIELD_TICK_OPCODES + LUFIA2_FIELD_EFFECT_OPCODES +
        LUFIA2_FIELD_TIMER_MAX_OPCODES + 1u <= LUFIA2_FIELD_CALL_OPCODE_BUDGET,
        "review composed field opcode budget");
    _Static_assert(LUFIA2_FIELD_TRIGGER_OWN_OPCODES + LUFIA2_EVENT_SLOT_OPCODE_BUDGET +
        LUFIA2_FIELD_IDLE_OPCODE_BUDGET + 1u <= LUFIA2_FIELD_TRIGGER_OPCODE_BUDGET,
        "review composed field trigger budget");
    const bool effects = site == 0x809c72u && target == 0x848000u && frame_size == 3u;
    const bool timer = site == 0x809c76u && target == 0x80c21au && frame_size == 2u;
    const bool event_timer = site == 0x8381cbu && target == 0x80cbaeu && frame_size == 3u;
    const bool idle = site == 0x8381d8u && target == 0x8380cdu && frame_size == 2u;
    const bool trigger = event_timer || idle;
    const uint32_t parent = trigger ? 0x8381c6u : 0x809c72u;
    const uint32_t caller_return = trigger ? 0x83808fu : 0x838077u;
    if ((!effects && !timer && !trigger) ||
        !Lufia2DecompFramePairedCallReady(cpu, parent) ||
        s_frame_paired_return_pc != caller_return)
        return (int)cpu_dispatch_call_pc_pushed(cpu, target, site, frame_size, return_pc);
    const FramePairedCallContext previous = s_frame_paired_call;
    const uint32_t previous_return = s_frame_paired_return_pc;
    const int previous_auto = s_frame_return_auto_quiescent;
    /* Each certified parent reserves its complete bounded call tree. */
    const unsigned preceding_opcodes = event_timer ? 4u : idle
        ? 9u + LUFIA2_EVENT_SLOT_OPCODE_BUDGET
        : effects ? 1u : LUFIA2_FIELD_EFFECT_OPCODES + 2u;
    const unsigned parent_budget = trigger
        ? LUFIA2_FIELD_TRIGGER_OPCODE_BUDGET : LUFIA2_FIELD_CALL_OPCODE_BUDGET;
    s_frame_paired_call.entry = target & 0x7fffffu;
    s_frame_paired_call.blocked = FramePairedCallBlocked(target, false,
        previous_auto, g_interp_bridge_pc_hook || Lufia2NativeObserversActive(),
        (long)(parent_budget - preceding_opcodes));
    s_frame_paired_return_pc = site + (uint32_t)frame_size + 1u;
    const RecompReturn result = cpu_dispatch_call_pc_pushed(
        cpu, target, site, frame_size, return_pc);
    s_frame_paired_call = previous;
    s_frame_paired_return_pc = previous_return;
    s_frame_return_auto_quiescent = previous_auto;
    return (int)result;
}

#include "native_frame_poll_idle.h"

static const uint8_t *FramePollRecordedValue(uint32_t address, uint8_t expected) {
    const BridgeDynamicValue *known =
        &s_bridge_dynamic_values[(address ^ (address >> 8) ^ (address >> 16)) & 63u];
    return known->valid && known->address == address && known->value == expected
        ? &known->value : NULL;
}

const FramePollIdleRuntime lufia2_frame_poll_idle_runtime = {
    .opcode_budget = &s_frame_return_poll_opcode_budget,
    .continuous_read_epoch = &s_interp_continuous_read_epoch,
    .apu_pending_master = &s_apu_pending_master,
    .apu_flush_threshold = bridge_bounce_flush_thresh,
    .recorded_value = FramePollRecordedValue,
};


#if defined(LUFIA2_HAVE_NATIVE_WAIT_RUNTIME)
#include "native_wait.h"
#include "native_wait_runtime.h"

static bool NativeWaitAdmissionBlocked(void) {
    return s_interp_bus_timing_active || !s_lle_master_deadline || Lufia2NativeObserversActive();
}

static bool NativeWaitTraceEnabled(void) {
    return s_interp_pctrace || itrace_enabled();
}

static void BeginNativeWaitOpcode(CpuState *cpu, NativeWaitBusTiming *bus) {
    *bus = (NativeWaitBusTiming){s_interp_bus_master, s_interp_bus_cycles};
    s_interp_bus_master = 0u;
    s_interp_bus_cycles = 0u;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
}

static void FinishNativeWaitOpcode(CpuState *cpu, const NativeWaitBusTiming *bus, unsigned cycles) {
    s_interp_bus_timing_active = 0;
    const unsigned internal = cycles > s_interp_bus_cycles ? cycles - s_interp_bus_cycles : 0u;
    const uint64_t master = s_interp_bus_master + (uint64_t)internal * 6u;
    s_interp_bus_master = bus->master_cycles;
    s_interp_bus_cycles = bus->bus_cycles;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, master);
}

static bool NativeWaitHookWindowReady(void) {
    return s_interp_bridge_depth == 1 && s_interp_bounce_owner_depth == 0 &&
        s_frame_return_auto_quiescent && !s_frame_return_interrupt_blocked;
}

static bool NativeWaitResumeReady(void) {
    return s_interp_bridge_depth == 0;
}

static void NativeWaitYieldQuiescent(void) {
    s_lle_quiescent_yield = 1;
}

static void NativeWaitResumeStopped(CpuState *cpu, uint32_t next) {
    s_lle_resume_pc24 = next;
    bridge_apu_flush(cpu);
}

const NativeWaitRuntime lufia2_native_wait_runtime = {
    .dynamic_progress_epoch = &s_interp_dynamic_progress_epoch,
    .admission_blocked = NativeWaitAdmissionBlocked,
    .trace_enabled = NativeWaitTraceEnabled,
    .step_cap = interp_step_cap,
    .begin_opcode = BeginNativeWaitOpcode,
    .finish_opcode = FinishNativeWaitOpcode,
    .hook_window_ready = NativeWaitHookWindowReady,
    .resume_ready = NativeWaitResumeReady,
    .yield_quiescent = NativeWaitYieldQuiescent,
    .flush_apu = bridge_apu_flush,
    .resume_stopped = NativeWaitResumeStopped,
};
#endif
