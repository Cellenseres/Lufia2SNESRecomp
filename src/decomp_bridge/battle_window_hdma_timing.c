#include "battle_window_hdma_timing.h"

#include "lufia2/battle.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_BATTLE_WINDOW_HDMA_API)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"

static const FixedSpanOpcode window_hdma_initialize[] = {
    {0xaa7fu, 2u, 2u, 0u},
    {0xaa81u, 3u, 4u, 1u},
    {0xaa84u, 2u, 2u, 0u},
    {0xaa86u, 3u, 4u, 1u},
    {0xaa89u, 3u, 3u, 0u},
    {0xaa8cu, 3u, 5u, 2u},
    {0xaa8fu, 2u, 2u, 0u},
    {0xaa91u, 3u, 4u, 1u},
    {0xaa94u, 2u, 2u, 0u},
    {0xaa96u, 3u, 4u, 1u},
    {0xaa99u, 1u, 2u, 0u},
    {0xaa9au, 4u, 5u, 1u},
    {0xaa9eu, 4u, 5u, 1u},
    {0xaaa2u, 4u, 5u, 1u},
    {0xaaa6u, 4u, 5u, 1u},
    {0xaaaau, 2u, 2u, 0u},
    {0xaaacu, 3u, 4u, 1u},
    {0xaaafu, 2u, 2u, 0u},
    {0xaab1u, 3u, 4u, 1u},
    {0xaab4u, 2u, 2u, 0u},
    {0xaab6u, 3u, 4u, 1u},
    {0xaab9u, 2u, 2u, 0u},
    {0xaabbu, 3u, 4u, 1u},
    {0xaabeu, 2u, 2u, 0u},
    {0xaac0u, 2u, 5u, 2u},
};

static const FixedSpanOpcode window_hdma_restore[] = {
    {0xaac3u, 2u, 2u, 0u},
    {0xaac5u, 3u, 4u, 1u},
    {0xaac8u, 2u, 2u, 0u},
    {0xaacau, 3u, 4u, 1u},
    {0xaacdu, 2u, 2u, 0u},
    {0xaacfu, 3u, 4u, 1u},
    {0xaad2u, 2u, 2u, 0u},
    {0xaad4u, 3u, 4u, 1u},
    {0xaad7u, 2u, 2u, 0u},
    {0xaad9u, 2u, 5u, 2u},
};

static bool WindowHdmaClockSupported(const CpuState *cpu, uint32_t entry) {
    const unsigned budget = 2048u;
    if (cpu->D || cpu->_flag_D || !cpu->m_flag || cpu->x_flag ||
        cpu->host_return_valid != 3u || cpu->S < 0x1f20u ||
        !(cpu->DB == 0x7eu || cpu->DB == 0x7fu || (cpu->DB & 0x7fu) < 0x40u) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false, LUFIA2_SCANLINE_CLOCKS - 1u, budget) ||
        !Lufia2DecompFrameRangeQuiet(entry, entry == 0x85aa7fu ? 0x85aac3u : 0x85aadcu))
        return false;
    return (g_snes->vPos >= 225u || g_snes->hdmaBeamOff) &&
        Lufia2ClocksUntilBlankEdge() > budget && Lufia2RuntimeRefreshAligned(cpu);
}

RecompReturn Lufia2TimedWindowHdma(CpuState *cpu, bool restore) {
    const uint32_t entry = restore ? 0x85aac3u : 0x85aa7fu;
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (!WindowHdmaClockSupported(cpu, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    FixedSpanClock clock = {
        .cpu = cpu,
        .bank = 0x850000u,
        .timing = restore ? window_hdma_restore : window_hdma_initialize,
        .count = restore ? sizeof window_hdma_restore / sizeof window_hdma_restore[0]
                         : sizeof window_hdma_initialize / sizeof window_hdma_initialize[0],
    };
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = restore ? Lufia2BattleRestoreWindowCompositing(&memory, &state)
                                                : Lufia2BattleInitializeWindowHdma(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
}
#endif
