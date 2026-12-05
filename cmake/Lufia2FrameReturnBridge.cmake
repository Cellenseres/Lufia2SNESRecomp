function(lufia2_frame_return_bridge output)
    set("${output}" [=[
#include "decomp_bridge/frame_returns.h"
#include <assert.h>
#include <stddef.h>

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
    .interrupt_blocked = &s_frame_return_interrupt_blocked,
    .auto_quiescent = &s_frame_return_auto_quiescent,
    .apu_pending_master = &s_apu_pending_master,
    .apu_flush_threshold = bridge_bounce_flush_thresh,
    .flush_apu = bridge_apu_flush,
};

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

#include "decomp_bridge/native_frame_poll_idle.h"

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
#include "decomp_bridge/native_wait.h"
#include "decomp_bridge/native_wait_runtime.h"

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

const FramePairedCallHost lufia2_paired_call_host = {
    .context = &s_frame_paired_call,
    .return_pc = &s_frame_paired_return_pc,
    .auto_quiescent = &s_frame_return_auto_quiescent,
};
]=] PARENT_SCOPE)
endfunction()
