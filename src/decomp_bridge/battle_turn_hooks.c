#include "battle_turn_hooks.h"
#include "rom_code_guard.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "lufia2/battle.h"
#include "lufia2/decomp.h"
#include "snesrecomp_platform/beam_clock.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_RESULT_STEPS)
#include "lufia2/battle_result_steps.h"

static uint32_t ResultPhaseEnd(uint32_t entry) {
    switch (entry) {
    case 0x81de8eu: return 0x81de8fu;
    case 0x81de88u:
    case 0x81de93u:
    case 0x81de95u: return 0x81de9du;
    case 0x81dea2u: return 0x81dea8u;
    default: return 0u;
    }
}

bool Lufia2ResultPhaseHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return ResultPhaseEnd(pc) && hook == Lufia2ResultPhaseHook;
}

static unsigned ResultPhasePlan(const CpuState *cpu, uint32_t entry,
    FixedSpanOpcode *timing) {
    unsigned count = 0u;
#define RESULT_OPCODE(pc, fetched, cycles, data) \
    (timing[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x81de8eu) {
        RESULT_OPCODE(0xde8eu, 1u, 3u, 1u);
        return count;
    }
    if (entry == 0x81dea2u) {
        const bool confirm = (cpu->ram[0xddu] & 0xa0u) != 0u;
        RESULT_OPCODE(0xdea2u, 2u, 3u, 1u);
        RESULT_OPCODE(0xdea4u, 2u, 2u, 0u);
        RESULT_OPCODE(0xdea6u, 2u, confirm ? 2u : 3u, 0u);
        return count;
    }
    bool finished = cpu->_flag_Z != 0u;
    if (entry == 0x81de88u) {
        RESULT_OPCODE(0xde88u, 2u, 3u, 0u);
        RESULT_OPCODE(0xde8au, 2u, 2u, 0u);
        RESULT_OPCODE(0xde8cu, 2u, 3u, 0u);
        finished = false;
    } else if (entry == 0x81de93u) {
        RESULT_OPCODE(0xde93u, 1u, 4u, 1u);
        RESULT_OPCODE(0xde94u, 1u, 2u, 0u);
        finished = cpu->ram[cpu->S + 1u] == 0xffu;
    }
    RESULT_OPCODE(0xde95u, 3u, 4u, 1u);
    RESULT_OPCODE(0xde98u, 3u, 4u, 1u);
    RESULT_OPCODE(0xde9bu, 2u, finished ? 2u : 3u, 0u);
#undef RESULT_OPCODE
    return count;
}

void Lufia2ResultPhaseHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = ResultPhaseEnd(entry);
    const bool wide = entry == 0x81de88u;
    const bool push = entry == 0x81de8eu;
    const unsigned reserve = push ? 64u : 256u;
    if (!end || cpu != &g_cpu || cpu->PB != 0x81u ||
        (cpu->DB != 0x7eu && (entry != 0x81dea2u || cpu->DB != 0x81u)) ||
        cpu->D || cpu->_flag_D || cpu->m_flag != !wide || cpu->x_flag ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2ResultPhaseHookOwned))
        return;
    if (push) {
        if (!Lufia2BridgeOpcodeWindowTimingSupported(cpu, entry, reserve, 0x1ffcu, false) ||
            g_snes->dma->hdmaPendingInit || g_snes->cart->romSize <= 0xde8eu ||
            Lufia2CodeByteDiffers(g_snes->cart, 0xde8eu, 0x48u))
            return;
        const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
            g_snes->hPos < 1024u ? 1024u : 1364u;
        if (reserve >= fence - g_snes->hPos)
            return;
    } else if (!Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ffcu, wide, false)) {
        return;
    }
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[6];
    const unsigned count = ResultPhasePlan(cpu, entry, timing);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2ResultPhaseHook) < count)
        return;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    uint32_t next;
    if (push) {
        FixedSpanWrite(&clock, state.stack, (uint8_t)state.accumulator);
        --state.stack;
        next = end;
    } else {
        const Lufia2ExecutionResult result = Lufia2BattleResultStep(&memory, &state, entry);
        assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
        next = result.pc;
    }
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(next);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_QUEUE_STEPS)
#include "lufia2/battle_queue_steps.h"

enum { BATTLE_QUEUE_CLOCK_BUDGET = 250u, BATTLE_QUEUE_LENGTH = 0x1a8fu };

bool Lufia2BattleQueueHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleQueueStepHook &&
        (pc == 0x85ecdbu || pc == 0x85ecdeu
#if defined(LUFIA2_HAVE_NATIVE_VRAM_QUEUE_PHASES)
         || pc == 0x85ece3u
#endif
        );
}

