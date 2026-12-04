#include "native_span_clock.h"

static bool NativeSpanCanStep(const NativeSpanState *span, const CpuState *cpu, unsigned cycles) {
    return NativeSpanStepAllowed(span, cpu, cycles, s_lle_master_deadline);
}

void NativeSpanStep(NativeSpanState *span, Interp816 *registers,
                           CpuState *cpu, unsigned cycles, uint16_t next) {
    Lufia2SpanAccountInstruction(cpu, cycles);
    registers->cyclesUsed = cycles;
    registers->pc = next;
    span->cycles += cycles;
    ++span->instructions;
}

void NativeSpanSyncProgress(NativeSpanState *span, CpuState *cpu,
    uint64_t *dynamic_epoch, uint64_t *write_epoch) {
    if (*dynamic_epoch != s_interp_dynamic_progress_epoch || *write_epoch != g_interp_bridge_write_epoch)
        span->progress = span->instructions;
    Lufia2SpanSyncProgress(cpu, dynamic_epoch, write_epoch);
}
