#include "card_table_outcome.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_TABLE_OUTCOMES)
#include "bridge_call_frame.h"
#include "card_table_outcome_timing.h"
#include "card_table_wram.h"
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/card_table.h"
#include "lufia2/special_menu.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"

extern Snes *g_snes;

enum { TABLE_TILEMAP_WORDS = 0x0400u };

typedef struct TableTilemapClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[6];
    unsigned phase;
    unsigned iteration;
} TableTilemapClock;

static void TableTilemapPrelude(TableTilemapClock *clock) {
    static const FixedSpanOpcode timing[] = {{0xf01au, 1u, 4u, 2u}, {0xf01bu, 1u, 4u, 2u},
                                             {0xf01cu, 1u, 3u, 1u}, {0xf01du, 2u, 3u, 0u},
                                             {0xf01fu, 3u, 3u, 0u}, {0xf022u, 3u, 3u, 0u}};
    for (unsigned i = 0u; i < 6u; ++i)
        clock->timing[i] = timing[i];
    clock->span.count = 6u;
    clock->span.index = clock->span.remaining = 0u;
}

static void TableTilemapIteration(TableTilemapClock *clock) {
    const unsigned offset = clock->iteration * 2u;
    clock->timing[0] = (FixedSpanOpcode){0xf025u, 3u, (uint8_t)(5u + (offset >= 256u)), 2u};
    clock->timing[1] = (FixedSpanOpcode){0xf028u, 3u, 7u, 2u};
    clock->timing[2] = (FixedSpanOpcode){0xf02bu, 1u, 2u, 0u};
    clock->timing[3] = (FixedSpanOpcode){0xf02cu, 1u, 2u, 0u};
    clock->timing[4] = (FixedSpanOpcode){0xf02du, 1u, 2u, 0u};
    clock->timing[5] = (FixedSpanOpcode){
        0xf02eu, 2u, (uint8_t)(clock->iteration + 1u == TABLE_TILEMAP_WORDS ? 2u : 3u), 0u};
    clock->span.count = 6u;
    clock->span.index = clock->span.remaining = 0u;
}

static void TableTilemapTail(TableTilemapClock *clock) {
    clock->timing[0] = (FixedSpanOpcode){0xf030u, 1u, 4u, 1u};
    clock->timing[1] = (FixedSpanOpcode){0xf031u, 1u, 5u, 2u};
    clock->timing[2] = (FixedSpanOpcode){0xf032u, 1u, 5u, 2u};
    clock->span.count = 3u;
    clock->span.index = clock->span.remaining = 0u;
}

static void TableTilemapDataReady(TableTilemapClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.remaining)
            return;
        assert(clock->span.index == clock->span.count);
        if (clock->phase == 0u) {
            clock->phase = 1u;
            TableTilemapIteration(clock);
        } else if (clock->phase == 1u) {
            ++clock->iteration;
            if (clock->iteration < TABLE_TILEMAP_WORDS)
                TableTilemapIteration(clock);
            else {
                clock->phase = 2u;
                TableTilemapTail(clock);
            }
        } else {
            assert(false);
            return;
        }
    }
}

static uint8_t TableTilemapRead(void *context, uint32_t address) {
    TableTilemapClock *clock = context;
    TableTilemapDataReady(clock);
    return FixedSpanRead(&clock->span, address);
}