bool Lufia2DecompBattleQueueHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2BattleQueueHookOwned(pc, hook);
}

#if defined(LUFIA2_HAVE_NATIVE_VRAM_QUEUE_PHASES)
#include "lufia2/battle_queue_steps.h"

static void TryVramQueuePhase(CpuState *cpu, uint32_t entry) {
    const bool begin = entry == 0x85ecdbu;
    const bool advance = entry == 0x85ece3u;
    const uint32_t end = advance ? 0x85eceeu : 0x85ece3u;
    const unsigned count = advance ? LUFIA2_QUEUE_ADVANCE_OPCODES : begin
        ? LUFIA2_QUEUE_BEGIN_HEADER_OPCODES : LUFIA2_QUEUE_ROW_HEADER_OPCODES;
    const unsigned reserve = advance ? 176u : begin ? 128u : 112u;
    if (!Lufia2BattleQueueHookOwned(entry, Lufia2BattleQueueStepHook) || cpu != &g_cpu ||
        cpu->PB != 0x85u || (cpu->DB != 0x7eu && cpu->DB != 0x97u) || cpu->x_flag ||
        (!begin && (cpu->Y > 90u || cpu->Y % 6u)) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, true, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleQueueHookOwned))
        return;
    const unsigned budget = begin
        ? Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2BattleQueueStepHook)
        : Lufia2DecompFrameSpanBudget(entry, end, Lufia2BattleQueueStepHook);
    if (budget < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[LUFIA2_QUEUE_ADVANCE_OPCODES];
    if (advance) {
        for (unsigned i = 0u; i < 6u; ++i)
            timing[i] = (FixedSpanOpcode){(uint16_t)(0xece3u + i), 1u, 2u, 0u};
        timing[6] = (FixedSpanOpcode){0xece9u, 3u, 3u, 0u};
        timing[7] = (FixedSpanOpcode){0xececu, 2u, cpu->Y == 90u ? 2u : 3u, 0u};
    } else {
        unsigned offset = 0u;
        if (begin)
            timing[offset++] = (FixedSpanOpcode){0xecdbu, 3u, 3u, 0u};
        timing[offset++] = (FixedSpanOpcode){0xecdeu, 3u, 5u, 2u};
        timing[offset] = (FixedSpanOpcode){0xece1u, 2u, 2u, 0u};
    }
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, end - entry, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x850000u, .timing = timing,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, NULL, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = advance
        ? Lufia2BattleAdvanceVramQueueRowStep(&memory, &state)
        : Lufia2BattleReadVramQueueRowStep(&memory, &state, entry);
    if (!advance)
        timing[count - 1u].cycles = result.pc == 0x85ecefu ? 3u : 2u;
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

typedef struct BattleQueueClock {
    FixedSpanClock span;
    FixedSpanOpcode *timing;
    unsigned first_row_opcode;
    unsigned row;
    unsigned bytes_read;
    uint16_t length;
    bool known_free;
} BattleQueueClock;

static uint8_t BattleQueueClockRead(void *context, uint32_t address) {
    BattleQueueClock *clock = context;
    const uint8_t value = FixedSpanRead(&clock->span, address);
    assert(clock->bytes_read < 2u);
    clock->length |= (uint16_t)((uint16_t)value << (8u * clock->bytes_read));
    if (++clock->bytes_read == 2u) {
        if (clock->known_free) {
            assert(!clock->length);
            return value;
        }
        const unsigned branch = clock->first_row_opcode + 1u;
        if (!clock->length) {
            clock->timing[branch].cycles = 3u;
            clock->span.count = branch + 1u;
        } else if (clock->row == 0x5au) {
            clock->timing[clock->span.count - 1u].cycles = 2u;
        }
    }
    return value;
}

static bool BattleQueueClockSupported(const CpuState *cpu, uint32_t entry,
    bool *known_free) {
    *known_free = false;
    if ((entry != 0x85ecdbu && entry != 0x85ecdeu) ||
        cpu->m_flag || cpu->x_flag ||
        (cpu->DB != 0x97u && cpu->DB != 0x7eu) || cpu->D || cpu->_flag_D ||
        (entry == 0x85ecdeu && (cpu->Y > 0x5au || cpu->Y % 6u)) ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 3u) ||
        cpu->S < 0x1f10u || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - BATTLE_QUEUE_CLOCK_BUDGET ||
        !cpu->ram || !g_snes || !g_snes->dma || g_snes->ram != cpu->ram)
        return false;
    const unsigned row = entry == 0x85ecdbu ? 0u : cpu->Y;
    *known_free = !g_snes->dma->hdmaPendingInit &&
        !(cpu->ram[BATTLE_QUEUE_LENGTH + row] |
          cpu->ram[BATTLE_QUEUE_LENGTH + row + 1u]);
    /* Two WRAM bytes and a taken branch. */
    const unsigned budget = *known_free
        ? (entry == 0x85ecdbu ? 8u : 5u) * cpu_region_speed(entry) + 22u + 80u
        : BATTLE_QUEUE_CLOCK_BUDGET;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, true,
            fence - budget - 1u, budget))
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    return refresh_phase < 1364u &&
        (!refresh_clock || refresh_clock == cpu->master_cycles) &&
        Lufia2DecompFrameRangeAllows(entry, 0x85eceeu, Lufia2BattleQueueHookOwned);
}

