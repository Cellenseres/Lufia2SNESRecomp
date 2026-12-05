#include "certified_frame_clock.h"

#include <string.h>

#include "common_rtl.h"
#include "runtime_timing.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

extern Snes *g_snes;

bool Lufia2DecompPrepareClockSpan(CpuState *cpu, unsigned budget, Lufia2DecompClockSpan *span) {
    if (!span)
        return false;
    span->remaining = 0;
#if defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY) && !defined(SNES_COSIM) &&                        \
    !defined(SNESRECOMP_INTERP_PROFILE) &&                                                         \
    (!defined(SNESRECOMP_REVERSE_DEBUG) || !SNESRECOMP_REVERSE_DEBUG)
    if (cpu != &g_cpu || !budget || budget > 352u ||
        !Lufia2FrameClockBatchAllowed(true) || !g_snes || !g_snes->apu || g_snes->ram != cpu->ram ||
        !g_snes->cart || !g_snes->hdmaBeamOff || g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->beamMasterLast != cpu->master_cycles || cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2FrameClockApuBudgetFits(budget) || snesrecomp_beam_hold_active())
        return false;
    const Cart *cart = g_snes->cart;
    if (cart->type != CART_LOROM || cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 ||
        cart->sa1 || !g_snes->dma || g_snes->dma->dmaBusy || g_snes->dma->dmaTimer)
        return false;
    for (unsigned i = 0; i < 8; ++i)
        if (g_snes->dma->channel[i].dmaActive)
            return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (!charged || charged != cpu->master_cycles || phase >= LUFIA2_SCANLINE_CLOCKS || budget >= LUFIA2_SCANLINE_CLOCKS - phase ||
        !snesrecomp_beam_eventless_step(g_snes->hPos, g_snes->vPos, budget, true, false,
                                        g_snes->autoJoyRead))
        return false;
    span->cpu = cpu;
    span->system = g_snes;
    span->master = charged;
    span->refresh_phase = phase;
    span->remaining = budget;
    return true;
#else
    (void)cpu;
    (void)budget;
    return false;
#endif
}

static bool FrameClockSpanContains(const Lufia2DecompClockSpan *span,
    const CpuState *cpu, uint64_t clocks) {
    return span && span->remaining && clocks && span->cpu == cpu && span->system == g_snes &&
        span->master == cpu->master_cycles && clocks <= span->remaining;
}

bool Lufia2DecompClockSpanCanJoin(CpuState *cpu, const Lufia2DecompClockSpan *span, uint64_t first,
                                  uint64_t total) {
    return first && first < total && FrameClockSpanContains(span, cpu, total) &&
        Lufia2FrameClockCanJoinApu(first);
}

void Lufia2DecompAccountClockSpan(CpuState *cpu, Lufia2DecompClockSpan *span, unsigned cycles,
                                  uint64_t master, bool progress) {
    if (!FrameClockSpanContains(span, cpu, master)) {
        if (span)
            span->remaining = 0;
        Lufia2DecompFrameReturnAccountOpcode(cpu, cycles, master, progress);
        return;
    }
    /* The certificate excludes every refresh/beam/device edge for the whole
     * bounded slice. Publish the same state at each observable boundary;
     * a certified pair may join eventless updates only after CanJoin proves
     * that the first cannot flush APU work. Guest cycles remain unchanged. */
    cpu->cycles += cycles;
    cpu->master_cycles += master;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    span->master = cpu->master_cycles;
    span->refresh_phase += master;
    span->remaining -= (uint32_t)master;
    snes_refresh_state_set(span->refresh_phase, cpu->master_cycles);
    g_snes->hPos = (uint16_t)(g_snes->hPos + master);
    g_snes->beamMasterLast = cpu->master_cycles;
    if (g_snes->autoJoyTimer)
        g_snes->autoJoyTimer =
            master >= g_snes->autoJoyTimer ? 0 : (uint16_t)(g_snes->autoJoyTimer - master);
    g_snes->inVblank = g_snes->vPos >= 225u;
    Lufia2FrameClockAccountApu(cpu, master, progress);
}

bool Lufia2DecompPrepareRomOpcodeSpan(CpuState *cpu, uint32_t base, unsigned count,
                                      Lufia2DecompRomOpcodeSpan *span) {
    if (!span)
        return false;
    span->count = 0;
    if (!cpu || !count || count > sizeof span->bytes || (base & 0xff000000u) ||
        !Lufia2FrameClockBatchAllowed(false) || !g_snes || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || (base & 0xffffu) < 0x8000u ||
        (base & 0xffffu) > 0x10000u - count || ((base >> 16) & 0x7fu) >= 0x40u)
        return false;
    Cart *cart = g_snes->cart;
    if (cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return false;
    const uint32_t offset = (((base >> 16) & 0x7fu) << 15) | (base & 0x7fffu);
    if (!cart->rom || offset >= cart->romSize || cart->romSize - offset < count)
        return false;
    memcpy(span->bytes, cart->rom + offset, count);
    span->cpu = cpu;
    span->cart = cart;
    span->base = base;
    span->count = (uint8_t)count;
    return true;
}

bool Lufia2DecompFetchRomOpcodeSpan(CpuState *cpu, const Lufia2DecompRomOpcodeSpan *span,
                                    uint32_t pc, unsigned fetched) {
    if (!span || !span->count || span->cpu != cpu || !span->cart || !fetched || fetched > 4u ||
        fetched > span->count || pc < span->base || pc - span->base > span->count - fetched)
        return false;
    cpu->open_bus = span->bytes[pc - span->base + fetched - 1u];
    ((Cart *)span->cart)->cpuBusAddress = pc + fetched - 1u;
    return true;
}
