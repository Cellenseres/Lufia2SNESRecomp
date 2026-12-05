#include "text_scene_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"
#include "lufia2/text.h"

typedef Lufia2ExecutionResult (*TextSceneRoutine)(const Lufia2Memory *, Lufia2CpuState *,
    Lufia2PushedChildCall, void *);

enum { TEXT_SCENE_CLOCK_CAPACITY = 48u };

typedef struct TextSceneClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[TEXT_SCENE_CLOCK_CAPACITY];
    ActorPushedCall call;
    bool complete;
} TextSceneClock;

static void TextSceneOpcode(TextSceneClock *clock, unsigned pc,
                             unsigned fetched, unsigned cycles, unsigned data) {
    assert(clock->span.count < TEXT_SCENE_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){(uint16_t)pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

static bool TextSceneDataByte(const CpuState *cpu, uint16_t address, uint8_t *value) {
    if (Lufia2BridgeSystemBank(cpu->DB) || cpu->DB == 0x7eu || cpu->DB == 0x7fu) {
        const unsigned offset = cpu->DB == 0x7fu ? 0x10000u : 0u;
        *value = cpu->ram[offset + address];
        return true;
    }
    if (cpu->DB < 0xc0u || cpu->DB >= 0xd0u)
        return false;
    const unsigned offset = (cpu->DB & 0x7fu) * 0x8000u + (address & 0x7fffu);
    if (offset >= g_snes->cart->romSize)
        return false;
    *value = g_snes->cart->rom[offset];
    return true;
}

static bool TextSceneWindow(const TextSceneClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    return cpu->coprocessor_master_cycles == cpu->master_cycles &&
        Lufia2FixedSpanFitsOutsideHdma(&clock->span, 0u);
}

static bool PrepareTextSceneClock(TextSceneClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x800000u;
    clock->span.timing = clock->timing;
    clock->complete = false;
    if (!cpu->ram || !g_snes || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || !g_snes->cart->rom ||
        cpu->PB != 0x80u || cpu->emulation || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->S < 0x1f10u || cpu->S > 0x1ffcu ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u))
        return false;
    uint8_t reload;
    if (!TextSceneDataByte(cpu, 0x05b3u, &reload))
        return false;
    switch (pc) {
    case 0x809d3eu:
        TextSceneOpcode(clock, 0x9d3eu, 2u, 2u, 0u);
        TextSceneOpcode(clock, 0x9d40u, 3u, 4u, 1u);
        TextSceneOpcode(clock, 0x9d43u, 3u, 6u, 2u);
        break;
    case 0x809d46u:
        TextSceneOpcode(clock, 0x9d46u, 3u, 6u, 2u);
        break;
    case 0x809d49u:
        TextSceneOpcode(clock, 0x9d49u, 3u, 4u, 0u);
        clock->complete = true;
        break;
    case 0x80bc3du:
        TextSceneOpcode(clock, 0xbc3du, 3u, 4u, 1u);
        TextSceneOpcode(clock, 0xbc40u, 2u, 2u, 0u);
        TextSceneOpcode(clock, 0xbc42u, 2u, reload & 0x10u ? 3u : 2u, 0u);
        TextSceneOpcode(clock, reload & 0x10u ? 0xbc4cu : 0xbc44u, 3u, 6u, 2u);
        break;
    case 0x80bc47u:
        TextSceneOpcode(clock, 0xbc47u, 2u, 5u, 2u);
        TextSceneOpcode(clock, 0xbc49u, 3u, 4u, 0u);
        clock->complete = true;
        break;
    case 0x80bc4fu:
        TextSceneOpcode(clock, 0xbc4fu, 3u, 6u, 2u);
        break;
    case 0x80bc52u:
        TextSceneOpcode(clock, 0xbc52u, 3u, 4u, 0u);
        clock->complete = true;
        break;
    case 0x80bcbcu:
        TextSceneOpcode(clock, 0xbcbcu, 3u, 6u, 2u);
        break;
    case 0x80bcbfu:
        TextSceneOpcode(clock, 0xbcbfu, 3u, 4u, 1u);
        TextSceneOpcode(clock, 0xbcc2u, 2u, 2u, 0u);
        TextSceneOpcode(clock, 0xbcc4u, 2u, cpu->A & 2u ? 2u : 3u, 0u);
        if (!(cpu->A & 2u)) {
            TextSceneOpcode(clock, 0xbce1u, 3u, 4u, 0u);
            clock->complete = true;
            break;
        }
        TextSceneOpcode(clock, 0xbcc6u, 2u, 3u, 0u);
        TextSceneOpcode(clock, 0xbcc8u, 1u, 4u, 2u);
        TextSceneOpcode(clock, 0xbcc9u, 1u, 3u, 1u);
        TextSceneOpcode(clock, 0xbccau, 3u, 3u, 0u);
        TextSceneOpcode(clock, 0xbccdu, 3u, 3u, 0u);
        TextSceneOpcode(clock, 0xbcd0u, 3u, 3u, 0u);
        for (unsigned byte = 0u; byte < 32u; ++byte)
            TextSceneOpcode(clock, 0xbcd3u, 3u, 7u, 2u);
        TextSceneOpcode(clock, 0xbcd6u, 2u, 3u, 0u);
        TextSceneOpcode(clock, 0xbcd8u, 2u, 2u, 0u);
        TextSceneOpcode(clock, 0xbcdau, 2u, 3u, 1u);
        TextSceneOpcode(clock, 0xbcdcu, 3u, 6u, 2u);
        break;
    case 0x80bcdfu:
        TextSceneOpcode(clock, 0xbcdfu, 1u, 4u, 1u);
        TextSceneOpcode(clock, 0xbce0u, 1u, 5u, 2u);
        TextSceneOpcode(clock, 0xbce1u, 3u, 4u, 0u);
        clock->complete = true;
        break;
    default:
        return false;
    }
    return TextSceneWindow(clock);
}

static uint8_t TextSceneChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    TextSceneClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareTextSceneClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing,
        clock->call.frame.entry_s, clock->call.frame.hrv) + 1);
    return 0u;
}