void Lufia2BattleQueueStepHook(CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_VRAM_QUEUE_PHASES)
    if (!Lufia2DecompOpcodeWindowReady())
        return;
    if (entry == 0x85ece3u) {
        TryVramQueuePhase(cpu, entry);
        return;
    }
#endif
    bool known_free;
    if (!BattleQueueClockSupported(cpu, entry, &known_free)) {
#if defined(LUFIA2_HAVE_NATIVE_VRAM_QUEUE_PHASES)
        TryVramQueuePhase(cpu, entry);
#endif
        return;
    }
    static const FixedSpanOpcode row_timing[] = {
        {0xecdeu, 3u, 5u, 2u}, {0xece1u, 2u, 2u, 0u},
        {0xece3u, 1u, 2u, 0u}, {0xece4u, 1u, 2u, 0u},
        {0xece5u, 1u, 2u, 0u}, {0xece6u, 1u, 2u, 0u},
        {0xece7u, 1u, 2u, 0u}, {0xece8u, 1u, 2u, 0u},
        {0xece9u, 3u, 3u, 0u}, {0xececu, 2u, 3u, 0u}
    };
    const bool begin = entry == 0x85ecdbu;
    BattleQueueClock clock = {0};
    clock.first_row_opcode = begin ? 1u : 0u;
    clock.row = begin ? 0u : cpu->Y;
    FixedSpanOpcode timing[11];
    clock.known_free = known_free;
    clock.span.cpu = cpu;
    clock.span.bank = 0x850000u;
    if (known_free) {
        static const FixedSpanOpcode free_timing[] = {
            {0xecdbu, 3u, 3u, 0u}, {0xecdeu, 3u, 5u, 2u},
            {0xece1u, 2u, 3u, 0u}
        };
        clock.span.timing = free_timing + (begin ? 0u : 1u);
        clock.span.count = begin ? 3u : 2u;
    } else {
        clock.timing = timing;
        if (begin)
            timing[0] = (FixedSpanOpcode){0xecdbu, 3u, 3u, 0u};
        for (unsigned i = 0u; i < 10u; ++i)
            timing[clock.first_row_opcode + i] = row_timing[i];
        clock.span.timing = timing;
        clock.span.count = clock.first_row_opcode + 10u;
    }
    const Lufia2Memory memory = {BattleQueueClockRead, NULL, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = begin
        ? Lufia2BattleBeginVramQueueSearch(&memory, &state)
        : Lufia2BattleContinueVramQueueSearch(&memory, &state);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.span.count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TILEMAP_SPANS)
#include "lufia2/battle_tilemap_steps.h"

enum {
    BATTLE_TILEMAP_CELLS = 0x280u,
    BATTLE_TILEMAP_MAX_OPCODES = 4u * LUFIA2_BATTLE_TILEMAP_SPAN_MAX_CELLS
};
_Static_assert(BATTLE_TILEMAP_MAX_OPCODES <= 32u, "Battle tilemap progress mask");

bool Lufia2BattleTilemapHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x8188e9u && hook == Lufia2BattleTilemapSpanHook;
}

