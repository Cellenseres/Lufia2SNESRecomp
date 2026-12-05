#ifndef LUFIA2_GUEST_CPU_CLOCK_H
#define LUFIA2_GUEST_CPU_CLOCK_H

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "cpu_state.h"
#include "snes/cart.h"
#include "snes/interp_bridge.h"
#include "snes/snes.h"

static inline void Lufia2AdvanceGuestCpuClock(CpuState *cpu, uint64_t cycles, uint64_t master) {
    cpu->cycles += cycles;
    cpu->master_cycles += master;
    snes_refresh_charge();
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    if (g_snes)
        snes_sync_master_clock(g_snes, cpu->master_cycles);
    if (g_snes && g_snes->cart)
        cart_sync_coprocessors(g_snes->cart, cpu->master_cycles);
}

static inline bool Lufia2GuestClockQueuesApuTime(void) {
    return rtl_apu_extended_frame_timing() ||
        !interp_bridge_use_absolute_apu_timeline(
            rtl_apu_frame_timeline_active(), g_snes && cart_has_sa1(g_snes->cart), false);
}

#endif
