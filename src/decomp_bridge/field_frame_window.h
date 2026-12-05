#ifndef LUFIA2_FIELD_FRAME_WINDOW_H
#define LUFIA2_FIELD_FRAME_WINDOW_H

#include "fixed_span_window.h"

static inline bool FieldFrameClockReady(const CpuState *cpu, uint32_t entry,
    unsigned stack_limit, unsigned budget) {
    return cpu->coprocessor_master_cycles == cpu->master_cycles &&
        cpu->master_cycles <= UINT64_MAX - budget &&
        Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit, false,
            LUFIA2_SCANLINE_CLOCKS - 1u, budget) &&
        g_snes->apu && g_snes->hdmaBeamOff && !g_snes->dma->hdmaPendingInit &&
        g_snes->vPos < 262u && g_snes->cart && g_snes->cart->rom &&
        g_snes->cart->type == CART_LOROM;
}

static inline bool FieldFrameRefreshReady(const CpuState *cpu, unsigned budget) {
    return Lufia2ClocksUntilBlankEdge() >= budget && Lufia2RuntimeRefreshAligned(cpu);
}

#endif
