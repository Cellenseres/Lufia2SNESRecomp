#include "logo_wait_clock.h"

#include <stdlib.h>

#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "native_opcode_fetch.h"
#include "patches/native_patches.h"
#include "snes/interp_bridge.h"
#include "snes/snes.h"
#include "src/lufia2_logo_wait.h"

static uint64_t s_logo_wait_pairs;

uint64_t lufia2_logo_wait_pairs_count(void) {
    return s_logo_wait_pairs;
}

bool Lufia2ApplyLogoWaitBatch(CpuState *cpu, Interp816 *registers, long *steps,
    long step_cap, const LogoWaitHost *host) {
    if (!lufia2_frame_wait_fastforward_enabled || registers->k != 0x80u ||
        registers->pc != 0x8084u || *host->bridge_depth != 1 ||
        *host->bus_timing_active || !g_snes || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || !cpu->ram || registers->e ||
        !registers->mf || registers->dp || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted || g_snes->inNmi || g_snes->inIrq ||
        !g_snes->nmiEnabled || g_snes->hIrqEnabled || g_snes->vIrqEnabled || !cpu->ram[0x6au])
        return false;

    static int observers = -1;
    if (observers < 0)
        observers = getenv("SNESRECOMP_CYC_WATCH") != NULL ||
            getenv("SNESRECOMP_IBRWATCH") != NULL ||
            getenv("SNESRECOMP_INTERP_DTRACE") != NULL ||
            getenv("SNESRECOMP_INTERP_MS_PROF") != NULL ||
            getenv("SNESRECOMP_INTERP_RATE_LOG") != NULL ||
            getenv("SNESRECOMP_WLOG_STATE") != NULL;
    if (observers)
        return false;

    if (host->blocked_by_hook())
        return false;
    const Cart *cart = g_snes->cart;
    if (!cart->rom || cart->romSize < 0x88u ||
        cart->rom[0x84] != 0xa5u || cart->rom[0x85] != 0x6au ||
        cart->rom[0x86] != 0xd0u || cart->rom[0x87] != 0xfcu)
        return false;
    const uint64_t pair_master = 2ull * host->region_speed(0x808084u) +
        host->region_speed(0x6au) + 2ull * host->region_speed(0x808086u) + 6u;
    const uint64_t pairs = Lufia2LogoWaitPairs(cpu->master_cycles, *host->deadline,
        pair_master, step_cap > *steps ? (uint64_t)(step_cap - *steps) : 0u);
    if (!pairs)
        return false;

    (void)host->read(cpu, 0x808084u);
    (void)host->read(cpu, 0x808085u);
    const uint8_t value = host->read(cpu, 0x6au);
    (void)host->read(cpu, 0x808086u);
    (void)host->read(cpu, 0x808087u);
    *host->read_epoch += pairs - 1u;
    Lufia2LogoWaitState(registers, value);
    g_interp816_cur_pc = 0x808086u;
    const uint64_t master = pairs * pair_master;
    cpu->cycles += pairs * 6u;
    cpu->master_cycles += master;
    snes_refresh_charge();
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    snes_sync_master_clock(g_snes, cpu->master_cycles);
    cart_sync_coprocessors(g_snes->cart, cpu->master_cycles);
    if (rtl_apu_extended_frame_timing() ||
        !interp_bridge_use_absolute_apu_timeline(
            rtl_apu_frame_timeline_active(), cart_has_sa1(g_snes->cart), false))
        *host->apu_pending_master += master;
    host->flush_apu(cpu);
    s_logo_wait_pairs += pairs;
    *steps += (long)(pairs * 2u);
    return true;
}
