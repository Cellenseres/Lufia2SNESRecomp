#include "board_border_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "bridge_call_frame.h"
#include "common_rtl.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"
#include "lufia2/board_game.h"

typedef Lufia2ExecutionResult (*BoardBorderRoutine)(
    const Lufia2Memory *, Lufia2CpuState *, Lufia2PushedChildCall, void *);

enum { BOARD_BORDER_CLOCK_CAPACITY = 384u };

typedef struct BoardBorderClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[BOARD_BORDER_CLOCK_CAPACITY];
    ActorPushedCall call;
    uint32_t next;
    bool returning;
} BoardBorderClock;

static void BoardBorderOpcode(BoardBorderClock *clock, uint16_t pc,
                               unsigned fetched, unsigned cycles, unsigned data) {
    assert(clock->span.count < BOARD_BORDER_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

static bool BoardBorderRegistersSupported(const CpuState *cpu) {
    return cpu->ram && cpu->PB == 0x84u && !cpu->emulation && cpu->m_flag <= 1u &&
        !cpu->x_flag && !cpu->D && !cpu->_flag_D && cpu->DB == 0x7eu &&
        cpu->S >= 0x1f20u && cpu->S <= 0x1ffcu;
}

static bool BoardBorderWindowSupported(const BoardBorderClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    return BoardBorderRegistersSupported(cpu) &&
        cpu->coprocessor_master_cycles == cpu->master_cycles &&
        Lufia2FixedSpanFitsBeforeBlankEdge(&clock->span, clock->span.bank,
            clock->returning ? clock->next : 0u);
}

static void BoardBorderSetup(BoardBorderClock *clock, uint16_t pc, bool vertical) {
    BoardBorderOpcode(clock, pc, 1u, 3u, 1u);
    BoardBorderOpcode(clock, pc + 1u, 2u, 3u, 0u);
    BoardBorderOpcode(clock, pc + 3u, 2u, 2u, 0u);
    BoardBorderOpcode(clock, pc + 5u, 2u, 3u, 1u);
    BoardBorderOpcode(clock, pc + 7u, 3u, 3u, 0u);
    BoardBorderOpcode(clock, pc + 10u, 2u, 4u, 2u);
    BoardBorderOpcode(clock, pc + 12u, 2u, 3u, 0u);
    BoardBorderOpcode(clock, pc + 14u, 3u, 5u, 2u);
    for (unsigned i = 17u; i < 20u; ++i)
        BoardBorderOpcode(clock, pc + i, 1u, 2u, 0u);
    BoardBorderOpcode(clock, pc + 20u, 2u, 7u, 5u);
    BoardBorderOpcode(clock, pc + 22u, 1u, 2u, 0u);
    BoardBorderOpcode(clock, pc + 23u, 3u, 3u, 0u);
    BoardBorderOpcode(clock, pc + 26u, 2u, 4u, 2u);
    BoardBorderOpcode(clock, pc + 28u, 3u, 5u, 2u);
    BoardBorderOpcode(clock, pc + 31u, 3u, 3u, 0u);
    BoardBorderOpcode(clock, pc + 34u, 2u, vertical ? 3u : 2u, 0u);
    const uint16_t dimensions = pc + (vertical ? 58u : 36u);
    for (unsigned i = 0u; i < 4u; ++i) {
        BoardBorderOpcode(clock, dimensions + i * 5u, 3u, 3u, 0u);
        BoardBorderOpcode(clock, dimensions + i * 5u + 3u, 2u, 4u, 2u);
    }
    if (!vertical)
        BoardBorderOpcode(clock, pc + 56u, 2u, 3u, 0u);
    BoardBorderOpcode(clock, pc + 78u, 2u, 4u, 2u);
}

static void BoardBorderHorizontal(BoardBorderClock *clock, uint16_t pc,
                                   unsigned columns, bool clearing) {
    if (clearing) {
        BoardBorderOpcode(clock, pc, 2u, 4u, 2u);
        pc += 2u;
    } else {
        BoardBorderOpcode(clock, pc, 3u, 3u, 0u);
        BoardBorderOpcode(clock, pc + 3u, 3u, 7u, 2u);
        BoardBorderOpcode(clock, pc + 6u, 1u, 2u, 0u);
        BoardBorderOpcode(clock, pc + 7u, 1u, 2u, 0u);
        BoardBorderOpcode(clock, pc + 8u, 2u, 4u, 2u);
        BoardBorderOpcode(clock, pc + 10u, 3u, 3u, 0u);
        pc += 13u;
    }
    for (unsigned column = 0u; column < columns; ++column) {
        BoardBorderOpcode(clock, pc, 3u, 7u, 2u);
        for (unsigned i = 3u; i < 6u; ++i)
            BoardBorderOpcode(clock, pc + i, 1u, 2u, 0u);
        BoardBorderOpcode(clock, pc + 6u, 2u, column + 1u < columns ? 3u : 2u, 0u);
    }
    if (!clearing) {
        BoardBorderOpcode(clock, pc + 8u, 3u, 3u, 0u);
        BoardBorderOpcode(clock, pc + 11u, 3u, 7u, 2u);
    }
}

static void BoardBorderSides(BoardBorderClock *clock, uint16_t pc,
                              unsigned rows, bool clearing) {
    BoardBorderOpcode(clock, pc, 2u, 4u, 2u);
    BoardBorderOpcode(clock, pc + 2u, 1u, 2u, 0u);
    BoardBorderOpcode(clock, pc + 3u, 3u, 3u, 0u);
    BoardBorderOpcode(clock, pc + 6u, 1u, 2u, 0u);
    BoardBorderOpcode(clock, pc + 7u, 2u, 4u, 2u);
    pc += 9u;
    for (unsigned row = 0u; row < rows; ++row) {
        uint16_t part = pc;
        for (unsigned side = 0u; side < 2u; ++side) {
            if (!clearing) {
                BoardBorderOpcode(clock, part, 3u, 3u, 0u);
                part += 3u;
            }
            BoardBorderOpcode(clock, part, 3u, 7u, 2u);
            BoardBorderOpcode(clock, part + 3u, 1u, 2u, 0u);
            BoardBorderOpcode(clock, part + 4u, 1u, 2u, 0u);
            BoardBorderOpcode(clock, part + 5u, 2u, 4u, 2u);
            BoardBorderOpcode(clock, part + 7u, 1u, 2u, 0u);
            part += 8u;
        }
        BoardBorderOpcode(clock, part, 1u, 2u, 0u);
        BoardBorderOpcode(clock, part + 1u, 2u, row + 1u < rows ? 3u : 2u, 0u);
    }
}

static bool PrepareBoardBorderClock(BoardBorderClock *clock, uint32_t pc) {
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->returning = false;
    clock->next = pc;
    if (!BoardBorderRegistersSupported(clock->call.cpu))
        return false;
    if (pc == 0x84cbcdu) {
        BoardBorderOpcode(clock, 0xcbcdu, 1u, 3u, 1u);
        BoardBorderOpcode(clock, 0xcbceu, 1u, 4u, 2u);
        BoardBorderOpcode(clock, 0xcbcfu, 2u, 3u, 0u);
        BoardBorderOpcode(clock, 0xcbd1u, 3u, 6u, 2u);
    } else if (pc == 0x84cbd4u) {
        BoardBorderOpcode(clock, 0xcbd4u, 2u, 3u, 1u);
        BoardBorderOpcode(clock, 0xcbd6u, 2u, 2u, 0u);
        BoardBorderOpcode(clock, 0xcbd8u, 2u, 3u, 1u);
        BoardBorderOpcode(clock, 0xcbdau, 2u, 3u, 1u);
        BoardBorderOpcode(clock, 0xcbdcu, 3u, 6u, 2u);
    } else if (pc == 0x84cbdfu) {
        BoardBorderOpcode(clock, 0xcbdfu, 1u, 5u, 2u);
        BoardBorderOpcode(clock, 0xcbe0u, 1u, 4u, 1u);
        clock->returning = true;
        clock->next = 0x84cbe1u;
    } else if (pc == 0x84cee4u || pc == 0x84cf91u) {
        const uint8_t *ram = clock->call.cpu->ram;
        const unsigned group = ram[0x71ceu] | (unsigned)ram[0x71cfu] << 8u;
        if (group > 3u)
            return false;
        const bool clearing = pc == 0x84cf91u;
        const bool vertical = (group & 1u) != 0u;
        const unsigned columns = (vertical ? 5u : 8u) + (clearing ? 2u : 0u);
        BoardBorderSetup(clock, (uint16_t)pc, vertical);
        BoardBorderHorizontal(clock, clearing ? 0xcfe1u : 0xcf34u, columns, clearing);
        BoardBorderSides(clock, clearing ? 0xcfebu : 0xcf4fu, vertical ? 8u : 5u, clearing);
        BoardBorderHorizontal(clock, clearing ? 0xd007u : 0xcf71u, columns, clearing);
        BoardBorderOpcode(clock, clearing ? 0xd011u : 0xcf8cu, 3u, 6u, 2u);
    } else if (pc == 0x84cf8fu || pc == 0x84d014u) {
        BoardBorderOpcode(clock, (uint16_t)pc, 1u, 4u, 1u);
        clock->returning = true;
        clock->next = pc + 1u;
    } else {
        return false;
    }
    return BoardBorderWindowSupported(clock);
}

static uint8_t BoardBorderChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    BoardBorderClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareBoardBorderClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing,
        clock->call.frame.entry_s, clock->call.frame.hrv) + 1);
    return 0u;
}

static RecompReturn RunBoardBorder(CpuState *cpu, uint32_t entry, BoardBorderRoutine run) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    BoardBorderClock clock = {0};
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (cpu->host_return_valid != 2u || !PrepareBoardBorderClock(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, BoardBorderChild, &clock);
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

RecompReturn Lufia2TimedBoardDrawBorder(CpuState *cpu) {
    return RunBoardBorder(cpu, 0x84cee4u, Lufia2BoardGameDrawSelectionBorder);
}

RecompReturn Lufia2TimedBoardClearBorder(CpuState *cpu) {
    return RunBoardBorder(cpu, 0x84cf91u, Lufia2BoardGameClearSelectionBorder);
}

RecompReturn Lufia2TimedBoardAdvanceFrame(CpuState *cpu) {
    return RunBoardBorder(cpu, 0x84cbcdu, Lufia2BoardGameAdvanceFrame);
}
#endif