static void TableTilemapWrite(void *context, uint32_t address, uint8_t value) {
    TableTilemapClock *clock = context;
    TableTilemapDataReady(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static bool CardTableTimingWindowSupported(const CpuState *cpu, uint32_t entry, uint64_t budget) {
    if (cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget || !g_snes->hdmaBeamOff || g_snes->vPos >= 262u ||
        g_snes->hPos >= 1364u ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ff7u, true, 1363u, budget))
        return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if ((uint64_t)lines * 1364u - g_snes->hPos <= budget)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

static bool TableTilemapAdmitted(CpuState *cpu, const ActorBridgeFrame *frame) {
    const uint64_t budget = 188000u;
    if (!cpu->ram || !g_snes || !g_snes->dma || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x28000u || cpu->PB != 0x84u ||
        cpu->emulation || cpu->D || cpu->_flag_D || cpu->m_flag || cpu->x_flag ||
        cpu->host_return_valid != 2u || frame->hrv != 2u || cpu->S < 0x1f20u || cpu->S > 0x1ff7u ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu))
        return false;
    return CardTableTimingWindowSupported(cpu, 0x84f01au, budget);
}

static RecompReturn RestoreCardTableTilemap(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (!TableTilemapAdmitted(cpu, &frame))
        return Lufia2BridgeFallback(cpu, &frame, 0x84f01au);
    TableTilemapClock clock;
    clock.span = (FixedSpanClock){0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x840000u;
    clock.span.timing = clock.timing;
    clock.phase = clock.iteration = 0u;
    TableTilemapPrelude(&clock);
    const Lufia2Memory memory = {TableTilemapRead, TableTilemapWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2CardTableRestoreTilemap(&memory, &state);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.pc == 0x84f033u && clock.phase == 2u && clock.iteration == TABLE_TILEMAP_WORDS &&
           clock.span.index == clock.span.count && !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

enum { TABLE_OUTCOME_CAPACITY = 512u };
typedef struct TableOutcomeClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[TABLE_OUTCOME_CAPACITY];
    ActorPushedCall call;
    Lufia2CardTableOutcomeEntry root;
    uint32_t budget;
    uint32_t next;
    bool returning;
} TableOutcomeClock;
static const uint32_t table_outcome_entries[LUFIA2_CARD_TABLE_OUTCOME_COUNT] = {
    [LUFIA2_CARD_TABLE_PLAY_SONG] = 0x84a60cu,
    [LUFIA2_CARD_TABLE_RUN_SELECTED_ROUND] = 0x84deb9u,
    [LUFIA2_CARD_TABLE_CHOOSE_ROUND_MODE] = 0x84dedcu,
    [LUFIA2_CARD_TABLE_PAY_ROUND] = 0x84e334u,
    [LUFIA2_CARD_TABLE_MARK_PAIRED_LINES] = 0x84e3f6u,
    [LUFIA2_CARD_TABLE_UPDATE_ROUND_OUTCOME] = 0x84e416u,
    [LUFIA2_CARD_TABLE_EVALUATE_MATCHES] = 0x84e489u,
    [LUFIA2_CARD_TABLE_RESTORE_TILEMAP] = 0x84f01au,
    [LUFIA2_CARD_TABLE_STOP_ALTERNATE_COLUMNS] = 0x84f4c6u,
    [LUFIA2_CARD_TABLE_PAY_ALTERNATE_ROUND] = 0x84f53cu,
    [LUFIA2_CARD_TABLE_MARK_ALTERNATE_PAIRED_LINES] = 0x84f589u,
    [LUFIA2_CARD_TABLE_CALCULATE_ALTERNATE_PAYOUT] = 0x84f5a5u,
    [LUFIA2_CARD_TABLE_CHOOSE_ALTERNATE_LINES] = 0x84f648u,
    [LUFIA2_CARD_TABLE_TRY_PAY_STAKE] = 0x84f74eu,
};
static const uint32_t table_outcome_ends[LUFIA2_CARD_TABLE_OUTCOME_COUNT] = {
    [LUFIA2_CARD_TABLE_PLAY_SONG] = 0x84a610u,
    [LUFIA2_CARD_TABLE_RUN_SELECTED_ROUND] = 0x84dedbu,
    [LUFIA2_CARD_TABLE_CHOOSE_ROUND_MODE] = 0x84e193u,
    [LUFIA2_CARD_TABLE_PAY_ROUND] = 0x84e3f5u,
    [LUFIA2_CARD_TABLE_MARK_PAIRED_LINES] = 0x84e415u,
    [LUFIA2_CARD_TABLE_UPDATE_ROUND_OUTCOME] = 0x84e51au,
    [LUFIA2_CARD_TABLE_EVALUATE_MATCHES] = 0x84e51au,
    [LUFIA2_CARD_TABLE_RESTORE_TILEMAP] = 0x84f033u,
    [LUFIA2_CARD_TABLE_STOP_ALTERNATE_COLUMNS] = 0x84f53bu,
    [LUFIA2_CARD_TABLE_PAY_ALTERNATE_ROUND] = 0x84f588u,
    [LUFIA2_CARD_TABLE_MARK_ALTERNATE_PAIRED_LINES] = 0x84f5a4u,
    [LUFIA2_CARD_TABLE_CALCULATE_ALTERNATE_PAYOUT] = 0x84f647u,
    [LUFIA2_CARD_TABLE_CHOOSE_ALTERNATE_LINES] = 0x84f74du,
    [LUFIA2_CARD_TABLE_TRY_PAY_STAKE] = 0x84f78eu,
};
static bool TableOutcomeAppendOpcode(TableOutcomeClock *clock, FixedSpanOpcode op) {
    if (clock->span.count == TABLE_OUTCOME_CAPACITY)
        return false;
    clock->timing[clock->span.count++] = op;
    clock->budget += op.fetched * cpu_region_speed(0x840000u | op.pc) + op.data_bytes * 12u +
                     (op.cycles - op.fetched - op.data_bytes) * 6u;
    return true;
}
static bool TableOutcomeRange(TableOutcomeClock *clock, unsigned first, unsigned last, uint16_t x,
                              uint16_t y) {
    for (unsigned index = first; index <= last; ++index) {
        const TableOutcomeOpcode *record = lufia2_card_table_outcome_opcodes + index;
        FixedSpanOpcode op = record->timing;
        if (record->read_index) {
            const uint16_t offset = record->read_index == 1u ? x : y;
            op.cycles = (uint8_t)(op.cycles + ((record->read_base >> 8) !=
                                               ((record->read_base + offset) >> 8)));
        }
        if (!TableOutcomeAppendOpcode(clock, op))
            return false;
        x = (uint16_t)(x + record->advance_x);
        y = (uint16_t)(y + record->advance_y);
    }
    return true;
}
static bool TableOutcomeBranch(TableOutcomeClock *clock, unsigned index, bool taken) {
    FixedSpanOpcode op = lufia2_card_table_outcome_opcodes[index].timing;
    op.cycles = taken ? 3u : 2u;
    return TableOutcomeAppendOpcode(clock, op);
}
#define LR(first, last, x, y)                                                                      \
    do {                                                                                           \
        if (!TableOutcomeRange(clock, OUTCOME_PC_##first, OUTCOME_PC_##last, (uint16_t)(x),        \
                               (uint16_t)(y)))                                                     \
            return false;                                                                          \
    } while (0)
#define LB(pc, taken)                                                                              \
    do {                                                                                           \
        if (!TableOutcomeBranch(clock, OUTCOME_PC_##pc, taken))                                    \
            return false;                                                                          \
    } while (0)
#define LC(site)                                                                                   \
    do {                                                                                           \
        LR(site, site, 0u, 0u);                                                                    \
        clock->next =                                                                              \
            0x840000u | (lufia2_card_table_outcome_opcodes[OUTCOME_PC_##site].timing.pc +          \
                         lufia2_card_table_outcome_opcodes[OUTCOME_PC_##site].timing.fetched);     \
        clock->returning = false;                                                                  \
        return true;                                                                               \
    } while (0)

static bool PlanOutcomeSong(TableOutcomeClock *clock, uint16_t pc) {
    if (pc == 0xa60cu) {
        LC(A60C);
    }
    return pc == 0xa610u;
}

static bool PlanOutcomeSelectedRound(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xdeb9u) {
        LC(DEB9);
    }
    if (pc == 0xdebcU) {
        const uint16_t selection = Lufia2CardTableReadBankedWramWord(cpu, 0x713eu);
        const uint16_t first = (uint16_t)(selection - 1u);
        LR(DEBC, DEBF, 0u, 0u);
        LB(DEC0, (first & 0x8000u) == 0u);
        if (first & 0x8000u) {
            LC(DEC2);
        }
        const uint16_t second = (uint16_t)(first - 1u);
        LR(DECA, DECA, 0u, 0u);
        LB(DECB, (second & 0x8000u) == 0u);
        if (second & 0x8000u) {
            LC(DECD);
        }
        LC(DED5);
    }
    if (pc == 0xdec5u) {
        LC(DEC5);
    }
    if (pc == 0xded0u) {
        LC(DED0);
    }
    if (pc == 0xdec8u) {
        LR(DEC8, DEC8, 0u, 0u);
        LC(DEB9);
    }
    if (pc == 0xded3u) {
        LR(DED3, DED3, 0u, 0u);
        LC(DEB9);
    }
    if (pc == 0xded8u) {
        LC(DED8);
    }
    return pc == 0xdedbu;
}

static bool PlanOutcomePairMarks(TableOutcomeClock *clock, uint16_t pc) {
    if (pc != 0xe3f6u)
        return false;
    const CpuState *cpu = clock->call.cpu;
    const unsigned selection = Lufia2CardTableReadBankedWramWord(cpu, 0x7184u);
    if (selection < 1u || selection > 3u)
        return false;
    unsigned remaining = selection * 2u - 1u;
    unsigned offset = 0u;
    LR(E3F6, E3FD, 0u, remaining);
    do {
        const bool paired =
            Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7146u + offset)) == 2u;
        LR(E400, E403, offset, remaining);
        LB(E406, !paired);
        if (paired) {
            const bool occupied =
                Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7162u + offset)) != 0u;
            LR(E408, E408, offset, remaining);
            LB(E40B, !occupied);
            if (occupied) {
                LR(E40D, E40D, offset, remaining);
            }
        }
        LR(E410, E412, offset, remaining);
        offset += 2u;
        --remaining;
        LB(E413, remaining != 0u);
    } while (remaining);
    return true;
}

static bool PlanOutcomeAlternatePairMarks(TableOutcomeClock *clock, uint16_t pc) {
    if (pc != 0xf589u)
        return false;
    const CpuState *cpu = clock->call.cpu;
    unsigned remaining = Lufia2CardTableReadBankedWramWord(cpu, 0x7184u);
    if (remaining < 1u || remaining > 5u)
        return false;
    unsigned offset = 0u;
    LR(F589, F58C, 0u, remaining);
    do {
        const bool paired =
            Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7146u + offset)) == 2u;
        LR(F58F, F592, offset, remaining);
        LB(F595, !paired);
        if (paired) {
            const bool occupied =
                Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7162u + offset)) != 0u;
            LR(F597, F597, offset, remaining);
            LB(F59A, !occupied);
            if (occupied) {
                LR(F59C, F59C, offset, remaining);
            }
        }
        LR(F59F, F5A1, offset, remaining);
        offset += 2u;
        --remaining;
        LB(F5A2, remaining != 0u);
    } while (remaining);
    return true;
}

