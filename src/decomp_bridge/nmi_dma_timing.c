#include "nmi_display_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
#include "lufia2/system.h"

#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "nmi_display_window.h"
#include "nmi_hooks.h"
#include "snesrecomp_platform/beam_clock.h"

typedef struct NmiDmaClock {
    FixedSpanClock span;
    uint16_t word;
    uint32_t word_address;
    bool fetch_each_byte;
} NmiDmaClock;

static bool NmiDmaCanCrossFrameEdge(void) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
    /* These DMA workers leave HDMA disabled and clock every opcode. */
    return g_snes->hdmaBeamOff && !Lufia2DecompFrameReturnDeadline() &&
        !snesrecomp_beam_hold_active();
#else
    return false;
#endif
}

static ActorBridgeFrame NmiDmaEnter(CpuState *cpu, bool fetch_each_byte) {
    if (!fetch_each_byte)
        return Lufia2BridgeEnterFrame(cpu);
    /* The guest reads the return address when it executes the RTS. */
    const uint16_t stack = cpu->S;
    const uint16_t returned = cpu->ram[stack + 1u] | (uint16_t)(cpu->ram[stack + 2u] << 8);
    return (ActorBridgeFrame){stack, cpu->host_return_valid,
        (uint32_t)cpu->PB << 16 | (uint16_t)(returned + 1u)};
}

static void NmiDmaBeginOpcode(NmiDmaClock *clock) {
    FixedSpanClock *bus = &clock->span;
    if (!clock->fetch_each_byte) {
        Lufia2NmiClockBeginOpcode(bus);
        return;
    }
    while (!bus->remaining && bus->index < bus->count) {
        const FixedSpanOpcode *timing = bus->timing + bus->index;
        const uint32_t site = bus->bank | timing->pc;
        /* The original dispatch reads the opcode before its timed fetch. */
        (void)Lufia2DecompNmiReadByte(bus->cpu, site);
        for (unsigned byte = 0u; byte < timing->fetched; ++byte) {
            const uint32_t address = site + byte;
            (void)Lufia2DecompNmiReadByte(bus->cpu, address);
            bus->fetch_master += cpu_region_speed(address);
        }
        bus->remaining = timing->data_bytes;
        if (!bus->remaining)
            FinishFixedSpanOpcode(bus);
    }
}

static uint8_t NmiDmaRead(void *context, uint32_t address) {
    NmiDmaClock *clock = context;
    if (clock->fetch_each_byte)
        NmiDmaBeginOpcode(clock);
    return Lufia2NmiClockRead(&clock->span, address);
}

static void NmiDmaWrite(void *context, uint32_t address, uint8_t value) {
    NmiDmaClock *clock = context;
    FixedSpanClock *bus = &clock->span;
    NmiDmaBeginOpcode(clock);
    assert(bus->remaining);
    const FixedSpanOpcode *opcode = bus->timing + bus->index;
    const bool hardware_word = opcode->data_bytes == 2u &&
        (address & 0xffffu) >= 0x2100u && (address & 0xffffu) < 0x4380u;
    bool progress = false;
    /* Keep the interpreter's paired hardware write. */
    if (hardware_word && bus->remaining == 2u) {
        clock->word = value;
        clock->word_address = address;
    } else if (hardware_word) {
        assert(address == clock->word_address + 1u);
        const uint16_t word = (uint16_t)(clock->word | ((uint16_t)value << 8));
        Lufia2DecompFrameReturnWriteWord(bus->cpu, clock->word_address,
            address, word, &progress);
    } else {
        Lufia2DecompFrameReturnWriteByte(bus->cpu, address, value, &progress);
    }
    bus->data_master += cpu_region_speed(address);
    bus->progress |= progress;
    if (!--bus->remaining)
        FinishFixedSpanOpcode(bus);
}

enum { TILEMAP_DMA_CLOCK_RESERVE = 20000u };

static const FixedSpanOpcode tilemap_dma_timing[] = {
    {0x882eu, 3u, 5u, 2u}, {0x8831u, 3u, 5u, 2u},
    {0x8834u, 2u, 2u, 0u}, {0x8836u, 3u, 4u, 1u},
    {0x8839u, 2u, 2u, 0u}, {0x883bu, 3u, 4u, 1u},
    {0x883eu, 2u, 2u, 0u}, {0x8840u, 3u, 4u, 1u},
    {0x8843u, 3u, 3u, 0u}, {0x8846u, 3u, 5u, 2u},
    {0x8849u, 2u, 2u, 0u}, {0x884bu, 3u, 4u, 1u}
};

