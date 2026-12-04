#ifndef LUFIA2_MENU_SPAN_TIMING_H
#define LUFIA2_MENU_SPAN_TIMING_H

#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

static inline bool Lufia2MenuSpanRegistersSupported(const CpuState *cpu) {
    return cpu->ram && cpu->PB == 0x84u && !cpu->emulation && cpu->m_flag <= 1u && !cpu->x_flag &&
           !cpu->D && !cpu->_flag_D && cpu->S >= 0x1f20u && cpu->S <= 0x1ffcu;
}

static inline bool Lufia2MenuSpanWindowSupported(const FixedSpanClock *span, uint32_t return_pc) {
    extern Snes *g_snes;
    const CpuState *cpu = span->cpu;
    if (cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    unsigned budget = return_pc ? cpu_region_speed(return_pc) + 2u * 8u + 3u * 6u : 0u;
    for (unsigned i = 0u; i < span->count; ++i) {
        const FixedSpanOpcode *op = span->timing + i;
        budget += op->fetched * cpu_region_speed(0x840000u | op->pc) + op->data_bytes * 8u +
                  (op->cycles - op->fetched - op->data_bytes) * 6u;
    }
    budget += LUFIA2_WRAM_REFRESH_CLOCKS *
              (budget / (LUFIA2_SCANLINE_CLOCKS - LUFIA2_WRAM_REFRESH_CLOCKS) + 1u);
    if (!budget || cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x840000u, 0x1ffcu, true,
                                              LUFIA2_SCANLINE_CLOCKS - 1u, budget))
        return false;
    if (g_snes->vPos < 225u) {
        const unsigned until_vblank = (225u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos;
        if (!g_snes->hdmaBeamOff || until_vblank <= budget)
            return false;
    } else if (g_snes->vPos >= 262u ||
               (262u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget) {
        return false;
    }
    return Lufia2RuntimeRefreshAligned(cpu);
}

#endif
