#include "native_opcode_window.h"

#include "common_cpu_infra.h"
#include "cpu_state.h"
#include "snes/cart.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

bool Lufia2BridgeOpcodeWindowTimingSupported(const CpuState *cpu, uint32_t entry,
    unsigned budget, unsigned stack_limit, bool wide_accumulator) {
    if (!g_snes || !budget)
        return false;
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_OPCODE_WINDOW_CONTEXT) && \
    (defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)) && \
    !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && \
    !(defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    if (cpu != &g_cpu || !Lufia2DecompOpcodeWindowReady() ||
        budget >= 1364u || !g_snes->apu || !g_snes->dma ||
        g_snes->vPos == 224u || g_snes->vPos == 261u ||
        snesrecomp_beam_hold_active())
        return false;
    const Cart *cart = g_snes->cart;
    if (!cart || cart->type != CART_LOROM || !cart->rom ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return false;
    /* Every original opcode still publishes its clocks and device accesses. */
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit,
        wide_accumulator, 1363u, budget);
#else
    (void)cpu;
    (void)entry;
    (void)stack_limit;
    (void)wide_accumulator;
    return false;
#endif
}

/* Spans that defer HDMA initialization must leave its enable state unchanged. */
bool Lufia2BridgeOpcodeWindowSupported(const CpuState *cpu, uint32_t entry,
    unsigned budget, unsigned stack_limit, bool wide_accumulator, bool defer_hdma_init) {
    return g_snes && g_snes->dma && g_snes->hdmaBeamOff &&
        (defer_hdma_init || !g_snes->dma->hdmaPendingInit) &&
        Lufia2BridgeOpcodeWindowTimingSupported(cpu, entry, budget, stack_limit, wide_accumulator);
}