void Lufia2BattleTilemapSpanHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2BattleTilemapHookOwned(entry, Lufia2BattleTilemapSpanHook) || cpu != &g_cpu ||
        cpu->PB != 0x81u || cpu->DB != 0x81u || cpu->m_flag != 1u || cpu->x_flag ||
        !cpu->X || cpu->X > BATTLE_TILEMAP_CELLS || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 9u, Lufia2BattleTilemapHookOwned))
        return;
    const unsigned opcodes =
        Lufia2DecompFrameSpanBudget(entry, entry + 9u, Lufia2BattleTilemapSpanHook);
    unsigned cells = opcodes / 4u;
    if (cells > LUFIA2_BATTLE_TILEMAP_SPAN_MAX_CELLS)
        cells = LUFIA2_BATTLE_TILEMAP_SPAN_MAX_CELLS;
    if (cells > cpu->X)
        cells = cpu->X;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (!cells || deadline <= cpu->master_cycles)
        return;
    uint64_t room = deadline - cpu->master_cycles;
    if (room > 1363u)
        room = 1363u;
    const unsigned iteration = 9u * cpu_region_speed(entry) + 28u;
    const unsigned timed_cells = room > 40u ? (unsigned)((room - 40u) / iteration) : 0u;
    if (cells > timed_cells)
        cells = timed_cells;
    const unsigned reserve = cells * iteration + 40u;
    if (!cells || cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, false))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[BATTLE_TILEMAP_MAX_OPCODES];
    const uint16_t pc = (uint16_t)entry;
    for (unsigned index = 0u; index < cells; ++index) {
        timing[4u * index] = (FixedSpanOpcode){pc, 3u, 4u, 1u};
        timing[4u * index + 1u] = (FixedSpanOpcode){(uint16_t)(pc + 3u), 3u, 4u, 1u};
        timing[4u * index + 2u] = (FixedSpanOpcode){(uint16_t)(pc + 6u), 1u, 2u, 0u};
        timing[4u * index + 3u] =
            (FixedSpanOpcode){(uint16_t)(pc + 7u), 2u, cpu->X == index + 1u ? 2u : 3u, 0u};
    }
    FixedSpanClock clock = {
        .cpu = cpu, .bank = 0x810000u, .timing = timing, .count = 4u * cells
    };
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleClearTilemapCells(&memory, &state, cells);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_FILL_STEPS)
#include "lufia2/battle_fill_steps.h"
#include "battle_output_range.h"

enum {
    BATTLE_FILL_MAX_OPCODES = LUFIA2_BATTLE_FILL_MAX_CELLS * LUFIA2_BATTLE_FILL_CELL_OPCODES
};
_Static_assert(BATTLE_FILL_MAX_OPCODES <= 32u, "Battle fill progress mask");

bool Lufia2BattleFillCellsHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x81e7ecu && hook == Lufia2BattleFillCellsHook;
}

void Lufia2BattleFillCellsHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2BattleFillCellsHookOwned(entry, Lufia2BattleFillCellsHook) ||
        cpu != &g_cpu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        cpu->m_flag || cpu->x_flag || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2DecompFrameRangeAllows(entry, 0x81e7f4u, Lufia2BattleFillCellsHookOwned))
        return;
    unsigned cells = Lufia2DecompFrameSpanBudget(entry, 0x81e7f4u,
        Lufia2BattleFillCellsHook) / LUFIA2_BATTLE_FILL_CELL_OPCODES;
    if (cells > LUFIA2_BATTLE_FILL_MAX_CELLS)
        cells = LUFIA2_BATTLE_FILL_MAX_CELLS;
    if (cpu->Y && cells > cpu->Y)
        cells = cpu->Y;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (!cells || deadline <= cpu->master_cycles)
        return;
    uint64_t room = deadline - cpu->master_cycles;
    if (room > 1363u)
        room = 1363u;
    const unsigned iteration = 8u * cpu_region_speed(entry) + 52u;
    const unsigned timed_cells = room > 40u ? (unsigned)((room - 40u) / iteration) : 0u;
    if (cells > timed_cells)
        cells = timed_cells;
    while (cells && !BattleWindowOutputSupported(cpu->X, cpu->X + 2u * cells))
        --cells;
    const unsigned reserve = cells * iteration + 40u;
    if (!cells || cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ffcu, true, false))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[BATTLE_FILL_MAX_OPCODES];
    for (unsigned index = 0u; index < cells; ++index) {
        const unsigned offset = index * LUFIA2_BATTLE_FILL_CELL_OPCODES;
        timing[offset] = (FixedSpanOpcode){0xe7ecu, 3u, 7u, 2u};
        timing[offset + 1u] = (FixedSpanOpcode){0xe7efu, 1u, 2u, 0u};
        timing[offset + 2u] = (FixedSpanOpcode){0xe7f0u, 1u, 2u, 0u};
        timing[offset + 3u] = (FixedSpanOpcode){0xe7f1u, 1u, 2u, 0u};
        timing[offset + 4u] = (FixedSpanOpcode){0xe7f2u, 2u,
            cpu->Y == index + 1u ? 2u : 3u, 0u};
    }
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 8u, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing,
        .count = cells * LUFIA2_BATTLE_FILL_CELL_OPCODES,
        .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattleFillCellsSpan(&memory, &state, cells);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        (result.pc == entry || result.pc == 0x81e7f4u));
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_TURN_DISPLAY_STEPS)
#include "lufia2/battle_turn_display_steps.h"

