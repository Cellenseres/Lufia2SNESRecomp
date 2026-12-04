#include "card_table_symbol.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_TABLE_SYMBOLS)
#include "card_table_span.h"
#include "card_table_symbol_timing.h"
#include "lufia2/card_table.h"
#include "wram_words.h"

static const CardTableEntry entries[LUFIA2_CARD_TABLE_SYMBOL_ENTRY_COUNT] = {
    [LUFIA2_CARD_TABLE_STOP_COLUMN] = {0x84e5b5u, 0x84e63fu},
    [LUFIA2_CARD_TABLE_PREPARE_COLUMN_SYMBOLS] = {0x84e640u, 0x84e672u},
    [LUFIA2_CARD_TABLE_FIND_MATCHING_SYMBOL] = {0x84e673u, 0x84e6c7u},
    [LUFIA2_CARD_TABLE_REMEMBER_ROUND_SYMBOL] = {0x84e817u, 0x84e828u},
    [LUFIA2_CARD_TABLE_BUILD_COLUMN_MATCHES] = {0x84e829u, 0x84e905u},
    [LUFIA2_CARD_TABLE_READ_MATCH_COLUMN] = {0x84e906u, 0x84e91au},
    [LUFIA2_CARD_TABLE_APPEND_MATCH_SYMBOL] = {0x84e91bu, 0x84e929u},
    [LUFIA2_CARD_TABLE_START_COLUMNS] = {0x84e92au, 0x84e9b0u},
};

#define LR(first, last, x, y)                                                                      \
    do {                                                                                           \
        if (!Lufia2CardTableAppendRange(clock, lufia2_card_table_symbol_opcodes,                   \
                                        SYMBOL_PC_##first, SYMBOL_PC_##last, (uint16_t)(x),        \
                                        (uint16_t)(y)))                                            \
            return false;                                                                          \
    } while (0)
#define LB(pc, taken)                                                                              \
    do {                                                                                           \
        if (!Lufia2CardTableAppendBranch(clock, lufia2_card_table_symbol_opcodes, SYMBOL_PC_##pc,  \
                                         taken))                                                   \
            return false;                                                                          \
    } while (0)
#define LC(site)                                                                                   \
    return Lufia2CardTablePlanChild(clock, &lufia2_card_table_symbol_opcodes[SYMBOL_PC_##site])

static bool PlanSymbolPrepare(CardTableClock *clock, uint16_t pc) {
    if (pc != 0xe640u)
        return false;
    const CpuState *cpu = clock->call.cpu;
    const uint16_t column = Lufia2ReadDataBankWramWord(cpu, 0x713cu);
    if (column > 2u)
        return false;
    const uint16_t x = (uint16_t)(column * 2u);
    const uint16_t previous =
        (uint16_t)(Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7000u + x)) - 1u);
    const bool clamped = ((uint16_t)(previous - 5u) & 0x8000u) != 0u;
    LR(E640, E665, x, 0u);
    LB(E668, !clamped);
    if (clamped) {
        LR(E66A, E66A, x, 0u);
    }
    LR(E66D, E671, x, 0u);
    return true;
}

static bool PlanSymbolRemember(CardTableClock *clock, uint16_t pc) {
    if (pc != 0xe817u)
        return false;
    LR(E817, E81A, 0u, 0u);
    for (unsigned row = 0u; row < 3u; ++row) {
        LR(E81D, E825, row * 2u, 3u - row);
        LB(E826, row != 2u);
    }
    return true;
}

static bool PlanSymbolAppend(CardTableClock *clock, uint16_t pc) {
    if (pc != 0xe91bu)
        return false;
    LR(E91B, E927, Lufia2ReadWramWord(clock->call.cpu, 0x22u), clock->call.cpu->Y);
    return true;
}