RecompReturn Lufia2TimedTextScene(CpuState *cpu, uint32_t entry) {
    TextSceneRoutine run;
    switch (entry) {
    case 0x80bc3du:
        run = Lufia2TextPlaceNextSceneActor;
        break;
    case 0x80bcbcu:
        run = Lufia2TextSetWindowMode;
        break;
#if defined(LUFIA2_HAVE_NATIVE_TEXT_WINDOW_ENTRY)
    case 0x809d3eu:
        run = Lufia2TextOpenWindowWithServices;
        break;
#endif
    default:
        run = NULL;
        break;
    }
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    TextSceneClock clock = {0};
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!run || !PrepareTextSceneClock(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, TextSceneChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (clock.complete) {
        BeginFixedSpanOpcode(&clock.span);
        assert(result.pc == 0x809d00u && clock.complete &&
            clock.span.index == clock.span.count && !clock.span.remaining);
    }
    const uint32_t source = clock.complete
        ? 0x800000u | clock.timing[clock.span.count - 1u].pc : result.pc;
    return interp_tier_dispatch_tail(cpu, result.pc, source, frame.entry_s, frame.hrv);
}

#if defined(LUFIA2_TEXT_FREE_ACTOR_API)
static const FixedSpanOpcode text_free_slot_begin[] = {
    {0xc1c3u, 2u, 3u, 1u},
    {0xc1c5u, 3u, 3u, 0u},
};

static const FixedSpanOpcode text_free_slot_query_busy[] = {
    {0xc1c8u, 3u, 4u, 1u},
    {0xc1cbu, 2u, 2u, 0u},
    {0xc1cdu, 2u, 2u, 0u},
};

static const FixedSpanOpcode text_free_slot_query_found[] = {
    {0xc1c8u, 3u, 4u, 1u},
    {0xc1cbu, 2u, 2u, 0u},
    {0xc1cdu, 2u, 3u, 0u},
};

static const FixedSpanOpcode text_free_slot_busy_repeat[] = {
    {0xc1cfu, 1u, 2u, 0u},
    {0xc1d0u, 3u, 3u, 0u},
    {0xc1d3u, 2u, 3u, 0u},
};

static const FixedSpanOpcode text_free_slot_busy_last[] = {
    {0xc1cfu, 1u, 2u, 0u},
    {0xc1d0u, 3u, 3u, 0u},
    {0xc1d3u, 2u, 2u, 0u},
};

static const FixedSpanOpcode text_free_slot_found[] = {
    {0xc1d7u, 2u, 4u, 2u},
    {0xc1d9u, 4u, 8u, 3u},
};

static const FixedSpanOpcode text_free_slot_child[] = {
    {0x82d5u, 2u, 3u, 1u},
    {0x82d7u, 2u, 3u, 1u},
    {0x82d9u, 1u, 2u, 0u},
    {0x82dau, 2u, 3u, 1u},
    {0x82dcu, 2u, 3u, 1u},
    {0x82deu, 2u, 3u, 1u},
    {0x82e0u, 2u, 3u, 1u},
    {0x82e2u, 2u, 3u, 1u},
    {0x82e4u, 2u, 3u, 1u},
    {0x82e6u, 1u, 6u, 3u},
};

static const FixedSpanOpcode text_free_slot_success[] = {
    {0xc1ddu, 1u, 2u, 0u},
};

static const FixedSpanOpcode text_free_slot_full[] = {
    {0xc1d5u, 1u, 2u, 0u},
};

typedef enum TextFreeSlotPhase {
    TEXT_FREE_BEGIN, TEXT_FREE_QUERY, TEXT_FREE_BUSY, TEXT_FREE_FOUND,
    TEXT_FREE_CHILD, TEXT_FREE_RETURN, TEXT_FREE_DONE
} TextFreeSlotPhase;

typedef struct TextFreeSlotClock {
    FixedSpanClock span;
    TextFreeSlotPhase phase;
    unsigned slot;
    bool found;
} TextFreeSlotClock;

static void AdvanceTextFreeSlot(TextFreeSlotClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index < clock->span.count || clock->phase == TEXT_FREE_DONE)
            return;
#define TEXT_FREE_PLAN(name) do { \
    clock->span.timing = text_free_slot_##name; \
    clock->span.count = sizeof text_free_slot_##name / sizeof text_free_slot_##name[0]; \
} while (0)
        if (clock->phase == TEXT_FREE_BEGIN || clock->phase == TEXT_FREE_BUSY) {
            if (clock->phase == TEXT_FREE_BUSY && ++clock->slot == 40u) {
                clock->phase = TEXT_FREE_RETURN;
                TEXT_FREE_PLAN(full);
            } else {
                clock->phase = TEXT_FREE_QUERY;
                TEXT_FREE_PLAN(query_busy);
            }
        } else if (clock->phase == TEXT_FREE_QUERY) {
            if (clock->found) {
                clock->phase = TEXT_FREE_FOUND;
                TEXT_FREE_PLAN(found);
            } else {
                clock->phase = TEXT_FREE_BUSY;
                if (clock->slot == 39u) TEXT_FREE_PLAN(busy_last);
                else TEXT_FREE_PLAN(busy_repeat);
            }
        } else if (clock->phase == TEXT_FREE_FOUND) {
            clock->phase = TEXT_FREE_CHILD;
            clock->span.bank = 0x840000u;
            TEXT_FREE_PLAN(child);
        } else if (clock->phase == TEXT_FREE_CHILD) {
            clock->phase = TEXT_FREE_RETURN;
            clock->span.bank = 0x800000u;
            TEXT_FREE_PLAN(success);
        } else {
            clock->phase = TEXT_FREE_DONE;
            return;
        }
        clock->span.index = 0u;