static bool PlanOutcomePayStake(TableOutcomeClock *clock, uint16_t pc) {
    if (pc == 0xf78bu) {
        LR(F78B, F78B, 0u, 0u);
        return true;
    }
    if (pc != 0xf74eu)
        return false;
    const CpuState *cpu = clock->call.cpu;
    const bool borrow = Lufia2CardTableReadBankedWramWord(cpu, 0x0b55u) <
                        Lufia2CardTableReadBankedWramWord(cpu, 0x71b6u);
    LR(F74E, F752, 0u, 0u);
    LB(F755, !borrow);
    if (borrow) {
        const bool exhausted = Lufia2CardTableReadBankedWramWord(cpu, 0x0b57u) == 0u;
        LR(F757, F75E, 0u, 0u);
        LB(F761, !exhausted);
        if (exhausted) {
            LR(F763, F766, 0u, 0u);
            clock->next = 0x84f769u;
            return true;
        }
    }
    LR(F76A, F784, 0u, 0u);
    LC(F787);
}

static bool OutcomeAlternateChoicesFinish(TableOutcomeClock *clock) {
    LR(F723, F723, 0u, 0u);
    LC(F726);
}

static bool PlanOutcomeAlternateChoices(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xf648u) {
        LR(F648, F657, 0u, 0u);
        LC(F65A);
    }
    if (pc == 0xf65du) {
        LC(F65D);
    }
    if (pc == 0xf660u) {
        LC(F660);
    }
    if (pc == 0xf663u) {
        const uint16_t action = cpu->A;
        LR(F663, F663, 0u, 0u);
        LB(F666, action != 7u);
        if (action == 7u) {
            LR(F668, F668, 0u, 0u);
            LC(F65A);
        }
        LR(F66A, F66A, 0u, 0u);
        LB(F66D, action != 2u);
        if (action == 2u) {
            LR(F66F, F66F, 0u, 0u);
            LC(F672);
        }
        LR(F678, F678, 0u, 0u);
        LB(F67B, (action & 0x100u) == 0u);
        if (!(action & 0x100u)) {
            LC(F65A);
        }
        LR(F67D, F67D, 0u, 0u);
        LC(F680);
    }
    if (pc == 0xf675u) {
        LR(F675, F675, 0u, 0u);
        LR(F729, F73B, 0u, 0u);
        LC(F73D);
    }
    if (pc == 0xf683u) {
        LC(F683);
    }
    if (pc == 0xf686u) {
        LC(F686);
    }
    if (pc == 0xf689u) {
        LR(F689, F69B, 0u, 0u);
        LC(F69D);
    }
    if (pc == 0xf6a0u) {
        LR(F6A0, F6A4, 0u, 0u);
        LC(F6A6);
    }
    if (pc == 0xf6a9u) {
        const uint16_t variant = Lufia2CardTableReadBankedWramWord(cpu, 0x7170u);
        LR(F6A9, F6AE, 0u, 0u);
        LB(F6B1, variant == 0u);
        if (variant) {
            LR(F6B3, F6B3, 0u, 0u);
            LB(F6B6, (variant & 9u) == 0u);
            if (!(variant & 9u))
                return OutcomeAlternateChoicesFinish(clock);
        }
        LR(F6B8, F6CA, 0u, 0u);
        LC(F6CC);
    }
    if (pc == 0xf6cfu) {
        LC(F6CF);
    }
    if (pc == 0xf6d2u) {
        LC(F6D2);
    }
    if (pc == 0xf6d5u) {
        const uint16_t action = cpu->A;
        LR(F6D5, F6D5, 0u, 0u);
        LB(F6D8, action == 1u);
        if (action == 1u)
            return OutcomeAlternateChoicesFinish(clock);
        LR(F6DA, F6DA, 0u, 0u);
        LB(F6DD, (action & 0x100u) == 0u);
        if (!(action & 0x100u)) {
            LC(F6CF);
        }
        LR(F6DF, F6DF, 0u, 0u);
        LC(F6E2);
    }
    if (pc == 0xf6e5u) {
        LC(F6E5);
    }
    if (pc == 0xf6e8u) {
        const bool failed = ((uint16_t)(cpu->A - 1u) & 0x8000u) != 0u;
        LR(F6E8, F6E8, 0u, 0u);
        LB(F6E9, failed);
        if (failed) {
            LC(F6CF);
        }
        const unsigned selection = Lufia2CardTableReadBankedWramWord(cpu, 0x7184u);
        if (selection > 4u)
            return false;
        LR(F6EB, F6F1, 0u, 0u);
        LR(F6F2, F708, selection * 4u, 0u);
        LC(F70A);
    }
    if (pc == 0xf70du) {
        LR(F70D, F711, 0u, 0u);
        LC(F713);
    }
    if (pc == 0xf716u) {
        const bool more = (uint16_t)(Lufia2CardTableReadBankedWramWord(cpu, 0x7184u) + 1u) != 5u;
        LR(F716, F71E, 0u, 0u);
        LB(F721, more);
        if (more) {
            LC(F6CF);
        }
        return OutcomeAlternateChoicesFinish(clock);
    }
    if (pc == 0xf729u) {
        LR(F729, F73B, 0u, 0u);
        LC(F73D);
    }
    if (pc == 0xf740u) {
        LR(F740, F748, 0u, 0u);
        LC(F74A);
    }
    return pc == 0xf74du;
}

static bool PlanOutcomeAlternatePayout(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xf53cu) {
        LR(F53C, F53F, 0u, 5u);
        for (unsigned line = 0u; line < 5u; ++line) {
            LR(F542, F547, line * 2u, 5u - line);
            LB(F548, line != 4u);
        }
        LC(F54A);
    }
    if (pc == 0xf54du) {
        LC(F54D);
    }
    if (pc == 0xf550u) {
        const bool empty = Lufia2CardTableReadLowWramWord(cpu, 0u) == 0u;
        LR(F550, F550, 0u, 0u);
        LB(F552, !empty);
        if (empty) {
            LR(F554, F554, 0u, 0u);
            return true;
        }
        LR(F557, F55A, 0u, 0u);
        LC(F55D);
    }
    if (pc == 0xf560u) {
        LR(F560, F56E, 0u, 0u);
        LC(F571);
    }
    if (pc == 0xf575u) {
        LR(F575, F577, 0u, 0u);
        LC(F579);
    }
    if (pc == 0xf57cu) {
        LC(F57C);
    }
    if (pc == 0xf57fu) {
        const bool more = (uint16_t)(Lufia2CardTableReadLowWramWord(cpu, 0u) - 1u) != 0u;
        LR(F57F, F581, 0u, 0u);
        LB(F583, more);
        if (more) {
            LC(F55D);
        }
        LC(F585);
    }
    return pc == 0xf588u;
}

static bool OutcomeAlternateFinishColumn(TableOutcomeClock *clock, unsigned column) {
    const CpuState *cpu = clock->call.cpu;
    const unsigned offset = column * 2u;
    const uint16_t speed =
        (uint16_t)(Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7000u + offset)) - 1u);
    const bool ordinary = ((uint16_t)(speed - 5u) & 0x8000u) == 0u;
    LR(F516, F51A, offset, 0u);
    LB(F51D, ordinary);
    if (!ordinary) {
        LR(F51F, F51F, offset, 0u);
    }
    LR(F522, F52E, offset, 0u);
    LC(F531);
}

