#include "special_menu_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_PALETTE_ENTRIES)
#include "bridge_call_frame.h"
#include "common_rtl.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"

enum { PALETTE_ENTRY_CLOCK_CAPACITY = 544u };

typedef struct PaletteEntryClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[PALETTE_ENTRY_CLOCK_CAPACITY];
    ActorPushedCall call;
    uint32_t return_pc;
} PaletteEntryClock;

static void PaletteEntryOpcode(PaletteEntryClock *clock, unsigned pc,
                                unsigned fetched, unsigned cycles, unsigned data) {
    assert(clock->span.count < PALETTE_ENTRY_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){(uint16_t)pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

static void PaletteEntryMove(PaletteEntryClock *clock, unsigned pc, unsigned length) {
    for (unsigned byte = 0u; byte < length; ++byte)
        PaletteEntryOpcode(clock, pc, 3u, 7u, 2u);
}

static bool PaletteEntryWindow(const PaletteEntryClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    const unsigned resume_master = clock->return_pc ? cpu_region_speed(clock->return_pc) + 34u : 0u;
    return cpu->coprocessor_master_cycles == cpu->master_cycles &&
        Lufia2FixedSpanFitsOutsideHdma(&clock->span, resume_master);
}

static bool PreparePaletteEntry(PaletteEntryClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const uint32_t bank = pc & 0xff0000u;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = bank;
    clock->span.timing = clock->timing;
    clock->return_pc = 0u;
    if (!cpu->ram || !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x140000u ||
        cpu->PB != bank >> 16 || cpu->emulation || cpu->m_flag > 1u ||
        cpu->x_flag || cpu->D || cpu->_flag_D || cpu->S < 0x1f10u || cpu->S > 0x1ffcu ||
        (cpu->host_return_valid != 2u && cpu->host_return_valid != 3u) ||
        (bank != 0x840000u || (cpu->DB != 0u && cpu->DB != 0x80u && cpu->DB != 0x7eu)))
        return false;
    const bool word = pc == 0x84a569u || pc == 0x84a565u || pc == 0x84b5b9u ||
        pc == 0x84b5cbu || pc == 0x84b5ceu || pc == 0x84b5d1u ||
        pc == 0x84b5d4u || pc == 0x84b5d7u;
    if (cpu->m_flag == word)
        return false;
    switch (pc) {
    case 0x84a529u:
        PaletteEntryOpcode(clock, 0xa529u, 1u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa52au, 1u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa52bu, 1u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xa52cu, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa52eu, 1u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xa52fu, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa532u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa535u, 3u, 3u, 0u);
        PaletteEntryMove(clock, 0xa538u, 256u);
        PaletteEntryOpcode(clock, 0xa53bu, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa53eu, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa541u, 3u, 3u, 0u);
        PaletteEntryMove(clock, 0xa544u, 256u);
        PaletteEntryOpcode(clock, 0xa547u, 1u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xa548u, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa54au, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xa54cu, 2u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xa54eu, 3u, 6u, 2u);
        break;
    case 0x84a551u:
        PaletteEntryOpcode(clock, 0xa551u, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa553u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa556u, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa558u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa55bu, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa55du, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa560u, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa562u, 3u, 6u, 2u);
        break;
    case 0x84a565u: {
        const bool narrow = (cpu->ram[cpu->S + 1u] & 0x10u) != 0u;
        PaletteEntryOpcode(clock, 0xa565u, 1u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xa566u, 1u, narrow ? 4u : 5u, narrow ? 1u : 2u);
        PaletteEntryOpcode(clock, 0xa567u, 1u, narrow ? 4u : 5u, narrow ? 1u : 2u);
        clock->return_pc = 0x84a568u;
        break;
    }
    case 0x84b57fu:
        PaletteEntryOpcode(clock, 0xb57fu, 1u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xb580u, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb582u, 1u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xb583u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb586u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb589u, 3u, 3u, 0u);
        PaletteEntryMove(clock, 0xb58cu, 256u);
        PaletteEntryOpcode(clock, 0xb58fu, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb592u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb595u, 3u, 3u, 0u);
        PaletteEntryMove(clock, 0xb598u, 256u);
        PaletteEntryOpcode(clock, 0xb59bu, 1u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xb59cu, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb59eu, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xb5a0u, 2u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xb5a2u, 3u, 6u, 2u);
        break;
    case 0x84b5a5u:
        PaletteEntryOpcode(clock, 0xb5a5u, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5a7u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5aau, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xb5acu, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5afu, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xb5b1u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5b4u, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xb5b6u, 3u, 6u, 2u);
        break;
    case 0x84b5b9u:
        PaletteEntryOpcode(clock, 0xb5b9u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5bcu, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xb5beu, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5c1u, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xb5c3u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5c6u, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xb5c8u, 3u, 6u, 2u);
        break;
    case 0x84b5cbu: case 0x84b5ceu: case 0x84b5d1u: case 0x84b5d4u:
    case 0x84b5f5u:
        PaletteEntryOpcode(clock, (uint16_t)pc, 3u, 6u, 2u);
        break;
    case 0x84b5d7u:
        PaletteEntryOpcode(clock, 0xb5d7u, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5d9u, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xb5dbu, 3u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xb5deu, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xb5e0u, 2u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xb5e2u, 3u, 6u, 2u);
        break;
    case 0x84b5e5u:
        PaletteEntryOpcode(clock, 0xb5e5u, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xb5e7u, 2u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xb5e9u, 2u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xb5ebu, 3u, 6u, 2u);
        break;
    case 0x84b5eeu:
        PaletteEntryOpcode(clock, 0xb5eeu, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xb5f0u, 2u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xb5f2u, 3u, 6u, 2u);
        break;
    case 0x84b5f8u:
        PaletteEntryOpcode(clock, 0xb5f8u, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5fau, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xb5fdu, 4u, 6u, 2u);
        PaletteEntryOpcode(clock, 0xb601u, 1u, 4u, 1u);
        clock->return_pc = 0x84b602u;
        break;
    case 0x84a569u:
        PaletteEntryOpcode(clock, 0xa569u, 1u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa56au, 1u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa56bu, 1u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xa56cu, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa56eu, 2u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa570u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa573u, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa575u, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xa577u, 2u, 3u, 1u);
        PaletteEntryOpcode(clock, 0xa579u, 4u, 8u, 3u);
        break;
    case 0x84a57du:
        PaletteEntryOpcode(clock, 0xa57du, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xa57fu, 3u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xa582u, 3u, 3u, 0u);
        PaletteEntryOpcode(clock, 0xa585u, 3u, 5u, 2u);
        PaletteEntryOpcode(clock, 0xa588u, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xa58au, 3u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xa58du, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa58fu, 3u, 5u, 2u);
        PaletteEntryOpcode(clock, 0xa592u, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xa594u, 3u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xa597u, 2u, 4u, 2u);
        PaletteEntryOpcode(clock, 0xa599u, 3u, 5u, 2u);
        PaletteEntryOpcode(clock, 0xa59cu, 2u, 2u, 0u);
        PaletteEntryOpcode(clock, 0xa59eu, 3u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xa5a1u, 3u, 6u, 2u);
        break;
    case 0x84a5a4u:
        PaletteEntryOpcode(clock, 0xa5a4u, 1u, 4u, 1u);
        PaletteEntryOpcode(clock, 0xa5a5u, 1u, 5u, 2u);
        PaletteEntryOpcode(clock, 0xa5a6u, 1u, 5u, 2u);
        clock->return_pc = 0x84a5a7u;
        break;
    default:
        return false;
    }
    return PaletteEntryWindow(clock);
}

static uint8_t ResumePalettePhase(PaletteEntryClock *clock, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size,
    bool (*prepare)(PaletteEntryClock *, uint32_t)) {
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (prepare(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing,
        clock->call.frame.entry_s, clock->call.frame.hrv) + 1);
    return 0u;
}

static uint8_t PaletteEntryChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    return ResumePalettePhase(context, state, target, site, frame_size, PreparePaletteEntry);
}

RecompReturn Lufia2TimedMenuPaletteEntry(CpuState *cpu, uint32_t entry,
                                            Lufia2TimedMenuRoutine run) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    PaletteEntryClock clock;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (cpu->host_return_valid != 2u || !PreparePaletteEntry(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, PaletteEntryChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.return_pc == result.pc && clock.span.index == clock.span.count && !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

#if defined(LUFIA2_HAVE_NATIVE_SPECIAL_RUN)
#include "lufia2/special_menu.h"

typedef struct SpecialRunPhase {
    uint16_t pc;
    uint16_t branch;
    uint16_t return_pc;
    unsigned count;
    const FixedSpanOpcode *opcodes;
} SpecialRunPhase;

static const FixedSpanOpcode special_run_a689[] = {
    {0xa689u, 2u, 3u, 0u},
    {0xa68bu, 2u, 3u, 0u},
    {0xa68du, 2u, 2u, 0u},
    {0xa68fu, 2u, 3u, 1u},
    {0xa691u, 2u, 2u, 0u},
    {0xa693u, 3u, 4u, 1u},
    {0xa696u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a699[] = {
    {0xa699u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a69c[] = {
    {0xa69cu, 2u, 3u, 1u},
    {0xa69eu, 2u, 2u, 0u},
};

static const FixedSpanOpcode special_run_a6a2[] = {
    {0xa6a2u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6a5[] = {
    {0xa6a5u, 2u, 3u, 0u},
    {0xa6f4u, 2u, 3u, 0u},
    {0xa6f6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6a7[] = {
    {0xa6a7u, 2u, 2u, 0u},
};

static const FixedSpanOpcode special_run_a6ab[] = {
    {0xa6abu, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6ae[] = {
    {0xa6aeu, 2u, 3u, 0u},
    {0xa6f4u, 2u, 3u, 0u},
    {0xa6f6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6b0[] = {
    {0xa6b0u, 2u, 2u, 0u},
};

static const FixedSpanOpcode special_run_a6b4[] = {
    {0xa6b4u, 2u, 3u, 1u},
    {0xa6b6u, 2u, 5u, 2u},
    {0xa6b8u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6bb[] = {
    {0xa6bbu, 2u, 3u, 0u},
    {0xa6f4u, 2u, 3u, 0u},
    {0xa6f6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6bd[] = {
    {0xa6bdu, 2u, 2u, 0u},
};

static const FixedSpanOpcode special_run_a6c1[] = {
    {0xa6c1u, 2u, 2u, 0u},
    {0xa6c3u, 2u, 3u, 1u},
    {0xa6c5u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6c8[] = {
    {0xa6c8u, 2u, 3u, 0u},
    {0xa6f4u, 2u, 3u, 0u},
    {0xa6f6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6ca[] = {
    {0xa6cau, 2u, 2u, 0u},
};

static const FixedSpanOpcode special_run_a6ce[] = {
    {0xa6ceu, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6d1[] = {
    {0xa6d1u, 2u, 3u, 0u},
    {0xa6f4u, 2u, 3u, 0u},
    {0xa6f6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6d3[] = {
    {0xa6d3u, 2u, 2u, 0u},
};

static const FixedSpanOpcode special_run_a6d7[] = {
    {0xa6d7u, 2u, 2u, 0u},
    {0xa6d9u, 2u, 3u, 1u},
    {0xa6dbu, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6de[] = {
    {0xa6deu, 2u, 3u, 0u},
    {0xa6f4u, 2u, 3u, 0u},
    {0xa6f6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6e0[] = {
    {0xa6e0u, 2u, 2u, 0u},
};

static const FixedSpanOpcode special_run_a6e4[] = {
    {0xa6e4u, 2u, 2u, 0u},
    {0xa6e6u, 2u, 3u, 1u},
    {0xa6e8u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6eb[] = {
    {0xa6ebu, 2u, 3u, 0u},
    {0xa6f4u, 2u, 3u, 0u},
    {0xa6f6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6ed[] = {
    {0xa6edu, 2u, 2u, 0u},
    {0xa6efu, 2u, 3u, 1u},
    {0xa6f1u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6f4[] = {
    {0xa6f4u, 2u, 3u, 0u},
    {0xa6f6u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6f9[] = {
    {0xa6f9u, 3u, 6u, 2u},
};

static const FixedSpanOpcode special_run_a6fc[] = {
    {0xa6fcu, 2u, 2u, 0u},
    {0xa6feu, 2u, 3u, 1u},
    {0xa700u, 2u, 2u, 0u},
    {0xa702u, 2u, 3u, 1u},
};

static const SpecialRunPhase special_run_phases[] = {
    {0xa689u, 0x0000u, 0x0000u, sizeof special_run_a689 / sizeof special_run_a689[0], special_run_a689},
    {0xa699u, 0x0000u, 0x0000u, sizeof special_run_a699 / sizeof special_run_a699[0], special_run_a699},
    {0xa69cu, 0xa6a0u, 0x0000u, sizeof special_run_a69c / sizeof special_run_a69c[0], special_run_a69c},
    {0xa6a2u, 0x0000u, 0x0000u, sizeof special_run_a6a2 / sizeof special_run_a6a2[0], special_run_a6a2},
    {0xa6a5u, 0x0000u, 0x0000u, sizeof special_run_a6a5 / sizeof special_run_a6a5[0], special_run_a6a5},
    {0xa6a7u, 0xa6a9u, 0x0000u, sizeof special_run_a6a7 / sizeof special_run_a6a7[0], special_run_a6a7},
    {0xa6abu, 0x0000u, 0x0000u, sizeof special_run_a6ab / sizeof special_run_a6ab[0], special_run_a6ab},
    {0xa6aeu, 0x0000u, 0x0000u, sizeof special_run_a6ae / sizeof special_run_a6ae[0], special_run_a6ae},
    {0xa6b0u, 0xa6b2u, 0x0000u, sizeof special_run_a6b0 / sizeof special_run_a6b0[0], special_run_a6b0},
    {0xa6b4u, 0x0000u, 0x0000u, sizeof special_run_a6b4 / sizeof special_run_a6b4[0], special_run_a6b4},
    {0xa6bbu, 0x0000u, 0x0000u, sizeof special_run_a6bb / sizeof special_run_a6bb[0], special_run_a6bb},
    {0xa6bdu, 0xa6bfu, 0x0000u, sizeof special_run_a6bd / sizeof special_run_a6bd[0], special_run_a6bd},
    {0xa6c1u, 0x0000u, 0x0000u, sizeof special_run_a6c1 / sizeof special_run_a6c1[0], special_run_a6c1},
    {0xa6c8u, 0x0000u, 0x0000u, sizeof special_run_a6c8 / sizeof special_run_a6c8[0], special_run_a6c8},
    {0xa6cau, 0xa6ccu, 0x0000u, sizeof special_run_a6ca / sizeof special_run_a6ca[0], special_run_a6ca},
    {0xa6ceu, 0x0000u, 0x0000u, sizeof special_run_a6ce / sizeof special_run_a6ce[0], special_run_a6ce},
    {0xa6d1u, 0x0000u, 0x0000u, sizeof special_run_a6d1 / sizeof special_run_a6d1[0], special_run_a6d1},
    {0xa6d3u, 0xa6d5u, 0x0000u, sizeof special_run_a6d3 / sizeof special_run_a6d3[0], special_run_a6d3},
    {0xa6d7u, 0x0000u, 0x0000u, sizeof special_run_a6d7 / sizeof special_run_a6d7[0], special_run_a6d7},
    {0xa6deu, 0x0000u, 0x0000u, sizeof special_run_a6de / sizeof special_run_a6de[0], special_run_a6de},
    {0xa6e0u, 0xa6e2u, 0x0000u, sizeof special_run_a6e0 / sizeof special_run_a6e0[0], special_run_a6e0},
    {0xa6e4u, 0x0000u, 0x0000u, sizeof special_run_a6e4 / sizeof special_run_a6e4[0], special_run_a6e4},
    {0xa6ebu, 0x0000u, 0x0000u, sizeof special_run_a6eb / sizeof special_run_a6eb[0], special_run_a6eb},
    {0xa6edu, 0x0000u, 0x0000u, sizeof special_run_a6ed / sizeof special_run_a6ed[0], special_run_a6ed},
    {0xa6f4u, 0x0000u, 0x0000u, sizeof special_run_a6f4 / sizeof special_run_a6f4[0], special_run_a6f4},
    {0xa6f9u, 0x0000u, 0x0000u, sizeof special_run_a6f9 / sizeof special_run_a6f9[0], special_run_a6f9},
    {0xa6fcu, 0x0000u, 0xa704u, sizeof special_run_a6fc / sizeof special_run_a6fc[0], special_run_a6fc},
};

static const SpecialRunPhase *FindSpecialRunPhase(uint16_t pc) {
    for (unsigned i = 0u; i < sizeof special_run_phases / sizeof special_run_phases[0]; ++i)
        if (special_run_phases[i].pc == pc)
            return special_run_phases + i;
    return NULL;
}

static void AppendSpecialRunPhase(PaletteEntryClock *clock, uint16_t pc) {
    const SpecialRunPhase *phase = FindSpecialRunPhase(pc);
    assert(phase);
    for (unsigned i = 0u; i < phase->count; ++i) {
        const FixedSpanOpcode *op = phase->opcodes + i;
        PaletteEntryOpcode(clock, op->pc, op->fetched, op->cycles, op->data_bytes);
    }
    if (phase->return_pc)
        clock->return_pc = 0x840000u | phase->return_pc;
    if (!phase->branch)
        return;
    static const uint16_t branches[] = {
        0xa6a0u, 0xa6a9u, 0xa6b2u, 0xa6bfu, 0xa6ccu, 0xa6d5u, 0xa6e2u
    };
    static const uint16_t targets[] = {
        0xa6a7u, 0xa6b0u, 0xa6bdu, 0xa6cau, 0xa6d3u, 0xa6e0u, 0xa6edu
    };
    for (unsigned i = 0u; i < sizeof branches / sizeof branches[0]; ++i) {
        if (phase->branch != branches[i])
            continue;
        const bool next = clock->call.cpu->ram[0x30u] != 0xf0u + i;
        PaletteEntryOpcode(clock, phase->branch, 2u, next ? 3u : 2u, 0u);
        AppendSpecialRunPhase(clock, next ? targets[i] : phase->branch + 2u);
        return;
    }
    assert(false);
}

static bool PrepareSpecialRun(PaletteEntryClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->return_pc = 0u;
    if ((pc >> 16) != 0x84u || cpu->PB != 0x84u || !cpu->ram ||
        !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x22705u || cpu->emulation || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->D || cpu->_flag_D ||
        (cpu->DB != 0u && cpu->DB != 0x80u && cpu->DB != 0x7eu) ||
        cpu->S < 0x1f10u || cpu->S > 0x1ffcu ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) || !FindSpecialRunPhase((uint16_t)pc))
        return false;
    AppendSpecialRunPhase(clock, (uint16_t)pc);
    return PaletteEntryWindow(clock);
}

static uint8_t SpecialRunChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    return ResumePalettePhase(context, state, target, site, frame_size, PrepareSpecialRun);
}

RecompReturn Lufia2TimedSpecialMenuRun(CpuState *cpu, uint32_t entry) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    PaletteEntryClock clock;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if ((cpu->host_return_valid != 0u && cpu->host_return_valid != 3u) ||
        !PrepareSpecialRun(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SpecialMenuRun(&memory, &state, SpecialRunChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_RETURNED) {
        BeginFixedSpanOpcode(&clock.span);
        assert(result.pc == 0x84a704u && clock.return_pc == result.pc &&
            clock.span.index == clock.span.count && !clock.span.remaining);
    }
    return interp_tier_dispatch_tail(cpu, result.pc, result.pc,
        frame.entry_s, frame.hrv);
}
#endif
#endif