static bool TilemapDmaClockSupported(const CpuState *cpu, bool *fetch_each_byte) {
    if (!NmiDisplayCpuReady(cpu) ||
        cpu->m_flag != 1u || cpu->x_flag ||
        cpu->S < 0x1f00u || cpu->S > 0x1ff3u || cpu->host_return_valid != 2u ||
        (cpu->X != 0x2000u && cpu->X != 0x2800u && cpu->X != 0x3000u) ||
        cpu->Y != (cpu->X - 0x2000u) / 2u ||
        !Lufia2DecompFramePairedCallReady(cpu, 0x80882eu) ||
        !NmiDisplayClockReady(cpu, TILEMAP_DMA_CLOCK_RESERVE) ||
        !NmiDisplayBusReady(0x084fu))
        return false;
    const bool can_cross_edge = NmiDmaCanCrossFrameEdge();
    if (g_snes->dma->hdmaPendingInit &&
        (!can_cross_edge || (g_snes->dma->hdmaPendingInit & (1u << 6)) ||
         g_snes->dma->channel[6].hdmaActive))
        return false;
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive ||
            (!g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
             g_snes->dma->channel[channel].hdmaActive))
            return false;
    *fetch_each_byte = g_snes->dma->hdmaPendingInit ||
        Lufia2ClocksUntilBlankEdge() < TILEMAP_DMA_CLOCK_RESERVE;
    if (*fetch_each_byte && !can_cross_edge)
        return false;
    if (!NmiDisplayDeadlineFits(cpu, TILEMAP_DMA_CLOCK_RESERVE))
        return false;
    return Lufia2RuntimeRefreshAligned(cpu) &&
        Lufia2DecompFrameRangeQuiet(0x80882eu, 0x80884fu);
}

