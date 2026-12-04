#include "world_window_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "bridge_call_frame.h"
#include "common_rtl.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"
#if defined(LUFIA2_HAVE_NATIVE_WORLD_PALETTE)
#include "lufia2/world_scene_timed_windows.h"
#endif

typedef struct WorldWindowClock WorldWindowClock;
typedef bool (*PrepareWorldWindowSpan)(WorldWindowClock *, uint32_t);

struct WorldWindowClock {
    FixedSpanClock span;
    FixedSpanOpcode *timing;
    unsigned capacity;
    ActorPushedCall call;
    PrepareWorldWindowSpan prepare;
    uint32_t next;
    bool returning;
};

static void ResetWorldWindowSpan(WorldWindowClock *clock, uint32_t pc) {
    clock->span = (FixedSpanClock){
        .cpu = clock->call.cpu, .bank = 0x860000u, .timing = clock->timing
    };
    clock->next = pc;
    clock->returning = false;
}

static void WorldWindowOpcode(WorldWindowClock *clock, uint16_t pc,
    uint8_t fetched, uint8_t cycles, uint8_t data_bytes) {
    assert(clock->span.count < clock->capacity);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){pc, fetched, cycles, data_bytes};
}

static void WorldWindowCall(WorldWindowClock *clock, uint16_t pc) {
    WorldWindowOpcode(clock, pc, 3u, 6u, 2u);
}

static bool WorldWindowRegistersSupported(const CpuState *cpu) {
    return cpu->ram && cpu->PB == 0x86u && !cpu->emulation && cpu->m_flag == 1u &&
        !cpu->x_flag && !cpu->D && !cpu->_flag_D && cpu->DB == 0x86u &&
        cpu->S >= 0x1f20u && cpu->S <= 0x1ffcu;
}

