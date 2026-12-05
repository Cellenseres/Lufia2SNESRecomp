#include "staged_gold_timing.h"

#include "lufia2/system.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_STAGED_GOLD_API)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"

static const FixedSpanOpcode staged_gold_add[] = {
    {0xf577u, 2u, 3u, 0u},
    {0xf579u, 3u, 5u, 2u},
    {0xf57cu, 1u, 2u, 0u},
    {0xf57du, 3u, 5u, 2u},
    {0xf580u, 3u, 5u, 2u},
    {0xf583u, 2u, 3u, 0u},
    {0xf585u, 3u, 4u, 1u},
    {0xf588u, 3u, 4u, 1u},
    {0xf58bu, 2u, 3u, 0u},
    {0xf597u, 3u, 4u, 1u},
};

static const FixedSpanOpcode staged_gold_add_clamp[] = {
    {0xf577u, 2u, 3u, 0u},
    {0xf579u, 3u, 5u, 2u},
    {0xf57cu, 1u, 2u, 0u},
    {0xf57du, 3u, 5u, 2u},
    {0xf580u, 3u, 5u, 2u},
    {0xf583u, 2u, 3u, 0u},
    {0xf585u, 3u, 4u, 1u},
    {0xf588u, 3u, 4u, 1u},
    {0xf58bu, 2u, 2u, 0u},
    {0xf58du, 2u, 3u, 0u},
    {0xf58fu, 3u, 3u, 0u},
    {0xf592u, 3u, 5u, 2u},
    {0xf595u, 2u, 3u, 0u},
    {0xf597u, 3u, 4u, 1u},
};

static const FixedSpanOpcode staged_gold_subtract[] = {
    {0xf59bu, 2u, 3u, 0u},
    {0xf59du, 3u, 5u, 2u},
    {0xf5a0u, 1u, 2u, 0u},
    {0xf5a1u, 3u, 5u, 2u},
    {0xf5a4u, 3u, 5u, 2u},
    {0xf5a7u, 2u, 3u, 0u},
    {0xf5a9u, 3u, 4u, 1u},
    {0xf5acu, 3u, 4u, 1u},
    {0xf5afu, 2u, 3u, 0u},
    {0xf5b9u, 3u, 4u, 1u},
};

static const FixedSpanOpcode staged_gold_subtract_clamp[] = {
    {0xf59bu, 2u, 3u, 0u},
    {0xf59du, 3u, 5u, 2u},
    {0xf5a0u, 1u, 2u, 0u},
    {0xf5a1u, 3u, 5u, 2u},
    {0xf5a4u, 3u, 5u, 2u},
    {0xf5a7u, 2u, 3u, 0u},
    {0xf5a9u, 3u, 4u, 1u},
    {0xf5acu, 3u, 4u, 1u},
    {0xf5afu, 2u, 2u, 0u},
    {0xf5b1u, 2u, 3u, 0u},
    {0xf5b3u, 1u, 2u, 0u},
    {0xf5b4u, 3u, 5u, 2u},
    {0xf5b7u, 2u, 3u, 0u},
    {0xf5b9u, 3u, 4u, 1u},
};

static bool StagedGoldClockSupported(const CpuState *cpu, uint32_t entry) {
    const unsigned budget = 2048u;
    if (cpu->_flag_D || !cpu->m_flag || cpu->x_flag ||
        cpu->host_return_valid != 3u || cpu->S < 0x1f20u ||
        !(cpu->DB == 0x7eu || cpu->DB == 0x7fu || (cpu->DB & 0x7fu) < 0x40u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false, LUFIA2_SCANLINE_CLOCKS - 1u, budget) ||
        !Lufia2DecompFrameRangeQuiet(entry, entry == 0x81f577u ? 0x81f59bu : 0x81f5bdu))
        return false;
    return (g_snes->vPos >= 225u || g_snes->hdmaBeamOff) &&
        Lufia2ClocksUntilBlankEdge() > budget && Lufia2RuntimeRefreshAligned(cpu);
}


static uint32_t ReadStagedGold24(const uint8_t *bytes) {
    return bytes[0] | (uint32_t)bytes[1] << 8u | (uint32_t)bytes[2] << 16u;
}

RecompReturn Lufia2TimedStagedGold(CpuState *cpu, bool add) {
    const uint32_t entry = add ? 0x81f577u : 0x81f59bu;
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (!StagedGoldClockSupported(cpu, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const uint8_t *ram = cpu->ram + (cpu->DB == 0x7fu ? 0x10000u : 0u);
    const uint32_t gold = ReadStagedGold24(ram + 0x0a8au);
    const uint32_t amount = ReadStagedGold24(ram + 0x09f2u);
    const bool clamp = add ? gold + amount > 0xffffffu : gold < amount;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
#define STAGED_GOLD_PLAN(name) do { \
    clock.timing = staged_gold_##name; \
    clock.count = sizeof staged_gold_##name / sizeof staged_gold_##name[0]; \
} while (0)
    if (add) {
        if (clamp) STAGED_GOLD_PLAN(add_clamp);
        else STAGED_GOLD_PLAN(add);
    } else {
        if (clamp) STAGED_GOLD_PLAN(subtract_clamp);
        else STAGED_GOLD_PLAN(subtract);
    }
#undef STAGED_GOLD_PLAN
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = add
        ? Lufia2GoldAddStagedAmount(&memory, &state)
        : Lufia2GoldSubtractStagedAmount(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
}
#endif