#undef TEXT_FREE_PLAN
    }
}

static uint8_t TextFreeSlotRead(void *context, uint32_t address) {
    TextFreeSlotClock *clock = context;
    AdvanceTextFreeSlot(clock);
    const uint8_t value = FixedSpanRead(&clock->span, address);
    if (clock->phase == TEXT_FREE_QUERY) {
        clock->found = value == 0xffu;
        if (clock->found)
            clock->span.timing = text_free_slot_query_found;
    }
    return value;
}

static void TextFreeSlotWrite(void *context, uint32_t address, uint8_t value) {
    TextFreeSlotClock *clock = context;
    AdvanceTextFreeSlot(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static bool TextFreeSlotClockSupported(const CpuState *cpu) {
    const unsigned budget = 8192u;
    if (cpu->D || cpu->_flag_D || cpu->x_flag || cpu->host_return_valid != 2u ||
        cpu->S < 0x1f20u ||
        !(cpu->DB == 0x7eu || cpu->DB == 0x7fu || (cpu->DB & 0x7fu) < 0x40u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x80c1c3u,
            0x1ffcu, false, LUFIA2_SCANLINE_CLOCKS - 1u, budget) ||
        !Lufia2DecompFrameRangeQuiet(0x80c1c3u, 0x80c1dfu) ||
        !Lufia2DecompFrameRangeQuiet(0x8482d5u, 0x8482e7u))
        return false;
    return (g_snes->vPos >= 225u || g_snes->hdmaBeamOff) &&
        Lufia2ClocksUntilBlankEdge() > budget && Lufia2RuntimeRefreshAligned(cpu);
}

RecompReturn Lufia2TimedTextFreeSlot(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (!TextFreeSlotClockSupported(cpu))
        return Lufia2BridgeFallback(cpu, &frame, 0x80c1c3u);
    TextFreeSlotClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x800000u;
    clock.span.timing = text_free_slot_begin;
    clock.span.count = sizeof text_free_slot_begin / sizeof text_free_slot_begin[0];
    const Lufia2Memory memory = {TextFreeSlotRead, TextFreeSlotWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2TextFindFreeActorSlot(&memory, &state);
    AdvanceTextFreeSlot(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && clock.phase == TEXT_FREE_DONE);
    assert(!clock.span.remaining && clock.span.index == clock.span.count);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
#endif