static bool PlanSymbolReadColumn(CardTableClock *clock, uint16_t pc) {
    switch (pc) {
    case 0xe906u:
        LR(E906, E90A, 0u, 0u);
        LC(E90B);
    case 0xe90eu:
        LR(E90E, E90F, 0u, 0u);
        LC(E910);
    case 0xe913u:
        LR(E913, E916, 0u, 0u);
        LC(E917);
    case 0xe91au:
        return true;
    default:
        return false;
    }
}

static bool PlanSymbolFind(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe673u) {
        LC(E673);
    }
    if (pc == 0xe676u) {
        const uint16_t column = Lufia2ReadDataBankWramWord(cpu, 0x713cu);
        const bool ordinary = (Lufia2ReadWramWord(cpu, 0x0eu) & 8u) == 0u;
        LR(E676, E688, column * 2u, 0u);
        LB(E68B, ordinary);
        if (!ordinary) {
            LR(E68D, E68D, 0u, 0u);
        }
        LR(E690, E690, 0u, 0u);
        LC(E692);
    }
    if (pc != 0xe695u)
        return false;
    const unsigned count = Lufia2ReadDataBankWramWord(cpu, 0x7184u);
    if (count == 0u || count > 7u)
        return false;
    unsigned remaining = count * 2u - 1u;
    unsigned x = 0u;
    LR(E695, E69C, 0u, 0u);
    do {
        const bool type_matches =
            Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7146u + x)) == Lufia2ReadWramWord(cpu, 6u);
        LR(E69F, E6A2, x, remaining);
        LB(E6A4, !type_matches);
        if (type_matches) {
            LR(E6A6, E6AB, x, remaining);
            const bool value_matches = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7162u + x)) ==
                                       Lufia2ReadDataBankWramWord(cpu, 0x716cu);
            LB(E6AE, value_matches);
            if (value_matches)
                return true;
        }
        LR(E6B0, E6B2, x, remaining);
        x += 2u;
        --remaining;
        LB(E6B3, remaining != 0u);
    } while (remaining);
    const uint16_t cursor = Lufia2ReadWramWord(cpu, 0u);
    const uint16_t attempts = Lufia2ReadWramWord(cpu, 4u);
    LR(E6B5, E6BC, cursor, 0u);
    LB(E6BE, attempts != 1u);
    if (attempts != 1u) {
        LC(E692);
    }
    LR(E6C0, E6C5, cursor, 0u);
    return true;
}

static bool PlanSymbolLabels(CardTableClock *clock, uint16_t x, uint16_t y) {
    LR(E613, E618, x, y);
    const bool stopped = Lufia2ReadDataBankWramWord(clock->call.cpu, (uint16_t)(0x7140u + y)) == 0u;
    LB(E61B, stopped);
    if (!stopped) {
        LR(E61D, E620, x, y);
    }
    LR(E622, E633, x, y);
    LC(E635);
}

