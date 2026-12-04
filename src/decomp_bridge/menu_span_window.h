#ifndef LUFIA2_MENU_SPAN_WINDOW_H
#define LUFIA2_MENU_SPAN_WINDOW_H

#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

static inline bool Lufia2MenuSpanFits(const FixedSpanClock *span, unsigned resume_master) {
    const CpuState *cpu = span->cpu;
    unsigned budget = resume_master;
    for (unsigned index = 0u; index < span->count; ++index) {
        const FixedSpanOpcode *opcode = &span->timing[index];
        budget += opcode->fetched * cpu_region_speed(span->bank | opcode->pc) +
            opcode->data_bytes * 8u + (opcode->cycles - opcode->fetched - opcode->data_bytes) * 6u;
    }
    budget = (unsigned)Lufia2RuntimeBudgetWithRefresh(budget);
    if (cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, span->bank, 0x1ffcu, true, LUFIA2_SCANLINE_CLOCKS - 1u, budget) ||
        !g_snes->hdmaBeamOff || g_snes->vPos >= 262u)
        return false;

    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    return lines * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos > budget && Lufia2RuntimeRefreshAligned(cpu);
}

#endif