static bool OutcomeAlternateWaitForColumn(TableOutcomeClock *clock, unsigned column, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const unsigned offset = column * 2u;
    const uint16_t position =
        (uint16_t)(Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7124u + offset)) +
                   Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x712au + offset)));
    const bool below = ((uint16_t)(position - 0x1c00u) & 0x8000u) != 0u;
    if (pc == 0xf4fbu) {
        LR(F4FB, F502, offset, 0u);
        LB(F505, !below);
    } else {
        LR(F50A, F511, offset, 0u);
        LB(F514, below);
    }
    if (below) {
        LC(F507);
    }
    return OutcomeAlternateFinishColumn(clock, column);
}

static bool PlanOutcomeStopAlternate(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xf4c6u) {
        LR(F4C6, F4D4, 0u, 0u);
        LC(F4D7);
    }
    const unsigned column = Lufia2CardTableReadBankedWramWord(cpu, 0x713cu);
    if (column > 2u || cpu->X != column * 2u)
        return false;
    const unsigned offset = column * 2u;
    if (pc == 0xf4dbu) {
        LR(F4DB, F4E8, offset, 0u);
        LC(F4EB);
    }
    if (pc == 0xf4eeu) {
        const bool remaining = (uint16_t)(Lufia2CardTableReadLowWramWord(cpu, 0u) - 1u) != 0u;
        LR(F4EE, F4EE, offset, 0u);
        LB(F4F0, remaining);
        if (remaining) {
            LC(F4EB);
        }
        const bool slowing =
            Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7124u + offset)) != 0x100u;
        LR(F4F2, F4F6, offset, 0u);
        LB(F4F9, slowing);
        if (slowing) {
            LR(F4D4, F4D4, offset, 0u);
            LC(F4D7);
        }
        return OutcomeAlternateWaitForColumn(clock, column, 0xf4fbu);
    }
    if (pc == 0xf50au)
        return OutcomeAlternateWaitForColumn(clock, column, pc);
    if (pc == 0xf534u) {
        const bool remaining = (uint16_t)(Lufia2CardTableReadLowWramWord(cpu, 2u) - 1u) != 0u;
        LR(F534, F537, offset, 0u);
        LB(F539, remaining);
        if (remaining) {
            if (column == 2u)
                return false;
            LR(F4CE, F4D4, (column + 1u) * 2u, 0u);
            LC(F4D7);
        }
        return true;
    }
    return false;
}

static bool OutcomeOrdinaryMatchEnd(TableOutcomeClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    const bool ordinary = Lufia2CardTableReadBankedWramWord(cpu, 0x7170u) == 1u;
    LR(E507, E50A, 0u, 0u);
    LB(E50D, !ordinary);
    if (!ordinary)
        return true;
    const bool more = (uint16_t)(Lufia2CardTableReadBankedWramWord(cpu, 0x7176u) - 1u) != 0u;
    LR(E50F, E50F, 0u, 0u);
    LB(E512, more);
    if (!more) {
        LR(E514, E517, 0u, 0u);
    }
    return true;
}

static bool PlanOutcomeMatches(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe489u) {
        const unsigned selection = Lufia2CardTableReadBankedWramWord(cpu, 0x7184u);
        if (selection < 1u || selection > 3u)
            return false;
        unsigned offset = 0u, remaining = selection == 1u ? 1u : 3u;
        LR(E489, E490, 0u, selection);
        LB(E493, selection == 1u);
        if (selection != 1u) {
            LR(E495, E495, 0u, remaining);
        }
        bool found = false;
        do {
            found = Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7150u + offset)) == 7u;
            LR(E498, E49B, offset, remaining);
            LB(E49E, found);
            if (found)
                break;
            LR(E4A0, E4A2, offset, remaining);
            offset += 2u;
            --remaining;
            LB(E4A3, remaining != 0u);
        } while (remaining);
        if (found) {
            LR(E4A7, E4AC, offset, remaining);
            LB(E4AF, offset != 0u);
            if (!offset) {
                LR(E4B1, E4B4, offset, remaining);
            } else {
                LR(E4B6, E4C2, offset, remaining);
            }
        } else {
            LR(E4A5, E4A5, offset, remaining);
        }
        remaining = selection * 2u - 1u;
        offset = 0u;
        LR(E4C4, E4CB, 0u, remaining);
        do {
            const uint16_t type =
                Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7146u + offset));
            LR(E4CE, E4CE, offset, remaining);
            LB(E4D1, type == 0u);
            if (type) {
                LR(E4D3, E4D3, offset, remaining);
                LB(E4D6, type != 1u);
                const uint16_t symbol =
                    Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7162u + offset));
                if (type == 1u) {
                    LR(E4D8, E4DB, offset, remaining);
                    LB(E4DE, symbol != 7u);
                    if (symbol == 7u) {
                        LR(E4E0, E4E7, offset, remaining);
                        return OutcomeOrdinaryMatchEnd(clock);
                    }
                } else {
                    LR(E4E9, E4EC, offset, remaining);
                    LB(E4ED, symbol != 1u);
                    if (symbol == 1u) {
                        LR(E4EF, E4EF, offset, remaining);
                        LR(E51B, E534, offset, remaining);
                        LC(E535);
                    }
                    LR(E4F2, E4F2, offset, remaining);
                    LB(E4F3, symbol != 2u);
                    if (symbol == 2u) {
                        LR(E4F5, E4F5, offset, remaining);
                        LR(E569, E597, offset, remaining);
                        LC(E59A);
                    }
                    LR(E4F8, E500, offset, remaining);
                    return OutcomeOrdinaryMatchEnd(clock);
                }
            }
            LR(E502, E504, offset, remaining);
            offset += 2u;
            --remaining;
            LB(E505, remaining != 0u);
        } while (remaining);
        return OutcomeOrdinaryMatchEnd(clock);
    }
    if (pc == 0xe539u) {
        LR(E539, E552, cpu->X, cpu->Y);
        LC(E555);
    }
    if (pc == 0xe558u) {
        LC(E558);
    }
    if (pc == 0xe55bu) {
        LC(E55B);
    }
    if (pc == 0xe55eu) {
        LR(E55E, E55E, cpu->X, cpu->Y);
        LC(E561);
    }
    if (pc == 0xe564u) {
        const bool more = (uint16_t)(cpu->A - 1u) != 0u;
        LR(E564, E564, cpu->X, cpu->Y);
        LB(E565, more);
        if (more) {
            LC(E561);
        }
        LR(E567, E567, cpu->X, cpu->Y);
        return true;
    }
    if (pc == 0xe59du) {
        LR(E59D, E5A6, cpu->X, cpu->Y);
        LC(E5A9);
    }
    if (pc == 0xe5acu) {
        LR(E5AC, E5B2, cpu->X, cpu->Y);
        return true;
    }
    return false;
}

static bool OutcomeRoundCounter(TableOutcomeClock *clock) {
    LR(E466, E46F, 0u, 0u);
    LC(E472);
}