static bool PlanSymbolStop(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe5b5u) {
        LR(E5B5, E5B5, 0u, 0u);
        LC(E5B8);
    }
    if (pc == 0xe5bbu) {
        LR(E5BB, E5C1, 0u, 0u);
        LC(E5C3);
    }
    if (pc == 0xe60cu) {
        LR(E60C, E612, 0u, 0u);
        return PlanSymbolLabels(clock, 0u, 0u);
    }
    if (pc == 0xe638u) {
        LR(E638, E63A, cpu->X, cpu->Y);
        const uint16_t y = (uint16_t)(cpu->Y + 2u);
        LB(E63D, y != 6u);
        return y == 6u || PlanSymbolLabels(clock, cpu->X, y);
    }
    if (pc != 0xe5c7u && pc != 0xe5e1u)
        return false;
    if (pc == 0xe5c7u && Lufia2ReadDataBankWramWord(cpu, 0x713cu) > 2u)
        return false;
    const uint16_t x =
        pc == 0xe5c7u ? (uint16_t)(Lufia2ReadDataBankWramWord(cpu, 0x713cu) * 2u) : cpu->X;
    const uint16_t candidate = pc == 0xe5c7u ? (uint16_t)(cpu->A + Lufia2ReadWramWord(cpu, 2u))
                                             : Lufia2ReadWramWord(cpu, 2u);
    if (x > 4u || (x & 1u))
        return false;
    const uint16_t next_position =
        (uint16_t)(Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x712au + x)) +
                   Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7124u + x)));
    const bool crossing = ((uint16_t)(next_position - 0x1c00u) & 0x8000u) == 0u;
    if (pc == 0xe5c7u) {
        LR(E5C7, E5D9, x, 0u);
        LB(E5DC, crossing);
    } else {
        LR(E5E1, E5E8, x, 0u);
        LB(E5EB, !crossing);
    }
    if (!crossing) {
        LC(E5DE);
    }
    LR(E5ED, E5ED, x, 0u);
    const bool another = ((uint16_t)(candidate - 1u) & 0x8000u) == 0u;
    LB(E5EF, another);
    if (another) {
        LC(E5DE);
    }
    const uint16_t speed =
        (uint16_t)(Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7000u + x)) - 1u);
    const bool clamped = ((uint16_t)(speed - 5u) & 0x8000u) != 0u;
    LR(E5F1, E5F5, x, 0u);
    LB(E5F8, !clamped);
    if (clamped) {
        LR(E5FA, E5FA, x, 0u);
    }
    LR(E5FD, E606, x, 0u);
    LC(E609);
}

static bool PlanSymbolMatchRows(CardTableClock *clock, bool cleared) {
    const CpuState *cpu = clock->call.cpu;
    LR(E873, E876, 0u, 0u);
    for (unsigned row = 0u; row < 3u; ++row) {
        const unsigned x = row * 2u;
        const uint16_t first =
            cleared ? 0u : Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7150u + x));
        const uint16_t second =
            cleared ? 0u : Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7156u + x));
        const uint16_t third =
            cleared ? 0u : Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x715cu + x));
        const bool pair = first == second || first == third;
        LR(E879, E87C, x, 3u - row);
        LB(E87F, first != second);
        if (first == second) {
            LR(E881, E884, x, 3u - row);
        }
        LR(E887, E887, x, 3u - row);
        LB(E88A, first != third);
        if (first == third) {
            LR(E88C, E88F, x, 3u - row);
        }
        LR(E892, E892, x, 3u - row);
        LB(E895, pair);
        if (!pair) {
            LR(E897, E89A, x, 3u - row);
            LB(E89D, second != third);
            if (second == third) {
                LR(E89F, E8A2, x, 3u - row);
            }
        }
        LR(E8A5, E8A7, x, 3u - row);
        LB(E8A8, row != 2u);
    }
    const uint16_t center = cleared ? 0u : Lufia2ReadDataBankWramWord(cpu, 0x7156u);
    const uint16_t lower_left = cleared ? 0u : Lufia2ReadDataBankWramWord(cpu, 0x7152u);
    const uint16_t upper_right = cleared ? 0u : Lufia2ReadDataBankWramWord(cpu, 0x7160u);
    const bool forward_pair = lower_left == center || lower_left == upper_right;
    LR(E8AA, E8AD, 6u, 0u);
    LB(E8B0, lower_left != center);
    if (lower_left == center) {
        LR(E8B2, E8B5, 6u, 0u);
    }
    LR(E8B8, E8B8, 6u, 0u);
    LB(E8BB, lower_left != upper_right);
    if (lower_left == upper_right) {
        LR(E8BD, E8C0, 6u, 0u);
    }
    LR(E8C3, E8C3, 6u, 0u);
    LB(E8C6, forward_pair);
    if (!forward_pair) {
        LR(E8C8, E8CB, 6u, 0u);
        LB(E8CE, center != upper_right);
        if (center == upper_right) {
            LR(E8D0, E8D3, 6u, 0u);
        }
    }
    LR(E8D6, E8DB, 6u, 0u);
    const uint16_t upper_left = cleared ? 0u : Lufia2ReadDataBankWramWord(cpu, 0x715eu);
    const uint16_t lower_right = cleared ? 0u : Lufia2ReadDataBankWramWord(cpu, 0x7154u);
    const bool backward_pair = upper_left == center || upper_left == lower_right;
    LB(E8DE, upper_left != center);
    if (upper_left == center) {
        LR(E8E0, E8E3, 8u, 0u);
    }
    LR(E8E6, E8E6, 8u, 0u);
    LB(E8E9, upper_left != lower_right);
    if (upper_left == lower_right) {
        LR(E8EB, E8EE, 8u, 0u);
    }
    LR(E8F1, E8F1, 8u, 0u);
    LB(E8F4, backward_pair);
    if (!backward_pair) {
        LR(E8F6, E8F9, 8u, 0u);
        LB(E8FC, center != lower_right);
        if (center == lower_right) {
            LR(E8FE, E901, 8u, 0u);
        }
    }
    LR(E904, E904, 8u, 0u);
    return true;
}