static bool WorldWindowTimingSupported(const WorldWindowClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    if (!WorldWindowRegistersSupported(cpu) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    unsigned budget = clock->returning
        ? cpu_region_speed(clock->next) + 2u * 8u + 3u * 6u : 0u;
    budget = Lufia2FixedSpanBudgetWithRefresh(&clock->span, budget);
    if (!budget || cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x860000u, 0x1ffcu, true, LUFIA2_SCANLINE_CLOCKS - 1u, budget))
        return false;
    if (g_snes->vPos < 225u) {
        if (!g_snes->hdmaBeamOff ||
            (225u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget)
            return false;
    } else if (g_snes->vPos >= 262u ||
               (262u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget) {
        return false;
    }
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareWorldWindowClock(WorldWindowClock *clock, uint32_t pc) {
    ResetWorldWindowSpan(clock, pc);
    if (!WorldWindowRegistersSupported(clock->call.cpu))
        return false;
    switch (pc) {
    case 0x86b0bau:
    case 0x86b0c8u:
    case 0x86b0cfu:
    case 0x86b0d6u:
    case 0x86b0ddu:
    case 0x86b0e4u:
        WorldWindowOpcode(clock, (uint16_t)pc, 3u, 3u, 0u);
        WorldWindowOpcode(clock, (uint16_t)(pc + 3u), 2u, 2u, 0u);
        if (pc != 0x86b0bau)
            WorldWindowOpcode(clock, (uint16_t)(pc + 5u), 2u, 3u, 0u);
        WorldWindowCall(clock, 0xb0bfu);
        break;
    case 0x86b0c2u:
        WorldWindowOpcode(clock, 0xb0c2u, 2u, 2u, 0u);
        WorldWindowCall(clock, 0xb0c4u);
        break;
    case 0x86b0ebu:
        WorldWindowOpcode(clock, 0xb0ebu, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb0eeu, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb0f1u, 2u, 5u, 2u);
        WorldWindowOpcode(clock, 0xb0f3u, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb0f6u, 2u, 5u, 2u);
        WorldWindowOpcode(clock, 0xb0f8u, 2u, 2u, 0u);
        WorldWindowOpcode(clock, 0xb0fau, 2u, 4u, 1u);
        WorldWindowOpcode(clock, 0xb0fcu, 2u, 2u, 0u);
        WorldWindowOpcode(clock, 0xb0feu, 2u, 4u, 1u);
        WorldWindowOpcode(clock, 0xb100u, 2u, 2u, 0u);
        WorldWindowCall(clock, 0xb102u);
        break;
    case 0x86b264u:
    case 0x86b272u:
    case 0x86b277u:
        WorldWindowOpcode(clock, (uint16_t)pc, 3u, 3u, 0u);
        if (pc != 0x86b264u)
            WorldWindowOpcode(clock, (uint16_t)(pc + 3u), 2u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb267u, 2u, 2u, 0u);
        WorldWindowCall(clock, 0xb269u);
        break;
    case 0x86b26cu:
        WorldWindowOpcode(clock, 0xb26cu, 2u, 2u, 0u);
        WorldWindowCall(clock, 0xb26eu);
        break;
    case 0x86b2bbu:
        WorldWindowOpcode(clock, 0xb2bbu, 2u, 3u, 1u);
        WorldWindowOpcode(clock, 0xb2bdu, 3u, 3u, 0u);
        WorldWindowCall(clock, 0xb2c0u);
        break;
    case 0x86b2c3u:
    case 0x86b2c9u:
    case 0x86b2cfu:
    case 0x86b2d5u:
    case 0x86b2dbu:
        WorldWindowOpcode(clock, (uint16_t)pc, 3u, 3u, 0u);
        WorldWindowCall(clock, (uint16_t)(pc + 3u));
        break;
    case 0x86b2e1u:
        WorldWindowOpcode(clock, 0xb2e1u, 2u, 2u, 0u);
        WorldWindowCall(clock, 0xb2e3u);
        break;
    case 0x86bfebu:
    case 0x86c02cu:
        WorldWindowOpcode(clock, (uint16_t)pc, 3u, 6u, 2u);
        WorldWindowOpcode(clock, (uint16_t)(pc + 3u), 3u, 6u, 2u);
        WorldWindowCall(clock, (uint16_t)(pc + 6u));
        break;
    case 0x86c036u:
        WorldWindowOpcode(clock, 0xc036u, 2u, 2u, 0u);
        WorldWindowOpcode(clock, 0xc038u, 4u, 8u, 3u);
        break;
    case 0x86c03cu:
        WorldWindowOpcode(clock, 0xc03cu, 4u, 8u, 3u);
        break;
    case 0x86b0c7u:
    case 0x86b105u:
    case 0x86b271u:
    case 0x86b2e6u:
    case 0x86bff4u:
    case 0x86c035u:
    case 0x86c040u:
        clock->returning = true;
        break;
    default:
        return false;
    }
    return WorldWindowTimingSupported(clock);
}

#if defined(LUFIA2_HAVE_NATIVE_WORLD_PALETTE)
static void WorldPaletteMove(WorldWindowClock *clock, uint16_t pc, unsigned length) {
    for (unsigned byte = 0u; byte < length; ++byte)
        WorldWindowOpcode(clock, pc, 3u, 7u, 2u);
}

static bool PrepareWorldPalette(WorldWindowClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    ResetWorldWindowSpan(clock, pc);
    if (!cpu->ram || !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x140000u ||
        cpu->PB != 0x86u || cpu->emulation || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->D || cpu->_flag_D || cpu->S < 0x1f10u || cpu->S > 0x1ffcu ||
        cpu->host_return_valid != 2u || cpu->DB != 0x86u)
        return false;
    switch (pc) {
    case 0x86b2f7u:
        WorldWindowCall(clock, 0xb2f7u);
        break;
    case 0x86b2fau:
        WorldWindowOpcode(clock, 0xb2fau, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb2fdu, 2u, 2u, 0u);
        WorldWindowCall(clock, 0xb2ffu);
        break;
    case 0x86b302u:
        WorldWindowOpcode(clock, 0xb302u, 2u, 2u, 0u);
        WorldWindowOpcode(clock, 0xb304u, 2u, 3u, 1u);
        WorldWindowCall(clock, 0xb306u);
        break;
    case 0x86b309u:
        WorldWindowOpcode(clock, 0xb309u, 2u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb30bu, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb30eu, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb311u, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb314u, 1u, 3u, 1u);
        WorldPaletteMove(clock, 0xb315u, 224u);
        WorldWindowOpcode(clock, 0xb318u, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb31bu, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb31eu, 3u, 3u, 0u);
        WorldPaletteMove(clock, 0xb321u, 256u);
        WorldWindowOpcode(clock, 0xb324u, 1u, 4u, 1u);
        WorldWindowOpcode(clock, 0xb325u, 2u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb327u, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb32au, 3u, 5u, 2u);
        WorldWindowOpcode(clock, 0xb32du, 2u, 2u, 0u);
        WorldWindowOpcode(clock, 0xb32fu, 3u, 4u, 1u);
        WorldWindowOpcode(clock, 0xb332u, 2u, 2u, 0u);
        WorldWindowOpcode(clock, 0xb334u, 3u, 4u, 1u);
        WorldWindowOpcode(clock, 0xb337u, 3u, 3u, 0u);
        WorldWindowOpcode(clock, 0xb33au, 3u, 5u, 2u);
        WorldWindowCall(clock, 0xb33du);
        break;
    case 0x86b340u:
        WorldWindowOpcode(clock, 0xb340u, 2u, 2u, 0u);
        WorldWindowOpcode(clock, 0xb342u, 3u, 4u, 1u);
        WorldWindowOpcode(clock, 0xb345u, 2u, 2u, 0u);
        WorldWindowOpcode(clock, 0xb347u, 3u, 4u, 1u);
        WorldWindowOpcode(clock, 0xb34au, 2u, 2u, 0u);
        WorldWindowCall(clock, 0xb34cu);
        break;
    case 0x86b34fu:
        clock->returning = true;
        break;
    default:
        return false;
    }
    const unsigned return_master = clock->returning ? cpu_region_speed(pc) + 2u * 8u + 3u * 6u : 0u;
    return cpu->coprocessor_master_cycles == cpu->master_cycles &&
        Lufia2FixedSpanFitsOutsideHdma(&clock->span, return_master);
}

#endif

static uint8_t WorldWindowChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    WorldWindowClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (clock->prepare(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing,
        clock->call.frame.entry_s, clock->call.frame.hrv) + 1);
    return 0u;
}

static RecompReturn RunWorldWindowSpan(CpuState *cpu, uint32_t entry,
    Lufia2WorldWindowRoutine run, PrepareWorldWindowSpan prepare,
    FixedSpanOpcode *timing, unsigned capacity) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    WorldWindowClock clock = {
        .timing = timing, .capacity = capacity,
        .call = {cpu, frame, RECOMP_RETURN_NORMAL}, .prepare = prepare
    };
    if (cpu->host_return_valid != 2u || !prepare(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);

    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, WorldWindowChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.returning && clock.next == result.pc &&
        clock.span.index == clock.span.count && !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

RecompReturn Lufia2TimedWorldWindow(CpuState *cpu, uint32_t entry, Lufia2WorldWindowRoutine run) {
    FixedSpanOpcode timing[24];
    return RunWorldWindowSpan(cpu, entry, run, PrepareWorldWindowClock,
        timing, sizeof timing / sizeof timing[0]);
}

#if defined(LUFIA2_HAVE_NATIVE_WORLD_PALETTE)
RecompReturn Lufia2TimedWorldPalette(CpuState *cpu) {
    FixedSpanOpcode timing[544];
    return RunWorldWindowSpan(cpu, 0x86b2f7u, Lufia2WorldMapInstallSceneWindowPalette,
        PrepareWorldPalette, timing, sizeof timing / sizeof timing[0]);
}
#endif
#endif
