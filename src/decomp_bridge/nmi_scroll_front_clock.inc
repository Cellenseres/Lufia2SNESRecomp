#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
#include "lufia2/nmi_listed_dma_steps.h"
#endif

static void ActorBridgeNmiScrollFront(CpuState *cpu, uint32_t entry);

static uint32_t NmiScrollFrontHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != ActorBridgeNmiScrollFront)
        return 0u;
    switch (pc & 0x7fffffu) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FINISH)
    case 0x0087f3u: return (pc & 0xff0000u) | 0x87fcu;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
    case 0x0087c8u: case 0x0087d3u: case 0x0087deu: case 0x0087e9u:
        return pc + 4u;
#endif
    case 0x0087a7u: return (pc & 0xff0000u) | 0x87b2u;
    case 0x0087c4u: case 0x0087cfu: case 0x0087dau: case 0x0087e5u:
        return pc + 4u;
    default: return 0u;
    }
}

static bool NmiScrollFrontHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return NmiScrollFrontHookEnd(pc, hook) != 0u;
}

static void ActorBridgeNmiScrollFront(CpuState *cpu, uint32_t entry) {
    const uint32_t end = NmiScrollFrontHookEnd(entry, ActorBridgeNmiScrollFront);
    const unsigned budget = 256u;
    const bool setup = entry == 0x8087a7u;
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FINISH)
    const bool finish = entry == 0x8087f3u;
#else
    const bool finish = false;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
    const bool prepare_dma = entry == 0x8087c8u || entry == 0x8087d3u ||
        entry == 0x8087deu || entry == 0x8087e9u;
#endif
    if (!end || entry < 0x800000u || cpu != &g_cpu ||
        (!setup && (cpu->m_flag != 1u || cpu->x_flag)) ||
        !NmiClockWindowWithDeferredHdma(cpu, cpu->x_flag != 0u, entry, end, budget, budget, true,
            NmiScrollFrontHookOwned, true))
        return;
    const bool writes_hdma = finish && cpu->ram[0x81u];
    if (finish && (cpu->ram[cpu->S + 2u] != 0x60u || cpu->ram[cpu->S + 3u] != 0x86u))
        return;
    if (writes_hdma && (!g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit))
        return;
    FixedSpanOpcode timing[LUFIA2_NMI_SCROLL_SETUP_OPCODES];
    unsigned count;
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
    if (prepare_dma) {
        timing[0] = (FixedSpanOpcode){(uint16_t)entry, 2u, 3u, 1u};
        timing[1] = (FixedSpanOpcode){(uint16_t)(entry + 2u), 2u, 4u, 2u};
        count = LUFIA2_NMI_DMA_PREPARE_OPCODES;
    } else
#endif
    if (finish) {
        timing[0] = (FixedSpanOpcode){0x87f3u, 2u, 3u, 1u};
        timing[1] = (FixedSpanOpcode){0x87f5u, 2u, writes_hdma ? 2u : 3u, 0u};
        count = 2u;
        if (writes_hdma)
            timing[count++] = (FixedSpanOpcode){0x87f7u, 3u, 4u, 1u};
        timing[count++] = (FixedSpanOpcode){0x87fau, 1u, 4u, 1u};
        timing[count++] = (FixedSpanOpcode){0x87fbu, 1u, 6u, 2u};
    } else if (setup) {
        static const FixedSpanOpcode preparation[] = {
            {0x87a7u, 1u, 3u, 1u}, {0x87a8u, 2u, 3u, 0u},
            {0x87aau, 2u, 3u, 0u}, {0x87acu, 3u, 3u, 0u},
            {0x87afu, 3u, 3u, 0u}
        };
        memcpy(timing, preparation, sizeof preparation);
        count = LUFIA2_NMI_SCROLL_SETUP_OPCODES;
    } else {
        const unsigned request = (entry - 0x8087c4u) / 11u;
        timing[0] = (FixedSpanOpcode){(uint16_t)entry, 2u, 3u, 1u};
        timing[1] = (FixedSpanOpcode){(uint16_t)(entry + 2u), 2u,
            cpu->ram[0x75u + request] ? 2u : 3u, 0u};
        count = LUFIA2_NMI_DMA_SELECT_OPCODES;
    }
    const bool fetch_dispatch_opcode = writes_hdma || NmiClockReachesPhaseEdge(g_snes, budget);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u,
        .timing = timing, .count = count, .fetch_dispatch_opcode = fetch_dispatch_opcode};
    const Lufia2Memory memory = {
        fetch_dispatch_opcode ? FixedSpanRead : NmiClockRead,
        fetch_dispatch_opcode ? FixedSpanWrite : NmiClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    ActorBridgeLoad(cpu, &state);
    Lufia2ExecutionResult result;
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FINISH)
    if (finish)
        result = Lufia2NmiFinishScrollAndReturn(&memory, &state);
    else
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
    if (prepare_dma)
        result = Lufia2NmiPrepareListedDma(&memory, &state, entry);
    else
#endif
        result = setup ? Lufia2NmiPrepareScrollWrites(&memory, &state)
            : Lufia2NmiSelectListedDma(&memory, &state, entry);
    if (fetch_dispatch_opcode)
        BeginFixedSpanOpcode(&clock);
    else
        NmiClockBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == count && !clock.remaining);
    ActorBridgeStore(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