static bool PlanSymbolMatches(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const bool cleared = pc == 0xe829u;
    if (cleared) {
        LR(E829, E837, 0u, 0u);
        for (unsigned n = 0u; n < 19u; ++n) {
            LR(E83A, E83F, n * 2u, 0u);
            LB(E840, n != 18u);
        }
        LR(E842, E842, 0u, 0u);
        const bool empty = Lufia2ReadDataBankWramWord(cpu, 0x717eu) == 0u;
        LB(E845, empty);
        if (!empty) {
            LR(E847, E84A, 0u, 0u);
            LC(E84C);
        }
    } else if (pc != 0xe84fu && pc != 0xe861u && pc != 0xe873u)
        return false;
    if (cleared || pc == 0xe84fu) {
        LR(E84F, E854, 0u, 0u);
        const bool empty = Lufia2ReadDataBankWramWord(cpu, 0x7180u) == 0u;
        LB(E857, empty);
        if (!empty) {
            LR(E859, E85C, 0u, 0u);
            LC(E85E);
        }
    }
    if (cleared || pc == 0xe84fu || pc == 0xe861u) {
        LR(E861, E866, 0u, 0u);
        const bool empty = Lufia2ReadDataBankWramWord(cpu, 0x7182u) == 0u;
        LB(E869, empty);
        if (!empty) {
            LR(E86B, E86E, 0u, 0u);
            LC(E870);
        }
    }
    return PlanSymbolMatchRows(clock, cleared);
}

static bool PlanSymbolStart(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe92au) {
        LR(E92A, E930, 0u, 0u);
        LC(E933);
    }
    if (pc == 0xe936u) {
        LR(E936, E93F, 0u, 0u);
        LC(E942);
    }
    const bool initial = pc == 0xe945u;
    if (!initial && pc != 0xe9aeu)
        return false;
    unsigned finished = initial ? 0u : Lufia2ReadWramWord(cpu, 0u);
    if (finished >= 3u)
        return false;
    if (initial) {
        LR(E945, E962, 0u, 0u);
    } else {
        LR(E9AE, E9AE, 0u, 0u);
    }
    LR(E965, E967, 0u, 0u);
    for (unsigned column = finished; column < 3u; ++column) {
        const unsigned y = column * 2u;
        const uint16_t timer =
            initial ? 8u : Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7130u + y));
        LR(E969, E970, 0u, y);
        LB(E973, timer != 1u);
        if (timer == 1u) {
            const uint16_t x = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7136u + y));
            if (x > 28u || (x & 3u))
                return false;
            const unsigned rom_at = 0x271f5u + x;
            if (rom_at + 3u >= g_snes->cart->romSize)
                return false;
            const uint8_t *table = g_snes->cart->rom + rom_at;
            const uint16_t duration = table[0] | (uint16_t)table[1] << 8;
            LR(E975, E979, x, y);
            LB(E97D, duration == 0u);
            if (duration) {
                LR(E97F, E991, x, y);
            } else {
                LR(E993, E99D, x, y);
                ++finished;
                LB(E9A0, finished == 3u);
                if (finished == 3u)
                    return true;
            }
        }
        LR(E9A2, E9A6, 0u, y);
        LB(E9A9, column != 2u);
    }
    LC(E9AB);
}