RecompReturn Lufia2TimedTilemapDma(CpuState *cpu) {
    bool fetch_each_byte;
    if (!TilemapDmaClockSupported(cpu, &fetch_each_byte)) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0x882eu;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    const ActorBridgeFrame frame = NmiDmaEnter(cpu, fetch_each_byte);
    NmiDmaClock clock = {.fetch_each_byte = fetch_each_byte};
    clock.span.cpu = cpu;
    clock.span.bank = 0x800000u;
    clock.span.timing = tilemap_dma_timing;
    clock.span.count = sizeof tilemap_dma_timing / sizeof *tilemap_dma_timing;
    const Lufia2Memory memory = {NmiDmaRead, NmiDmaWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2UploadTilemapBlock(&memory, &state);
    NmiDmaBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x80884eu);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (fetch_each_byte)
        (void)Lufia2DecompNmiReadByte(cpu, result.pc);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

enum { LISTED_DMA_CPU_RESERVE = 512u };

static const FixedSpanOpcode listed_dma_vram_timing[] = {
    {0x884fu, 1u, 3u, 1u}, {0x8850u, 2u, 2u, 0u},
    {0x8852u, 2u, 2u, 0u}, {0x8854u, 2u, 2u, 0u},
    {0x8856u, 3u, 5u, 2u}, {0x8859u, 2u, 3u, 0u},
    {0x885fu, 1u, 4u, 1u}, {0x8860u, 2u, 2u, 0u},
    {0x8862u, 3u, 4u, 1u}
};

static const FixedSpanOpcode listed_dma_cgram_timing[] = {
    {0x884fu, 1u, 3u, 1u}, {0x8850u, 2u, 2u, 0u},
    {0x8852u, 2u, 2u, 0u}, {0x8854u, 2u, 3u, 0u},
    {0x885bu, 1u, 2u, 0u}, {0x885cu, 3u, 4u, 1u},
    {0x885fu, 1u, 4u, 1u}, {0x8860u, 2u, 2u, 0u},
    {0x8862u, 3u, 4u, 1u}
};

static unsigned ListedDmaByteCount(const DmaChannel *channel) {
    return channel->size ? channel->size : 0x10000u;
}

static bool ListedDmaTouchesStack(const DmaChannel *channel) {
    const uint16_t address = channel->aAdr;
    if (address >= 0x1f00u && address <= 0x1fffu)
        return true;
    if (channel->fixed)
        return false;
    const uint16_t distance = channel->decrement
        ? (uint16_t)(address - 0x1fffu) : (uint16_t)(0x1f00u - address);
    return distance < ListedDmaByteCount(channel);
}

static bool ListedDmaChannelSupported(const DmaChannel *channel) {
    if (channel->mode > 7u || channel->bAdr > 0x3cu)
        return false;
    if (channel->fromB) {
        /* Stack writes keep the original control-transfer route. */
        return channel->aBank == 0x7fu ||
            (channel->aBank == 0x7eu && !ListedDmaTouchesStack(channel));
    }
    if (channel->aBank == 0x7eu || channel->aBank == 0x7fu)
        return true;
    if (channel->aAdr < 0x8000u)
        return false;
    if (channel->fixed)
        return true;
    const unsigned room = channel->decrement
        ? (unsigned)channel->aAdr - 0x8000u + 1u : 0x10000u - channel->aAdr;
    return ListedDmaByteCount(channel) <= room;
}

static bool ListedDmaClockSupported(const CpuState *cpu, unsigned *reserve, bool *fetch_each_byte) {
    if (!NmiDisplayCpuReady(cpu) ||
        cpu->m_flag != 1u || cpu->x_flag ||
        cpu->S < 0x1f00u || cpu->S > 0x1ff3u || cpu->host_return_valid != 2u ||
        !Lufia2DecompFramePairedCallReady(cpu, 0x80884fu) ||
        !NmiDisplayClockReady(cpu, LISTED_DMA_CPU_RESERVE) ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit ||
        !NmiDisplayBusReady(0x0866u))
        return false;
    if (!NmiDisplayDmaIdle())
        return false;
    unsigned budget = LISTED_DMA_CPU_RESERVE + 12u;
    const unsigned mask = cpu->A & 0x3fu;
    for (unsigned channel = 0u; channel < 6u; ++channel) {
        if (!(mask & (1u << channel)))
            continue;
        const DmaChannel *transfer = &g_snes->dma->channel[channel];
        if (!ListedDmaChannelSupported(transfer))
            return false;
        budget += 8u + ListedDmaByteCount(transfer) * 8u;
    }
    budget = (unsigned)Lufia2RuntimeBudgetWithRefresh(budget);
    if (cpu->master_cycles > UINT64_MAX - budget)
        return false;
    *fetch_each_byte = Lufia2ClocksUntilBlankEdge() < budget;
    if (*fetch_each_byte && !NmiDmaCanCrossFrameEdge())
        return false;
    if (!NmiDisplayDeadlineFits(cpu, budget))
        return false;
    if (!Lufia2RuntimeRefreshAligned(cpu) ||
        !Lufia2DecompFrameRangeQuiet(0x80884fu, 0x808866u))
        return false;
    *reserve = budget;
    return true;
}

RecompReturn Lufia2TimedListedDma(CpuState *cpu) {
    unsigned reserve;
    bool fetch_each_byte;
    if (!ListedDmaClockSupported(cpu, &reserve, &fetch_each_byte)) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0x884fu;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    const uint64_t start = cpu->master_cycles;
    const ActorBridgeFrame frame = NmiDmaEnter(cpu, fetch_each_byte);
    const bool cgram = (cpu->A & 0xc0u) == 0x80u;
    NmiDmaClock clock = {.fetch_each_byte = fetch_each_byte};
    clock.span.cpu = cpu;
    clock.span.bank = 0x800000u;
    clock.span.timing = cgram ? listed_dma_cgram_timing : listed_dma_vram_timing;
    clock.span.count = sizeof listed_dma_vram_timing / sizeof *listed_dma_vram_timing;
    const Lufia2Memory memory = {NmiDmaRead, NmiDmaWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2StartListedDma(&memory, &state);
    NmiDmaBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x808865u);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (fetch_each_byte)
        (void)Lufia2DecompNmiReadByte(cpu, result.pc);
    const RecompReturn returned = Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
    assert(cpu->master_cycles - start <= reserve);
    return returned;
}
#endif
