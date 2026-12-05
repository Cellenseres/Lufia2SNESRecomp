#include "frame_return_host.h"
#include "frame_returns.h"
#include "certified_frame_clock.h"
#include "runtime_timing.h"

extern uint64_t g_interp_bridge_write_epoch;

static unsigned s_frame_return_opcodes;
static unsigned s_frame_return_progress_mask;
static unsigned s_frame_return_last_progress;

void Lufia2DecompFrameReturnComplete(unsigned count, unsigned progress_mask) {
    s_frame_return_opcodes = count;
    s_frame_return_progress_mask = progress_mask;
    s_frame_return_last_progress = 0u;
}

void Lufia2DecompFrameReturnCompleteSpan(unsigned count, unsigned last_progress) {
    s_frame_return_opcodes = count;
    s_frame_return_progress_mask = 0u;
    s_frame_return_last_progress = last_progress;
}

void Lufia2DecompFrameReturnContinue(long *steps, int auto_quiescent,
                                            uint64_t *write_epoch,
                                            uint64_t *dynamic_epoch) {
    if (!s_frame_return_opcodes)
        return;
    *steps += (long)s_frame_return_opcodes - 1;
    if (auto_quiescent) {
        if (s_frame_return_last_progress)
            *steps = (long)(s_frame_return_opcodes - s_frame_return_last_progress);
        for (unsigned opcode = 0, mask = s_frame_return_progress_mask;
             opcode < s_frame_return_opcodes && mask; ++opcode, mask >>= 1u)
            if (mask & 1u)
                *steps = (long)(s_frame_return_opcodes - opcode - 1u);
        *write_epoch = g_interp_bridge_write_epoch;
        *dynamic_epoch = *lufia2_frame_return_host.dynamic_progress_epoch;
    }
    s_frame_return_opcodes = 0u;
    s_frame_return_progress_mask = 0u;
    s_frame_return_last_progress = 0u;
}

bool Lufia2DecompFrameReturnCpuReady(void) {
    return !*lufia2_frame_return_host.interrupt_blocked;
}

bool Lufia2FrameClockBatchAllowed(bool require_quiescence) {
    return *lufia2_frame_return_host.batch_allowed && (!require_quiescence || *lufia2_frame_return_host.auto_quiescent) &&
        !*lufia2_frame_return_host.bus_timing_active && !lufia2_frame_return_host.observers_active();
}

bool Lufia2FrameClockApuBudgetFits(unsigned budget) {
    return *lufia2_frame_return_host.apu_pending_master <= UINT64_MAX - budget;
}

bool Lufia2FrameClockCanJoinApu(uint64_t first) {
    if (Lufia2RuntimePlainCartUsesApuFlushEdges()) {
        const uint64_t threshold = lufia2_frame_return_host.apu_flush_threshold();
        if (*lufia2_frame_return_host.apu_pending_master >= threshold || first >= threshold - *lufia2_frame_return_host.apu_pending_master)
            return false;
    }
    return true;
}

void Lufia2FrameClockAccountApu(CpuState *cpu, uint64_t master, bool progress) {
    /* Same APU accounting as NmiAccountCycles for a certified no-SA1 cart.
     * In particular, relative floating credit is still updated at every
     * original progress flush, never merged across WRAM writes. */
    if (Lufia2RuntimePlainCartUsesApuFlushEdges()) {
        *lufia2_frame_return_host.apu_pending_master += master;
        if (*lufia2_frame_return_host.apu_pending_master >= lufia2_frame_return_host.apu_flush_threshold())
            lufia2_frame_return_host.flush_apu(cpu);
    }
    if (progress && *lufia2_frame_return_host.auto_quiescent)
        lufia2_frame_return_host.flush_apu(cpu);
}