uint32_t Lufia2TurnDisplayRegionEnd(uint32_t entry) {
    return entry == 0x859ddau ? 0x859decu : entry == 0x859df0u ? 0x859e04u : 0u;
}

bool Lufia2TurnDisplayRegionHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2TurnDisplayRegionEnd(pc) && hook == Lufia2TurnDisplayRegionHook;
}

bool Lufia2DecompTurnDisplayRegionHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2TurnDisplayRegionHookOwned(pc, hook);
}

void Lufia2TurnDisplayRegionHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = Lufia2TurnDisplayRegionEnd(entry);
    const bool last = entry == 0x859df0u;
    const unsigned count = last ? LUFIA2_TURN_DISPLAY_FINAL_REGION_OPCODES
        : LUFIA2_TURN_DISPLAY_REGION_OPCODES;
    if (!end || cpu != &g_cpu || cpu->PB != 0x85u || (cpu->DB != 0x7eu && cpu->DB != 0x97u) ||
        cpu->m_flag || cpu->x_flag || cpu->Y > 90u || cpu->Y % 6u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - 320u ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, 320u, 0x1ffcu, true, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2TurnDisplayRegionHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, end, Lufia2TurnDisplayRegionHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[LUFIA2_TURN_DISPLAY_FINAL_REGION_OPCODES];
    for (unsigned i = 0u; i < LUFIA2_TURN_DISPLAY_REGION_OPCODES; ++i)
        timing[i] = (FixedSpanOpcode){(uint16_t)(entry + 3u * i), 3u,
            i & 1u ? 7u : 3u, i & 1u ? 2u : 0u};
    if (last)
        timing[LUFIA2_TURN_DISPLAY_REGION_OPCODES] = (FixedSpanOpcode){0x9e02u, 2u, 3u, 0u};
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, end - entry, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x850000u, .timing = timing,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattleWriteTurnDisplayRegion(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == end);
    assert(cpu->master_cycles - start <= 320u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_PARTY_INPUT_STEPS)
#include "lufia2/battle_party_input_steps.h"

bool Lufia2PartyInputHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x81ccecu && hook == Lufia2PartyInputStepHook;
}

static unsigned PreparePartyInputClock(const CpuState *cpu, FixedSpanOpcode *timing,
    uint32_t *stop) {
    static const FixedSpanOpcode input[] = {
        {0xccecu, 2u, 3u, 1u}, {0xcceeu, 2u, 2u, 0u},
        {0xccf0u, 2u, 2u, 0u}, {0xccf2u, 2u, 3u, 1u},
        {0xccf4u, 2u, 3u, 0u}
    };
    memcpy(timing, input, sizeof input);
    if (cpu->ram[0xddu] & 0xa0u) {
        timing[2].cycles = 3u;
        timing[3] = (FixedSpanOpcode){0xcd39u, 2u, 2u, 0u};
        *stop = 0x81cd3bu;
        return 4u;
    }
    const bool cancel = (cpu->ram[0xdeu] & 0x80u) != 0u;
    timing[4].cycles -= cancel;
    *stop = cancel ? 0x81ccf6u : 0x81cc93u;
    return LUFIA2_BATTLE_PARTY_INPUT_MAX_OPCODES;
}

void Lufia2PartyInputStepHook(CpuState *cpu, uint32_t entry) {
    enum { PARTY_INPUT_CLOCK_BUDGET = 208u };
    if (!Lufia2PartyInputHookOwned(entry, Lufia2PartyInputStepHook) || cpu != &g_cpu ||
        cpu->PB != 0x81u || cpu->DB != 0x97u || cpu->D || cpu->_flag_D ||
        cpu->m_flag != 1u || cpu->x_flag || cpu->S < 0x1f00u ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry,
            PARTY_INPUT_CLOCK_BUDGET, 0x1fffu, false, true) ||
        !Lufia2DecompFrameRangeAllows(entry, 0x81cd3bu, Lufia2PartyInputHookOwned))
        return;
    FixedSpanOpcode timing[LUFIA2_BATTLE_PARTY_INPUT_MAX_OPCODES];
    uint32_t stop;
    const unsigned count = PreparePartyInputClock(cpu, timing, &stop);
    if (Lufia2DecompFrameSpanBudget(entry, 0x81cd3bu, Lufia2PartyInputStepHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 10u, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattlePartyInputStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == stop);
    assert(clock.index == clock.count && !clock.remaining);
    assert(cpu->master_cycles - start <= PARTY_INPUT_CLOCK_BUDGET);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif
