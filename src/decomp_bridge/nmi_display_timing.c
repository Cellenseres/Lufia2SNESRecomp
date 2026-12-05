#include "nmi_display_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK) && \
    defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
#include "lufia2/system.h"

#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "nmi_display_window.h"
#include "nmi_hooks.h"

#include "screen_fade_timing.h"

enum { SCREEN_FADE_MAX_OPCODES = 26u, SCREEN_FADE_CLOCK_RESERVE = 640u };

typedef struct ScreenFadeClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[SCREEN_FADE_MAX_OPCODES];
} ScreenFadeClock;

static void PrepareScreenFadeClock(ScreenFadeClock *clock, CpuState *cpu) {
    for (unsigned i = 0u; i < 14u; ++i)
        clock->timing[i] = screen_fade_common_timing[i];
    unsigned count = 2u;
    const uint8_t control = cpu->ram[0x0581u];
    if (!(control & 0x80u)) {
        clock->timing[1].cycles = 3u;
    } else {
        const bool fading_out = (control & 0x40u) != 0u;
        const uint8_t next_level = cpu->ram[0x0582u] + (control & 0x3fu);
        const bool finished = (next_level >> 3u) >= 15u;
        const FixedSpanOpcode *tail = fading_out ? screen_fade_out_timing : screen_fade_in_timing;
        const unsigned tail_count = fading_out ? (finished ? 12u : 8u)
                                               : (finished ? 7u : 4u);
        clock->timing[13].cycles += !fading_out;
        for (unsigned i = 0u; i < tail_count; ++i)
            clock->timing[14u + i] = tail[i];
        clock->timing[fading_out ? 21u : 17u].cycles += !finished;
        count = 14u + tail_count;
    }
    clock->span.cpu = cpu;
    clock->span.bank = 0x800000u;
    clock->span.timing = clock->timing;
    clock->span.count = count;
}

static bool ScreenFadeClockSupported(CpuState *cpu, ScreenFadeClock *clock) {
    if (!NmiDisplayCpuReady(cpu) ||
        cpu->m_flag != 1u || cpu->x_flag > 1u ||
        cpu->S < 0x1f00u || cpu->S > 0x1ff3u || cpu->host_return_valid != 2u ||
        !Lufia2DecompFramePairedCallReady(cpu, 0x8086c1u) ||
        !NmiDisplayClockReady(cpu, SCREEN_FADE_CLOCK_RESERVE) ||
        g_snes->dma->hdmaPendingInit ||
        !NmiDisplayBusReady(0x0703u))
        return false;
    if (!NmiDisplayDmaIdle())
        return false;
    PrepareScreenFadeClock(clock, cpu);
    const unsigned return_budget = cpu_region_speed(0x808702u) + 2u * 8u + 3u * 6u + 40u;
    const unsigned budget = Lufia2FixedSpanRawBudget(&clock->span, return_budget, 8u);
    assert(budget < SCREEN_FADE_CLOCK_RESERVE);
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : LUFIA2_SCANLINE_CLOCKS;
    if ((unsigned)g_snes->hPos + budget >= fence)
        return false;
    if (!NmiDisplayDeadlineFits(cpu, budget))
        return false;
    return Lufia2RuntimeRefreshAligned(cpu) &&
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_STEPS)
        Lufia2DecompFrameRangeAllows(0x8086c1u, 0x808703u, Lufia2ScreenFadeClockHookOwned);
#elif defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_REQUEST)
        Lufia2DecompFrameRangeAllows(0x8086c1u, 0x808703u, Lufia2ScreenFadeRequestHookOwned);
#else
        Lufia2DecompFrameRangeQuiet(0x8086c1u, 0x808703u);
#endif
}

RecompReturn Lufia2TimedScreenFade(CpuState *cpu) {
    ScreenFadeClock clock = {0};
    if (!ScreenFadeClockSupported(cpu, &clock)) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0x86c1u;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    const Lufia2Memory memory = {Lufia2NmiClockRead, Lufia2NmiClockWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2ScreenFade(&memory, &state);
    Lufia2NmiClockBeginOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x808702u);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

enum { NMI_SCROLL_MAX_OPCODES = 100u, NMI_SCROLL_CLOCK_RESERVE = 4096u };

typedef struct NmiScrollClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[NMI_SCROLL_MAX_OPCODES];
} NmiScrollClock;

