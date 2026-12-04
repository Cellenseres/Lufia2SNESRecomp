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

static inline long Lufia2SpanStepsSinceProgress(long previous_steps, long span_tail_steps) {
    return span_tail_steps < 0 ? previous_steps - span_tail_steps : span_tail_steps;
}

void NativeSpanStep(NativeSpanState *span, Interp816 *registers,
                           CpuState *cpu, unsigned cycles, uint16_t next);

void NativeSpanSyncProgress(NativeSpanState *span, CpuState *cpu,
    uint64_t *dynamic_epoch, uint64_t *write_epoch);

typedef struct NativeSpanTiming {
    const uint64_t *deadline;
    const uint64_t *read_epoch;
    const uint64_t *write_epoch;
} NativeSpanTiming;

extern const NativeSpanTiming lufia2_native_span_timing;

static inline bool Lufia2SpanReadProgressChanged(uint64_t read_epoch) {
    return read_epoch != *lufia2_native_span_timing.read_epoch;
}

static inline bool Lufia2SpanProgressChanged(uint64_t read_epoch, uint64_t write_epoch) {
    return Lufia2SpanReadProgressChanged(read_epoch) ||
        write_epoch != *lufia2_native_span_timing.write_epoch;
}

void Lufia2SpanFlushApu(CpuState *cpu);
void Lufia2SpanAccountInstruction(CpuState *cpu, unsigned cycles);
void Lufia2SpanSyncProgress(CpuState *cpu, uint64_t *dynamic_epoch, uint64_t *write_epoch);
void Lufia2SpanNearReturn(Interp816 *registers, CpuState *cpu, uint32_t pc);

#endif
