#ifndef LUFIA2_FIXED_SPAN_WINDOW_H
#define LUFIA2_FIXED_SPAN_WINDOW_H

#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

static inline unsigned Lufia2FixedSpanRawBudget(const FixedSpanClock *span,
    unsigned budget, unsigned data_speed) {
    for (unsigned index = 0u; index < span->count; ++index) {
        const FixedSpanOpcode *opcode = &span->timing[index];
        budget += opcode->fetched * cpu_region_speed(span->bank | opcode->pc) +
            opcode->data_bytes * data_speed + (opcode->cycles - opcode->fetched - opcode->data_bytes) * 6u;
    }
    return budget;
}

static inline unsigned Lufia2FixedSpanBudgetWithDataSpeed(const FixedSpanClock *span,
    unsigned budget, unsigned data_speed) {
    return (unsigned)Lufia2RuntimeBudgetWithRefresh(Lufia2FixedSpanRawBudget(span, budget, data_speed));
}

static inline unsigned Lufia2FixedSpanBudgetWithRefresh(const FixedSpanClock *span, unsigned budget) {
    return Lufia2FixedSpanBudgetWithDataSpeed(span, budget, 8u);
}

static inline unsigned Lufia2ClocksUntilBlankEdge(void) {
    if (g_snes->vPos >= 262u)
        return 0u;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    return lines * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos;
}

static inline bool Lufia2FixedSpanFitsOutsideHdma(const FixedSpanClock *span, unsigned resume_master) {
    const CpuState *cpu = span->cpu;
    const unsigned budget = Lufia2FixedSpanBudgetWithRefresh(span, resume_master);
    if (cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, span->bank, 0x1ffcu, true, LUFIA2_SCANLINE_CLOCKS - 1u, budget) ||
        !g_snes->hdmaBeamOff)
        return false;
    return Lufia2ClocksUntilBlankEdge() > budget && Lufia2RuntimeRefreshAligned(cpu);
}

static inline bool Lufia2TimingFitsBeforeBlankEdge(const CpuState *cpu, uint32_t entry,
    unsigned stack_limit, unsigned budget) {
    return budget && cpu->master_cycles <= UINT64_MAX - budget &&
        Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit, true,
            LUFIA2_SCANLINE_CLOCKS - 1u, budget) &&
        (g_snes->vPos >= 225u || g_snes->hdmaBeamOff) &&
        Lufia2ClocksUntilBlankEdge() > budget && Lufia2RuntimeRefreshAligned(cpu);
}

static inline bool Lufia2FixedSpanFitsBeforeBlankEdge(const FixedSpanClock *span, uint32_t entry,
    uint32_t return_pc) {
    const unsigned return_master = return_pc ? cpu_region_speed(return_pc) + 2u * 8u + 3u * 6u : 0u;
    return Lufia2TimingFitsBeforeBlankEdge(span->cpu, entry, 0x1ffcu,
        Lufia2FixedSpanBudgetWithRefresh(span, return_master));
}

#endif
