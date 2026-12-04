#ifndef LUFIA2_NATIVE_SPAN_CLOCK_H
#define LUFIA2_NATIVE_SPAN_CLOCK_H

#include "cpu_state.h"
#include "snes/interp816.h"

typedef struct NativeSpanState {
    uint64_t budget;
    unsigned steps;
    unsigned cycles;
    unsigned instructions;
    unsigned progress;
    unsigned slots;
} NativeSpanState;

static inline bool NativeSpanStepAllowed(const NativeSpanState *span, const CpuState *cpu,
                                        unsigned cycles, uint64_t deadline) {
    /* Preserve the deadline boundary of the first instruction. */
    return span->instructions < span->steps &&
        (!span->instructions || (span->cycles + cycles <= span->budget &&
         (!deadline || cpu->master_cycles < deadline)));
}

void NativeSpanStep(NativeSpanState *span, Interp816 *registers,
                           CpuState *cpu, unsigned cycles, uint16_t next);

void NativeSpanSyncProgress(NativeSpanState *span, CpuState *cpu,
    uint64_t *dynamic_epoch, uint64_t *write_epoch);

#endif