static bool PlanOutcomeRoundOutcome(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe416u) {
        uint16_t mode = Lufia2CardTableReadLowWramWord(cpu, 0x1fu);
        LR(E416, E418, 0u, 0u);
        LB(E41A, mode != 0u);
        if (!mode) {
            mode = Lufia2CardTableReadBankedWramWord(cpu, 0x7170u);
            LR(E41C, E41C, 0u, 0u);
            LB(E41F, mode == 0u);
            if (!mode)
                return PlanOutcomeMatches(clock, 0xe489u);
            mode &= 9u;
            LR(E421, E421, 0u, 0u);
            LB(E424, mode != 0u);
            if (mode)
                return PlanOutcomeMatches(clock, 0xe489u);
        }
        const bool below = ((uint16_t)(mode - 7u) & 0x8000u) != 0u;
        LR(E426, E427, 0u, 0u);
        LB(E42A, below);
        if (below) {
            const bool paired = Lufia2CardTableReadBankedWramWord(cpu, 0x7146u) == 2u;
            LR(E451, E454, 0u, 0u);
            LB(E457, paired);
            if (!paired) {
                LR(E459, E45F, 0u, 0u);
                LR(E486, E486, 0u, 0u);
                return true;
            }
        } else {
            LR(E42C, E434, 0u, 0u);
            const bool fixed = Lufia2CardTableReadLowWramWord(cpu, 0x1fu) == 7u;
            LB(E437, fixed);
            if (!fixed) {
                LR(E439, E43C, 0u, 0u);
                LC(E43E);
            }
        }
        LR(E461, E464, 0u, 0u);
        return OutcomeRoundCounter(clock);
    }
    if (pc == 0xe441u) {
        LC(E441);
    }
    if (pc == 0xe444u) {
        LC(E444);
    }
    if (pc == 0xe447u) {
        LR(E447, E44A, 0u, 0u);
        LC(E44C);
    }
    if (pc == 0xe44fu) {
        LR(E44F, E44F, 0u, 0u);
        return OutcomeRoundCounter(clock);
    }
    if (pc == 0xe475u) {
        LR(E475, E47E, 0u, 0u);
        LC(E481);
    }
    if (pc == 0xe484u) {
        LR(E484, E486, 0u, 0u);
        return true;
    }
    return PlanOutcomeMatches(clock, pc);
}

static bool OutcomePayoutFinish(TableOutcomeClock *clock) {
    const bool quiet = Lufia2CardTableReadBankedWramWord(clock->call.cpu, 0x71acu) == 0u;
    LR(E3D8, E3D8, 0u, 0u);
    LB(E3DB, quiet);
    if (!quiet) {
        LC(E3DD);
    }
    return true;
}

static bool OutcomePayoutStep(TableOutcomeClock *clock) {
    const bool full = Lufia2CardTableReadBankedWramWord(clock->call.cpu, 0x71aeu) == 50u;
    LR(E362, E365, 0u, 0u);
    LB(E368, full);
    if (full) {
        LC(E38E);
    }
    LR(E36A, E377, 0u, 0u);
    LC(E37A);
}

static bool PlanOutcomePayout(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe334u) {
        LR(E334, E337, 0u, 5u);
        for (unsigned line = 0u; line < 5u; ++line) {
            LR(E33A, E33F, line * 2u, 5u - line);
            LB(E340, line != 4u);
        }
        LC(E342);
    }
    if (pc == 0xe345u) {
        LC(E345);
    }
    if (pc == 0xe348u) {
        const bool empty = Lufia2CardTableReadLowWramWord(cpu, 0u) == 0u;
        LR(E348, E348, 0u, 0u);
        LB(E34A, !empty);
        if (empty) {
            LR(E34C, E34C, 0u, 0u);
            LB(E34E, Lufia2CardTableReadLowWramWord(cpu, 0x1fu) != 0u);
            LR(E350, E352, 0u, 0u);
            return OutcomePayoutFinish(clock);
        }
        LR(E355, E360, 0u, 0u);
        return OutcomePayoutStep(clock);
    }
    if (pc == 0xe37du) {
        LC(E37D);
    }
    if (pc == 0xe380u) {
        LR(E380, E38C, 0u, 0u);
        LR(E3A8, E3B0, 0u, 0u);
        LC(E3B3);
    }
    if (pc == 0xe391u) {
        LR(E391, E3A1, 0u, 0u);
        LC(E3A4);
    }
    if (pc == 0xe3a8u) {
        LR(E3A8, E3B0, 0u, 0u);
        LC(E3B3);
    }
    if (pc == 0xe3b6u) {
        LR(E3B6, E3BF, 0u, 0u);
        LC(E3C2);
    }
    if (pc == 0xe3c5u) {
        LR(E3C5, E3C9, 0u, 0u);
        LC(E3CB);
    }
    if (pc == 0xe3ceu) {
        const bool more = (uint16_t)(Lufia2CardTableReadLowWramWord(cpu, 2u) + 1u) !=
                          Lufia2CardTableReadLowWramWord(cpu, 0u);
        LR(E3CE, E3D4, 0u, 0u);
        LB(E3D6, more);
        if (more)
            return OutcomePayoutStep(clock);
        return OutcomePayoutFinish(clock);
    }
    if (pc == 0xe3e0u) {
        LR(E3E0, E3E0, 0u, 0u);
        LC(E3E3);
    }
    if (pc == 0xe3e6u) {
        LR(E3E6, E3EF, 0u, 0u);
        LC(E3F2);
    }
    return pc == 0xe3f5u;
}

static bool OutcomeAlternateLines(TableOutcomeClock *clock, unsigned offset, unsigned remaining) {
    const CpuState *cpu = clock->call.cpu;
    if ((offset & 1u) || remaining < 1u || remaining > 5u || offset + remaining * 2u > 10u)
        return false;
    while (remaining) {
        const uint16_t type = Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7146u + offset));
        LR(F5D4, F5D4, offset, remaining);
        LB(F5D7, type == 0u);
        if (type) {
            LR(F5D9, F5D9, offset, remaining);
            LB(F5DC, type != 1u);
            const uint16_t symbol =
                Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7162u + offset));
            if (type == 1u) {
                LR(F5DE, F5E1, offset, remaining);
                LB(F5E4, symbol != 7u);
                if (symbol == 7u) {
                    LR(F5E6, F5ED, offset, remaining);
                }
            } else {
                LR(F5EF, F5F2, offset, remaining);
                LB(F5F3, symbol != 1u);
                if (symbol == 1u) {
                    LR(F5F5, F5FD, offset, remaining);
                    LC(F600);
                }
                LR(F61D, F61D, offset, remaining);
                LB(F61E, symbol != 2u);
                if (symbol == 2u) {
                    LR(F620, F628, offset, remaining);
                    LC(F62B);
                }
                if (symbol < 3u || symbol > 8u)
                    return false;
                LR(F630, F632, offset, remaining);
                unsigned exponent = symbol - 2u;
                do {
                    LR(F635, F635, offset, remaining);
                    --exponent;
                    LB(F637, exponent == 0u);
                    if (exponent) {
                        LR(F639, F63B, offset, remaining);
                    }
                } while (exponent);
                LR(F63D, F640, offset, remaining);
            }
        }
        LR(F642, F644, offset, remaining);
        offset += 2u;
        --remaining;
        LB(F645, remaining != 0u);
    }
    return true;
}

static bool OutcomeAlternateNextLine(TableOutcomeClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    if (cpu->X > 8u || (cpu->X & 1u) || cpu->Y < 1u || cpu->Y > 5u || cpu->X + cpu->Y * 2u > 10u)
        return false;
    LR(F642, F644, cpu->X, cpu->Y);
    LB(F645, cpu->Y != 1u);
    if (cpu->Y == 1u)
        return true;
    return OutcomeAlternateLines(clock, cpu->X + 2u, cpu->Y - 1u);
}