#undef LR
#undef LB
#undef LC
static bool PrepareTableSymbolClock(CardTableClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const CardTableEntry *binding = &entries[clock->root];
    Lufia2CardTableStartPlan(clock, binding->return_pc);
    if (!Lufia2CardTableCallSupported(&clock->call, pc))
        return false;
    const bool entry = pc == binding->entry;
    if ((entry && cpu->host_return_valid != 2u) || cpu->x_flag || cpu->m_flag)
        return false;
    bool planned;
    switch (clock->root) {
    case LUFIA2_CARD_TABLE_STOP_COLUMN:
        planned = PlanSymbolStop(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_PREPARE_COLUMN_SYMBOLS:
        planned = PlanSymbolPrepare(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_FIND_MATCHING_SYMBOL:
        planned = PlanSymbolFind(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_REMEMBER_ROUND_SYMBOL:
        planned = PlanSymbolRemember(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_BUILD_COLUMN_MATCHES:
        planned = PlanSymbolMatches(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_READ_MATCH_COLUMN:
        planned = PlanSymbolReadColumn(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_APPEND_MATCH_SYMBOL:
        planned = PlanSymbolAppend(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_START_COLUMNS:
        planned = PlanSymbolStart(clock, (uint16_t)pc);
        break;
    default:
        return false;
    }
    return planned && Lufia2CardTableTimingWindowSupported(cpu, binding->entry,
                                                           Lufia2CardTableSpanBudget(&clock->span));
}

static uint8_t TableSymbolChild(void *context, Lufia2CpuState *state, uint32_t target,
                                uint32_t site, uint8_t frame_size) {
    return Lufia2CardTableRunChild(context, state, target, site, frame_size,
                                   PrepareTableSymbolClock);
}

RecompReturn Lufia2TimedCardTableSymbol(CpuState *cpu, Lufia2CardTableSymbolEntry root) {
    assert((unsigned)root < LUFIA2_CARD_TABLE_SYMBOL_ENTRY_COUNT);
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    CardTableClock clock;
    clock.root = root;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!PrepareTableSymbolClock(&clock, entries[root].entry))
        return Lufia2BridgeFallback(cpu, &frame, entries[root].entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (root) {
    case LUFIA2_CARD_TABLE_STOP_COLUMN:
        result = Lufia2CardTableStopColumn(&memory, &state, TableSymbolChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_PREPARE_COLUMN_SYMBOLS:
        result = Lufia2CardTablePrepareColumnSymbols(&memory, &state);
        break;
    case LUFIA2_CARD_TABLE_FIND_MATCHING_SYMBOL:
        result = Lufia2CardTableFindMatchingSymbol(&memory, &state, TableSymbolChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_REMEMBER_ROUND_SYMBOL:
        result = Lufia2CardTableRememberRoundSymbol(&memory, &state);
        break;
    case LUFIA2_CARD_TABLE_BUILD_COLUMN_MATCHES:
        result = Lufia2CardTableBuildColumnMatches(&memory, &state, TableSymbolChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_READ_MATCH_COLUMN:
        result = Lufia2CardTableReadMatchColumn(&memory, &state, TableSymbolChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_APPEND_MATCH_SYMBOL:
        result = Lufia2CardTableAppendMatchSymbol(&memory, &state);
        break;
    case LUFIA2_CARD_TABLE_START_COLUMNS:
        result = Lufia2CardTableStartColumns(&memory, &state, TableSymbolChild, &clock);
        break;
    default:
        return Lufia2BridgeFallback(cpu, &frame, entries[root].entry);
    }
    return Lufia2CardTableFinishSpan(&clock, &state, result);
}
#endif