static void PrepareNmiScrollClock(NmiScrollClock *clock, CpuState *cpu,
                                 bool tilemaps_only) {
    static const FixedSpanOpcode tilemaps[] = {
        {0x87fcu, 2u, 3u, 1u}, {0x87feu, 2u, 2u, 0u},
        {0x8800u, 2u, 3u, 0u}, {0x880du, 2u, 2u, 0u},
        {0x880fu, 2u, 3u, 0u}, {0x881cu, 2u, 2u, 0u},
        {0x881eu, 2u, 3u, 0u}, {0x8829u, 2u, 2u, 0u},
        {0x882bu, 2u, 5u, 2u}
    };
    unsigned count = 0u;
    if (!tilemaps_only) {
        static const FixedSpanOpcode setup[] = {
            {0x87a7u, 1u, 3u, 1u}, {0x87a8u, 2u, 3u, 0u},
            {0x87aau, 2u, 3u, 0u}, {0x87acu, 3u, 3u, 0u},
            {0x87afu, 3u, 3u, 0u}
        };
        static const FixedSpanOpcode scroll_pair[] = {
            {0x87b2u, 3u, 4u, 1u}, {0x87b5u, 2u, 4u, 1u},
            {0x87b7u, 3u, 4u, 1u}, {0x87bau, 2u, 4u, 1u},
            {0x87bcu, 1u, 2u, 0u}, {0x87bdu, 1u, 2u, 0u},
            {0x87beu, 1u, 2u, 0u}, {0x87bfu, 3u, 3u, 0u},
            {0x87c2u, 2u, 3u, 0u}
        };
        for (unsigned i = 0u; i < 5u; ++i)
            clock->timing[count++] = setup[i];
        for (unsigned scroll = 0u; scroll < 8u; ++scroll)
            for (unsigned i = 0u; i < 9u; ++i)
                clock->timing[count++] = scroll_pair[i];
        --clock->timing[count - 1u].cycles;
        for (unsigned request = 0u; request < 4u; ++request) {
            const uint16_t pc = (uint16_t)(0x87c4u + request * 11u);
            clock->timing[count++] = (FixedSpanOpcode){pc, 2u, 3u, 1u};
            clock->timing[count++] = (FixedSpanOpcode){pc + 2u, 2u, 3u, 0u};
        }
        clock->timing[count++] = (FixedSpanOpcode){0x87f0u, 3u, 6u, 2u};
    }
    for (unsigned i = 0u; i < 9u; ++i)
        clock->timing[count++] = tilemaps[i];
    if (!tilemaps_only) {
        clock->timing[count++] = (FixedSpanOpcode){0x882du, 1u, 6u, 2u};
        clock->timing[count++] = (FixedSpanOpcode){0x87f3u, 2u, 3u, 1u};
        const bool enable_hdma = cpu->ram[0x81u] != 0u;
        clock->timing[count++] = (FixedSpanOpcode){0x87f5u, 2u,
            (uint8_t)(enable_hdma ? 2u : 3u), 0u};
        if (enable_hdma)
            clock->timing[count++] = (FixedSpanOpcode){0x87f7u, 3u, 4u, 1u};
        clock->timing[count++] = (FixedSpanOpcode){0x87fau, 1u, 4u, 1u};
    }
    assert(count <= NMI_SCROLL_MAX_OPCODES);
    clock->span.cpu = cpu;
    clock->span.bank = 0x800000u;
    clock->span.timing = clock->timing;
    clock->span.count = count;
}

static bool NmiScrollBodyHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_STEPS)
    if (Lufia2NmiTilemapStepHookOwned(pc, hook))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FRONTS)
    if (Lufia2NmiScrollFrontHookOwned(pc, hook))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_PAIRS) && defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK) && defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
    return Lufia2NmiScrollPairHookOwned(pc, hook);
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}

static bool NmiScrollRangeQuiet(uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_STEPS) || defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FRONTS) || \
    (defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_PAIRS) && defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK) && defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK))
    return Lufia2DecompFrameRangeAllows(entry, 0x80882eu, NmiScrollBodyHookOwned);
#else
    return Lufia2DecompFrameRangeQuiet(entry, 0x80882eu);
#endif
}

static bool NmiScrollClockSupported(CpuState *cpu, bool tilemaps_only,
                                   NmiScrollClock *clock) {
    const uint32_t entry = tilemaps_only ? 0x8087fcu : 0x8087a7u;
    if (!NmiDisplayCpuReady(cpu) ||
        cpu->m_flag > 1u || cpu->x_flag > 1u ||
        (tilemaps_only && (cpu->m_flag != 1u || cpu->x_flag)) ||
        cpu->S < 0x1f04u || cpu->S > 0x1ff3u || cpu->host_return_valid != 2u ||
        !Lufia2DecompFramePairedCallReady(cpu, entry) ||
        !NmiDisplayClockReady(cpu, NMI_SCROLL_CLOCK_RESERVE) ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit ||
        !NmiDisplayBusReady(0x082eu))
        return false;
    if (!NmiDisplayDmaIdle())
        return false;
    if (cpu->ram[0x74u] & 0xfcu)
        return false;
    if (!tilemaps_only)
        for (unsigned request = 0u; request < 4u; ++request)
            if (cpu->ram[0x75u + request])
                return false;
    PrepareNmiScrollClock(clock, cpu, tilemaps_only);
    const uint32_t return_pc = tilemaps_only ? 0x80882du : 0x8087fbu;
    const unsigned return_budget = cpu_region_speed(return_pc) + 2u * 8u + 3u * 6u +
        (tilemaps_only ? 40u : 120u);
    const unsigned budget = Lufia2FixedSpanRawBudget(&clock->span, return_budget, 8u);
    assert(budget < NMI_SCROLL_CLOCK_RESERVE);
    if (Lufia2ClocksUntilBlankEdge() < budget)
        return false;
    if (!NmiDisplayDeadlineFits(cpu, budget))
        return false;
    return Lufia2RuntimeRefreshAligned(cpu) &&
        NmiScrollRangeQuiet(entry);
}

RecompReturn Lufia2TimedNmiScroll(CpuState *cpu, bool tilemaps_only) {
    const uint32_t entry = tilemaps_only ? 0x8087fcu : 0x8087a7u;
    NmiScrollClock clock = {0};
    if (!NmiScrollClockSupported(cpu, tilemaps_only, &clock)) {
        const uint32_t original = (uint32_t)cpu->PB << 16 | (entry & 0xffffu);
        return interp_tier_dispatch_tail(cpu, original, original, cpu->S, cpu->host_return_valid);
    }
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    const Lufia2Memory memory = {Lufia2NmiClockRead, Lufia2NmiClockWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = tilemaps_only
        ? Lufia2NmiTilemapUploads(&memory, &state)
        : Lufia2NmiScrollAndUploads(&memory, &state);
    Lufia2NmiClockBeginOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED &&
        result.pc == (tilemaps_only ? 0x80882du : 0x8087fbu));
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
