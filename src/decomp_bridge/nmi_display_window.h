#ifndef LUFIA2_NMI_DISPLAY_WINDOW_H
#define LUFIA2_NMI_DISPLAY_WINDOW_H

#include "fixed_span_window.h"

extern int g_interp_apu_driving;

static inline bool NmiDisplayCpuReady(const CpuState *cpu) {
    return g_snes && g_snes->inNmi && !g_snes->inIrq && g_snes->dma && g_snes->apu &&
        cpu == &g_cpu && cpu->ram && cpu->ram == g_snes->ram && !cpu->emulation &&
        cpu->PB == 0x80u && cpu->DB == 0x80u && !cpu->D && !cpu->_flag_D;
}

static inline bool NmiDisplayClockReady(const CpuState *cpu, unsigned reserve) {
    return !g_interp_apu_driving &&
        cpu->coprocessor_master_cycles == cpu->master_cycles &&
        g_snes->beamMasterLast == cpu->master_cycles &&
        cpu->master_cycles <= UINT64_MAX - reserve &&
        !g_snes->hIrqEnabled && !g_snes->vIrqEnabled;
}

static inline bool NmiDisplayBusReady(unsigned rom_end) {
    return !g_snes->dma->dmaBusy && !g_snes->dma->dmaTimer &&
        g_snes->vPos < 262u && g_snes->hPos < LUFIA2_SCANLINE_CLOCKS && g_snes->cart &&
        g_snes->cart->rom && g_snes->cart->type == CART_LOROM &&
        g_snes->cart->romSize >= rom_end;
}

static inline bool NmiDisplayDmaIdle(void) {
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    return true;
}

static inline bool NmiDisplayDeadlineFits(const CpuState *cpu, unsigned budget) {
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    return !deadline || (deadline > cpu->master_cycles && deadline - cpu->master_cycles >= budget);
}

#endif