static bool PlanOutcomeCalculateAlternate(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xf5a5u) {
        const unsigned selection = Lufia2CardTableReadBankedWramWord(cpu, 0x7184u);
        if (selection < 1u || selection > 5u || cpu->Y != 0u)
            return false;
        unsigned offset = 0u, row = 0u;
        LR(F5A5, F5AD, 0u, 0u);
        for (unsigned line = 0u; line < selection; ++line) {
            const bool seven =
                Lufia2CardTableReadBankedWramWord(cpu, (uint16_t)(0x7150u + row)) == 7u;
            LR(F5AF, F5B2, offset, row);
            LB(F5B5, !seven);
            if (seven) {
                LR(F5B7, F5BB, offset, row);
            }
            LR(F5BE, F5C2, offset, row);
            offset += 2u;
            row += 2u;
            LB(F5C5, offset != 6u);
            if (offset == 6u) {
                LR(F5C7, F5C7, offset, row);
                row = 2u;
            }
            LR(F5CA, F5CA, offset, row);
            LB(F5CC, line + 1u != selection);
        }
        LR(F5CE, F5D1, offset, row);
        return OutcomeAlternateLines(clock, 0u, selection);
    }
    if (pc == 0xf603u) {
        LC(F603);
    }
    if (pc == 0xf606u) {
        LC(F606);
    }
    if (pc == 0xf609u) {
        LR(F609, F609, 0u, 0u);
        LC(F60C);
    }
    if (pc == 0xf60fu) {
        const bool more = (uint16_t)(cpu->A - 1u) != 0u;
        LR(F60F, F60F, cpu->X, cpu->Y);
        LB(F610, more);
        if (more) {
            LC(F60C);
        }
        LR(F612, F612, cpu->X, cpu->Y);
        LC(F615);
    }
    if (pc == 0xf618u) {
        LC(F618);
    }
    if (pc == 0xf61bu) {
        LR(F61B, F61B, cpu->X, cpu->Y);
        return OutcomeAlternateNextLine(clock);
    }
    if (pc == 0xf62eu) {
        LR(F62E, F62E, cpu->X, cpu->Y);
        return OutcomeAlternateNextLine(clock);
    }
    return false;
}

static bool OutcomeModeFinish(TableOutcomeClock *clock) {
    const bool quiet = Lufia2CardTableReadBankedWramWord(clock->call.cpu, 0x71e2u) == 0u;
    LR(E15D, E15D, 0u, 0u);
    LB(E160, quiet);
    if (quiet)
        return true;
    LR(E162, E16B, 0u, 0u);
    LC(E16E);
}

static bool OutcomeModePickSymbol(TableOutcomeClock *clock) {
    LR(E121, E121, 0u, 0u);
    LC(E124);
}

static bool OutcomeModeOrdinary(TableOutcomeClock *clock) {
    const bool active = (Lufia2CardTableReadBankedWramWord(clock->call.cpu, 0x7170u) & 1u) != 0u;
    LR(E098, E09B, 0u, 0u);
    LB(E09E, active);
    if (active) {
        LR(E0D9, E0E2, 0u, 0u);
        return OutcomeModePickSymbol(clock);
    }
    LR(E0A0, E0A0, 0u, 0u);
    LC(E0A3);
}

static bool OutcomeModeSecondChance(TableOutcomeClock *clock) {
    LR(E022, E028, 0u, 0u);
    LC(E02C);
}

static bool OutcomeModeFirstChance(TableOutcomeClock *clock) {
    LR(DF96, DF9C, 0u, 0u);
    LC(DFA0);
}

static bool OutcomeModeFirstAward(TableOutcomeClock *clock, uint16_t pending) {
    LR(DFD0, DFDF, 0u, 0u);
    LB(DFE2, pending != 1u);
    if (pending == 1u) {
        LR(DFE4, DFE4, 0u, 0u);
        LC(DFE7);
    }
    LR(DFF5, DFF5, 0u, 0u);
    LB(DFF8, pending != 2u);
    if (pending == 2u) {
        LR(DFFA, DFFA, 0u, 0u);
        LC(DFFD);
    }
    LR(E00B, E00B, 0u, 0u);
    LB(E00E, pending != 4u);
    if (pending == 4u) {
        LR(E010, E010, 0u, 0u);
        LC(E013);
    }
    LR(E01F, E01F, 0u, 0u);
    return OutcomeModeFinish(clock);
}

static bool OutcomeModeSecondAward(TableOutcomeClock *clock, uint16_t pending) {
    LR(E05C, E06B, 0u, 0u);
    LB(E06E, pending != 3u);
    if (pending == 3u) {
        LR(E070, E070, 0u, 0u);
        LC(E073);
    }
    LR(E081, E081, 0u, 0u);
    LB(E084, pending != 2u);
    if (pending == 2u) {
        LR(E086, E086, 0u, 0u);
        LC(E089);
    }
    LR(E095, E095, 0u, 0u);
    return OutcomeModeFinish(clock);
}

static bool OutcomeModeStorePending(TableOutcomeClock *clock, uint16_t pc) {
    if (pc == 0xdf6cu) {
        LR(DF6C, DF6F, 0u, 0u);
    } else if (pc == 0xdf71u) {
        LR(DF71, DF74, 0u, 0u);
    } else if (pc == 0xdf76u) {
        LR(DF76, DF79, 0u, 0u);
    } else {
        LR(DF90, DF90, 0u, 0u);
    }
    LR(DF93, DF93, 0u, 0u);
    return OutcomeModeFirstChance(clock);
}

