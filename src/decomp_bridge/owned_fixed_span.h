#ifndef LUFIA2_OWNED_FIXED_SPAN_H
#define LUFIA2_OWNED_FIXED_SPAN_H

#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_call_owner.h"
#include "runtime_timing.h"
#include "snes/snes.h"
#include "snes/apu.h"

static inline bool OwnedFixedSpanRasterReady(const CpuState *cpu, const Snes *snes) {
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    return snes->vPos < 262u && phase < 1364u && charged == cpu->master_cycles;
}

static inline uint8_t InvokeOwnedFixedSpanChild(FixedSpanClock *span, ActorPushedCall *child,
    Lufia2CpuState *state, uint32_t target, uint32_t site, uint8_t frame_size) {
    assert(!span->remaining && span->index == span->count);
    Lufia2DecompCallOwnerAccountPrefix(child->cpu, span->count, span->progress_mask);
    return Lufia2DecompCallOwnerInvokeChild(child->cpu, child, state, target, site,
        frame_size, Lufia2BridgePushedChild);
}

static inline RecompReturn CompleteOwnedFixedSpan(FixedSpanClock *span, const Lufia2CpuState *state,
    Lufia2ExecutionResult result, uint32_t expected_pc, uint32_t *next_pc) {
    BeginFixedSpanOpcode(span);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == expected_pc);
    (void)expected_pc;
    assert(!span->remaining && span->index == span->count);
    Lufia2DecompCallOwnerAccountPrefix(span->cpu, span->count, span->progress_mask);
    Lufia2BridgeStoreCpuState(span->cpu, state);
    span->cpu->PB = state->program_bank;
    *next_pc = result.pc;
    return RECOMP_RETURN_NORMAL;
}

#endif