static bool PlanOutcomeMode(TableOutcomeClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const uint16_t pending = Lufia2CardTableReadBankedWramWord(cpu, 0x7172u);
    const uint16_t result = cpu->A;
    if (pc == 0xdedcu) {
        const uint16_t variant = Lufia2CardTableReadBankedWramWord(cpu, 0x7170u);
        LR(DEDC, DEDF, 0u, 0u);
        LB(DEE2, (variant & 6u) == 0u);
        if (variant & 6u) {
            LR(DEE4, DEE4, 0u, 0u);
            return true;
        }
        const uint16_t flags = Lufia2CardTableReadBankedWramWord(cpu, 0x716eu) & 0xff00u;
        LR(DEE7, DEF3, 0u, 0u);
        LB(DEF6, flags != 0x100u);
        if (flags == 0x100u) {
            LR(DEF8, DEFE, 0u, 0u);
            return OutcomeModeFinish(clock);
        }
        LR(DF01, DF01, 0u, 0u);
        LB(DF04, flags != 0x200u);
        if (flags == 0x200u) {
            LR(DF06, DF0C, 0u, 0u);
            return OutcomeModeFinish(clock);
        }
        LR(DF0F, DF0F, 0u, 0u);
        LB(DF12, variant == 0u);
        if (variant) {
            LR(DF14, DF14, 0u, 0u);
            return OutcomeModeOrdinary(clock);
        }
        LR(DF17, DF17, 0u, 0u);
        LB(DF1A, pending != 0u);
        if (pending)
            return OutcomeModeFirstChance(clock);
        const uint16_t deferred = Lufia2CardTableReadBankedWramWord(cpu, 0x7174u);
        LR(DF1C, DF1C, 0u, 0u);
        LB(DF1F, deferred == 0u);
        if (!deferred)
            return OutcomeModeFirstChance(clock);
        LR(DF21, DF24, 0u, 0u);
        LB(DF27, deferred != 1u);
        if (deferred != 1u) {
            LR(DF4D, DF4D, 0u, 0u);
            LC(DF50);
        }
        LR(DF29, DF29, 0u, 0u);
        LC(DF2C);
    }
    if (pc == 0xdf30u) {
        LR(DF30, DF30, 0u, 0u);
        LB(DF33, result != 0u);
        if (result)
            return OutcomeModeFirstChance(clock);
        LR(DF35, DF35, 0u, 0u);
        LC(DF38);
    }
    if (pc == 0xdf3cu) {
        LR(DF3C, DF3C, 0u, 0u);
        LB(DF3F, result == 0u);
        if (!result) {
            LR(DF7B, DF8D, 0u, 0u);
            return OutcomeModeFinish(clock);
        }
        LR(DF41, DF41, 0u, 0u);
        const bool below3 = ((uint16_t)(result - 3u) & 0x8000u) != 0u;
        LB(DF44, below3);
        if (below3)
            return OutcomeModeStorePending(clock, 0xdf76u);
        LR(DF46, DF46, 0u, 0u);
        const bool below5 = ((uint16_t)(result - 5u) & 0x8000u) != 0u;
        LB(DF49, below5);
        if (below5)
            return OutcomeModeStorePending(clock, 0xdf71u);
        LR(DF4B, DF4B, 0u, 0u);
        return OutcomeModeStorePending(clock, 0xdf6cu);
    }
    if (pc == 0xdf54u) {
        LR(DF54, DF54, 0u, 0u);
        LB(DF57, result == 0u);
        if (!result)
            return OutcomeModeStorePending(clock, 0xdf90u);
        LR(DF59, DF59, 0u, 0u);
        const bool below = ((uint16_t)(result - 3u) & 0x8000u) != 0u;
        LB(DF5C, below);
        if (below)
            return OutcomeModeFirstChance(clock);
        LR(DF5E, DF5E, 0u, 0u);
        LC(DF61);
    }
    if (pc == 0xdf65u) {
        LR(DF65, DF65, 0u, 0u);
        const bool below = ((uint16_t)(result - 1u) & 0x8000u) != 0u;
        LB(DF68, below);
        if (below)
            return OutcomeModeStorePending(clock, 0xdf71u);
        LB(DF6A, result == 1u);
        return OutcomeModeStorePending(clock, result == 1u ? 0xdf76u : 0xdf6cu);
    }
    if (pc == 0xdfa4u) {
        LR(DFA4, DFA4, 0u, 0u);
        LB(DFA7, result != 0u);
        if (result)
            return OutcomeModeSecondChance(clock);
        LR(DFA9, DFAD, 0u, 0u);
        LC(DFB0);
    }
    if (pc == 0xdfb4u) {
        LR(DFB4, DFB4, 0u, 0u);
        LB(DFB7, result != 0u);
        if (result)
            return OutcomeModeSecondChance(clock);
        LR(DFB9, DFBC, 0u, 0u);
        LB(DFBF, pending != 5u);
        if (pending != 5u)
            return OutcomeModeFirstAward(clock, pending);
        LR(DFC1, DFC1, 0u, 0u);
        LC(DFC4);
    }
    if (pc == 0xdfc8u) {
        LR(DFC8, DFC8, 0u, 0u);
        LB(DFCB, result != 0u);
        if (result)
            return OutcomeModeSecondChance(clock);
        LR(DFCD, DFCD, 0u, 0u);
        return OutcomeModeFirstAward(clock, 0u);
    }
    if (pc == 0xdfebu || pc == 0xe001u || pc == 0xe017u) {
        const bool first = pc == 0xdfebu;
        const bool keep = first ? result == 0u : ((uint16_t)(result - 2u) & 0x8000u) != 0u;
        if (first) {
            LR(DFEB, DFEB, 0u, 0u);
            LB(DFEE, keep);
        } else if (pc == 0xe001u) {
            LR(E001, E001, 0u, 0u);
            LB(E004, keep);
        } else {
            LR(E017, E017, 0u, 0u);
            LB(E01A, keep);
        }
        if (!keep) {
            if (first) {
                LR(DFF0, DFF3, 0u, 0u);
            } else if (pc == 0xe001u) {
                LR(E006, E009, 0u, 0u);
            } else {
                LR(E01C, E01C, 0u, 0u);
            }
        }
        LR(E01F, E01F, 0u, 0u);
        return OutcomeModeFinish(clock);
    }
    if (pc == 0xe030u) {
        LR(E030, E030, 0u, 0u);
        LB(E033, result != 0u);
        if (result)
            return OutcomeModeOrdinary(clock);
        LR(E035, E039, 0u, 0u);
        LC(E03C);
    }
    if (pc == 0xe040u) {
        LR(E040, E040, 0u, 0u);
        LB(E043, result != 0u);
        if (result)
            return OutcomeModeOrdinary(clock);
        LR(E045, E048, 0u, 0u);
        LB(E04B, pending != 5u);
        if (pending != 5u)
            return OutcomeModeSecondAward(clock, pending);
        LR(E04D, E04D, 0u, 0u);
        LC(E050);
    }
    if (pc == 0xe054u) {
        LR(E054, E054, 0u, 0u);
        LB(E057, result != 0u);
        if (result)
            return OutcomeModeOrdinary(clock);
        LR(E059, E059, 0u, 0u);
        return OutcomeModeSecondAward(clock, 0u);
    }
    if (pc == 0xe077u || pc == 0xe08du) {
        const bool first = pc == 0xe077u;
        if (first) {
            LR(E077, E077, 0u, 0u);
            LB(E07A, result == 0u);
        } else {
            LR(E08D, E08D, 0u, 0u);
            LB(E090, result != 0u);
        }
        if (first ? result != 0u : result == 0u) {
            if (first) {
                LR(E07C, E07F, 0u, 0u);
            } else {
                LR(E092, E092, 0u, 0u);
            }
        }
        LR(E095, E095, 0u, 0u);
        return OutcomeModeFinish(clock);
    }
    if (pc == 0xe0a7u) {
        LR(E0A7, E0A7, 0u, 0u);
        LB(E0AA, result != 4u);
        if (result != 4u) {
            LR(E0E4, E0E4, 0u, 0u);
            LC(E0E7);
        }
        LR(E0AC, E0B0, 0u, 0u);
        LC(E0B3);
    }
    if (pc == 0xe0b7u) {
        LR(E0B7, E0B7, 0u, 0u);
        LB(E0BA, result != 0u);
        if (result) {
            LR(E0E4, E0E4, 0u, 0u);
            LC(E0E7);
        }
        LR(E0BC, E0BC, 0u, 0u);
        LC(E0BF);
    }
    if (pc == 0xe0c3u) {
        LR(E0C3, E0C7, result, 0u);
        LB(E0CA, result != 0u);
        if (!result) {
            LR(E0CC, E0CD, result, 0u);
        }
        LR(E0D0, E0E2, result, 0u);
        return OutcomeModePickSymbol(clock);
    }
    if (pc == 0xe0ebu) {
        LR(E0EB, E0EB, 0u, 0u);
        LB(E0EE, result != 4u);
        if (result != 4u)
            return OutcomeModeFinish(clock);
        LR(E0F0, E0F4, 0u, 0u);
        LC(E0F7);
    }
    if (pc == 0xe0fbu) {
        LR(E0FB, E0FB, 0u, 0u);
        LB(E0FE, result != 0u);
        if (result)
            return OutcomeModeFinish(clock);
        LR(E100, E109, 0u, 0u);
        LC(E10C);
    }
    if (pc == 0xe110u) {
        LR(E110, E110, 0u, 0u);
        LB(E113, result != 2u);
        if (result != 2u)
            return OutcomeModePickSymbol(clock);
        LR(E115, E115, 0u, 0u);
        LC(E118);
    }
    if (pc == 0xe11cu) {
        LR(E11C, E11C, 0u, 0u);
        LB(E11F, result == 100u);
        if (result != 100u)
            return OutcomeModePickSymbol(clock);
        LR(E0BC, E0BC, 0u, 0u);
        LC(E0BF);
    }
    if (pc == 0xe128u) {
        LR(E128, E12F, 0u, 0u);
        LC(E132);
    }
    if (pc == 0xe136u) {
        LR(E136, E136, 0u, 0u);
        LB(E139, result != 4u);
        if (result == 4u) {
            LR(E13B, E141, 0u, 0u);
            return OutcomeModeFinish(clock);
        }
        LR(E143, E143, 0u, 0u);
        LC(E146);
    }
    if (pc == 0xe14au) {
        LR(E14A, E14A, 0u, 0u);
        LB(E14D, result != 4u);
        if (result != 4u)
            return OutcomeModeFinish(clock);
        LR(E14F, E14F, 0u, 0u);
        LC(E152);
    }
    if (pc == 0xe156u) {
        LR(E156, E15A, 0u, 0u);
        return OutcomeModeFinish(clock);
    }
    if (pc == 0xe171u) {
        LR(E171, E17E, 0u, 0u);
        LC(E181);
    }
    if (pc == 0xe184u) {
        LR(E184, E18D, 0u, 0u);
        LC(E190);
    }
    return pc == 0xe193u;
}

#undef LR
#undef LB
#undef LC
static uint64_t TableOutcomeBudget(const TableOutcomeClock *clock) {
    const uint32_t budget = clock->budget;
    return budget + 40u * (budget / 1324u + 1u);
}
static bool TableOutcomeByteLanding(uint32_t pc) {
    switch (pc) {
    case 0x84e3ceu:
    case 0x84f575u:
    case 0x84f57cu:
    case 0x84f57fu:
    case 0x84f6a9u:
    case 0x84f716u: return true;
    default: return false;
    }
}
static bool PrepareTableOutcomeClock(TableOutcomeClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->next = table_outcome_ends[clock->root];
    clock->returning = true;
    clock->budget = 64u;
    if (!cpu->ram || !g_snes || !g_snes->dma || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x28000u || cpu->PB != 0x84u ||
        pc >> 16 != 0x84u || cpu->emulation || cpu->D || cpu->_flag_D || cpu->m_flag > 1u ||
        cpu->x_flag > 1u || clock->call.frame.hrv != 2u || cpu->host_return_valid < 2u ||
        cpu->host_return_valid > 3u || cpu->S < 0x1f20u || cpu->S > 0x1ff7u ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu))
        return false;
    const bool entry = pc == table_outcome_entries[clock->root];
    if ((entry && cpu->host_return_valid != 2u) || cpu->x_flag ||
        cpu->m_flag != (unsigned)TableOutcomeByteLanding(pc))
        return false;
    bool planned;
    switch (clock->root) {
    case LUFIA2_CARD_TABLE_PLAY_SONG: planned = PlanOutcomeSong(clock, (uint16_t)pc); break;
    case LUFIA2_CARD_TABLE_RUN_SELECTED_ROUND:
        planned = PlanOutcomeSelectedRound(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_ROUND_MODE: planned = PlanOutcomeMode(clock, (uint16_t)pc); break;
    case LUFIA2_CARD_TABLE_PAY_ROUND: planned = PlanOutcomePayout(clock, (uint16_t)pc); break;
    case LUFIA2_CARD_TABLE_MARK_PAIRED_LINES:
        planned = PlanOutcomePairMarks(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_UPDATE_ROUND_OUTCOME:
        planned = PlanOutcomeRoundOutcome(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_EVALUATE_MATCHES:
        planned = PlanOutcomeMatches(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_STOP_ALTERNATE_COLUMNS:
        planned = PlanOutcomeStopAlternate(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_PAY_ALTERNATE_ROUND:
        planned = PlanOutcomeAlternatePayout(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_MARK_ALTERNATE_PAIRED_LINES:
        planned = PlanOutcomeAlternatePairMarks(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_CALCULATE_ALTERNATE_PAYOUT:
        planned = PlanOutcomeCalculateAlternate(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_ALTERNATE_LINES:
        planned = PlanOutcomeAlternateChoices(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_TRY_PAY_STAKE: planned = PlanOutcomePayStake(clock, (uint16_t)pc); break;
    default: return false;
    }
    if (!planned)
        return false;
    const uint64_t budget = TableOutcomeBudget(clock);
    return CardTableTimingWindowSupported(cpu, table_outcome_entries[clock->root], budget);
}
static uint8_t TableOutcomeChild(void *context, Lufia2CpuState *state, uint32_t target,
                                 uint32_t site, uint8_t frame_size) {
    TableOutcomeClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    assert(!clock->returning && clock->next == site + frame_size + 1u);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareTableOutcomeClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
                                             clock->call.cpu, landing, landing,
                                             clock->call.frame.entry_s, clock->call.frame.hrv) +
                                         1);
    return 0u;
}
RecompReturn Lufia2TimedCardTableOutcome(CpuState *cpu, Lufia2CardTableOutcomeEntry root) {
    assert((unsigned)root < LUFIA2_CARD_TABLE_OUTCOME_COUNT);
    if (root == LUFIA2_CARD_TABLE_RESTORE_TILEMAP)
        return RestoreCardTableTilemap(cpu);
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    TableOutcomeClock clock;
    clock.root = root;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!PrepareTableOutcomeClock(&clock, table_outcome_entries[root]))
        return Lufia2BridgeFallback(cpu, &frame, table_outcome_entries[root]);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (root) {
    case LUFIA2_CARD_TABLE_PLAY_SONG:
        result = Lufia2SpecialMenuPlaySong(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_RUN_SELECTED_ROUND:
        result = Lufia2CardTableRunSelectedRound(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_ROUND_MODE:
        result = Lufia2CardTableChooseRoundMode(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_PAY_ROUND:
        result = Lufia2CardTablePayRound(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_MARK_PAIRED_LINES:
        result = Lufia2CardTableMarkPairedLines(&memory, &state);
        break;
    case LUFIA2_CARD_TABLE_UPDATE_ROUND_OUTCOME:
        result = Lufia2CardTableUpdateRoundOutcome(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_EVALUATE_MATCHES:
        result = Lufia2CardTableEvaluateMatches(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_STOP_ALTERNATE_COLUMNS:
        result = Lufia2CardTableStopAlternateColumns(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_PAY_ALTERNATE_ROUND:
        result = Lufia2CardTablePayAlternateRound(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_MARK_ALTERNATE_PAIRED_LINES:
        result = Lufia2CardTableMarkAlternatePairedLines(&memory, &state);
        break;
    case LUFIA2_CARD_TABLE_CALCULATE_ALTERNATE_PAYOUT:
        result =
            Lufia2CardTableCalculateAlternatePayout(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_ALTERNATE_LINES:
        result = Lufia2CardTableChooseAlternateLines(&memory, &state, TableOutcomeChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_TRY_PAY_STAKE:
        result = Lufia2CardTableTryPayStake(&memory, &state, TableOutcomeChild, &clock);
        break;
    default: return Lufia2BridgeFallback(cpu, &frame, table_outcome_entries[root]);
    }
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.returning && result.pc == clock.next && clock.span.index == clock.span.count &&
           !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
