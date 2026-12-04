#include "card_table_search.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_TABLE_SEARCH)
#include "card_table_span.h"
#include "card_table_search_timing.h"
#include "lufia2/card_table.h"
#include "wram_words.h"

static const CardTableEntry entries[LUFIA2_CARD_TABLE_SEARCH_ENTRY_COUNT] = {
    [LUFIA2_CARD_TABLE_CHOOSE_PREFERRED_SYMBOL] = {0x84e6c8u, 0x84e74eu},
    [LUFIA2_CARD_TABLE_CHOOSE_SINGLE_MATCH] = {0x84e74fu, 0x84e772u},
    [LUFIA2_CARD_TABLE_CHOOSE_DOUBLE_MATCH] = {0x84e773u, 0x84e7cfu},
    [LUFIA2_CARD_TABLE_SCAN_SEVENTH_SYMBOL] = {0x84e7efu, 0x84e816u},
};

#define LR(first, last, x, y)                                                                      \
    do {                                                                                           \
        if (!Lufia2CardTableAppendRange(clock, lufia2_card_table_search_opcodes,                   \
                                        SEARCH_PC_##first, SEARCH_PC_##last, (uint16_t)(x),        \
                                        (uint16_t)(y)))                                            \
            return false;                                                                          \
    } while (0)
#define LB(pc, taken)                                                                              \
    do {                                                                                           \
        if (!Lufia2CardTableAppendBranch(clock, lufia2_card_table_search_opcodes, SEARCH_PC_##pc,  \
                                         taken))                                                   \
            return false;                                                                          \
    } while (0)
#define LC(site)                                                                                   \
    return Lufia2CardTablePlanChild(clock, &lufia2_card_table_search_opcodes[SEARCH_PC_##site])

static bool SearchSourceReady(const CpuState *cpu) {
    const uint16_t source = Lufia2ReadWramWord(cpu, 8u);
    return source == 0u || source == 58u || source == 116u;
}

static bool SearchSymbol(const CpuState *cpu, uint16_t y, uint16_t *symbol) {
    const uint32_t address = ((uint32_t)cpu->DB << 16) + 0x7006u + y;
    if (address < 0x7e0000u || address >= 0x7fffffu)
        return false;
    const uint32_t offset = address - 0x7e0000u;
    *symbol = (uint16_t)((cpu->ram[offset] | (uint16_t)cpu->ram[offset + 1u] << 8) + 1u);
    return true;
}

static bool PlanSearchPreferredEnd(CardTableClock *clock) {
    LR(E745, E747, 0u, 0u);
    const bool ordinary = (Lufia2ReadWramWord(clock->call.cpu, 0x0eu) & 8u) == 0u;
    LB(E74A, ordinary);
    if (!ordinary) {
        LR(E74C, E74C, 0u, 0u);
    }
    return true;
}

static bool PlanSearchPreferred(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe6c8u) {
        LC(E6C8);
    }
    if (pc == 0xe745u)
        return PlanSearchPreferredEnd(clock);
    if (pc == 0xe6d5u) {
        LR(E6D5, E6D5, 0u, 0u);
        return PlanSearchPreferredEnd(clock);
    }
    if (pc != 0xe6cbu)
        return false;
    const uint16_t mode = Lufia2ReadDataBankWramWord(cpu, 0x716eu);
    LR(E6CB, E6CD, 0u, 0u);
    LB(E6D0, mode != 0u);
    if (!mode) {
        LC(E6D2);
    }
    const uint16_t cursor = Lufia2ReadWramWord(cpu, 0u);
    const unsigned count = Lufia2ReadDataBankWramWord(cpu, 0x7184u);
    if (cursor > 25u || count < 1u || count > 3u || !SearchSourceReady(cpu))
        return false;
    LR(E6D7, E6DD, count, 0u);
    LB(E6E0, count == 1u);
    if (count != 1u) {
        LR(E6E2, E6E2, count, 0u);
    }
    uint16_t y = (uint16_t)((cursor + 1u + (count != 1u)) * 2u + Lufia2ReadWramWord(cpu, 8u));
    LR(E6E3, E6EB, count, y);
    LB(E6EE, (mode & 0xff00u) == 0u);
    if (mode & 0xff00u) {
        LR(E6F0, E6F6, count, y);
        uint16_t symbol;
        if (!SearchSymbol(cpu, y, &symbol))
            return false;
        const bool seventh = symbol == 7u;
        LB(E6F9, seventh);
        if (seventh)
            return PlanSearchPreferredEnd(clock);
        LR(E6FB, E6FB, count, y);
    }
    LR(E6FD, E700, count, y);
    LB(E703, count == 1u);
    unsigned remaining = count == 1u ? 1u : 3u;
    if (count != 1u) {
        LR(E705, E705, remaining, y);
    }
    const uint16_t mask = Lufia2ReadWramWord(cpu, 0x0eu);
    const uint16_t desired = Lufia2ReadDataBankWramWord(cpu, 0x716cu);
    do {
        LR(E708, E70E, remaining, y);
        uint16_t symbol;
        if (!SearchSymbol(cpu, y, &symbol))
            return false;
        const bool matched = (symbol & mask) == desired;
        LB(E711, matched);
        if (matched)
            return PlanSearchPreferredEnd(clock);
        LR(E713, E715, remaining, y);
        y = (uint16_t)(y - 2u);
        --remaining;
        LB(E716, remaining != 0u);
    } while (remaining);
    LR(E718, E71D, 0u, y);
    LB(E720, (mask & 8u) == 0u);
    remaining = (mask & 8u) ? 10u : 5u;
    if (mask & 8u) {
        LR(E722, E722, remaining, y);
    }
    LR(E725, E728, remaining, y);
    unsigned attempts = 4u;
    do {
        LR(E72A, E732, remaining, y);
        uint16_t symbol;
        if (!SearchSymbol(cpu, y, &symbol))
            return false;
        const bool matched = (symbol & mask) == desired;
        LB(E735, matched);
        if (matched)
            return PlanSearchPreferredEnd(clock);
        LR(E737, E739, remaining, y);
        y = (uint16_t)(y - 2u);
        const bool nonnegative = attempts != 0u;
        LB(E73B, nonnegative);
        if (nonnegative)
            --attempts;
        else {
            LR(E73D, E73D, remaining, y);
        }
        LR(E73F, E73F, remaining, y);
        --remaining;
        LB(E740, remaining != 0u);
    } while (remaining);
    LC(E742);
}

static bool PlanSearchSingle(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe74fu) {
        LC(E74F);
    }
    if (pc == 0xe770u) {
        LR(E770, E770, 0u, 0u);
        return true;
    }
    if (pc == 0xe752u) {
        LR(E752, E752, 0u, 0u);
        const bool disabled = Lufia2ReadDataBankWramWord(cpu, 0x716eu) == 0u;
        LB(E755, disabled);
        if (!disabled) {
            LR(E757, E75A, 0u, 0u);
            LC(E75C);
        }
    } else if (pc == 0xe75fu) {
        LR(E75F, E75F, 0u, 0u);
        const bool found = Lufia2ReadWramWord(cpu, 0x0bu) == 0u;
        LB(E761, found);
        if (found) {
            LR(E770, E770, 0u, 0u);
            return true;
        }
        LR(E763, E766, 0u, 0u);
        const bool low_mode = (Lufia2ReadDataBankWramWord(cpu, 0x716eu) & 0xff00u) == 0u;
        LB(E769, low_mode);
        if (low_mode) {
            LR(E770, E770, 0u, 0u);
            return true;
        }
    } else
        return false;
    LR(E76B, E76B, 0u, 0u);
    LC(E76D);
}

static bool PlanSearchDouble(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe773u) {
        LC(E773);
    }
    if (pc == 0xe776u) {
        LR(E776, E776, 0u, 0u);
        const bool disabled = Lufia2ReadDataBankWramWord(cpu, 0x716eu) == 0u;
        LB(E779, disabled);
        if (disabled) {
            LC(E792);
        }
        LR(E77B, E77E, 0u, 0u);
        LC(E780);
    }
    if (pc == 0xe783u) {
        LR(E783, E786, 0u, 0u);
        const bool low_mode = (Lufia2ReadDataBankWramWord(cpu, 0x716eu) & 0xff00u) == 0u;
        LB(E789, low_mode);
        if (low_mode) {
            LR(E7D0, E7D3, 0u, 0u);
            for (unsigned row = 0u; row < 5u; ++row) {
                const unsigned x = row * 2u;
                const bool pair = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7146u + x)) == 2u;
                LR(E7D6, E7D9, x, 5u - row);
                LB(E7DC, !pair);
                if (pair) {
                    const bool unit =
                        Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7162u + x)) == 1u;
                    LR(E7DE, E7E1, x, 5u - row);
                    LB(E7E4, !unit);
                    if (unit) {
                        LR(E7E6, E7E6, x, 5u - row);
                    }
                }
                LR(E7E8, E7EA, x, 5u - row);
                LB(E7EB, row != 4u);
            }
            LR(E7ED, E7ED, 0u, 0u);
            LR(E7CD, E7CD, 0u, 0u);
            return true;
        }
        LR(E78B, E78B, 0u, 0u);
        const bool found = Lufia2ReadWramWord(cpu, 0x0bu) == 0u;
        LB(E78D, found);
        if (found) {
            LR(E7CD, E7CD, 0u, 0u);
            return true;
        }
        LC(E78F);
    }
    if (pc == 0xe792u) {
        LC(E792);
    }
    if (pc == 0xe795u) {
        const unsigned column = Lufia2ReadDataBankWramWord(cpu, 0x713cu);
        if (column > 2u)
            return false;
        LR(E795, E7A5, column * 2u, 0u);
        LC(E7A7);
    }
    if (pc == 0xe7c0u) {
        LR(E7C0, E7C0, 0u, 0u);
        LR(E7CD, E7CD, 0u, 0u);
        return true;
    }
    if (pc != 0xe7aau)
        return false;
    LR(E7AA, E7AD, 0u, 0u);
    for (unsigned row = 0u; row < 5u; ++row) {
        const unsigned x = row * 2u;
        const bool pair = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7146u + x)) == 2u;
        LR(E7B0, E7B3, x, 5u - row);
        LB(E7B6, pair);
        if (pair) {
            const uint16_t cursor = Lufia2ReadWramWord(cpu, 0u);
            if (cursor > 4u || cursor & 1u)
                return false;
            LR(E7C2, E7C9, cursor, 0u);
            const bool another = Lufia2ReadWramWord(cpu, 4u) != 1u;
            LB(E7CB, another);
            if (another) {
                LC(E7A7);
            }
            LR(E7CD, E7CD, 0u, 0u);
            return true;
        }
        LR(E7B8, E7BA, x, 5u - row);
        LB(E7BB, row != 4u);
    }
    LC(E7BD);
}

static bool PlanSearchSeventh(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe7efu) {
        LR(E7EF, E7F1, 0u, 0u);
        LC(E7F3);
    }
    if (pc != 0xe7f6u || cpu->A > 25u || !SearchSourceReady(cpu))
        return false;
    uint16_t y = (uint16_t)((cpu->A + 2u) * 2u + Lufia2ReadWramWord(cpu, 8u));
    LR(E7F6, E7FD, 0u, y);
    for (unsigned left = 3u; left > 0u; --left) {
        LR(E800, E806, left, y);
        uint16_t symbol;
        if (!SearchSymbol(cpu, y, &symbol))
            return false;
        const bool seventh = symbol == 7u;
        LB(E809, seventh);
        if (seventh) {
            LR(E814, E814, left, y);
            return true;
        }
        LR(E80B, E80D, left, y);
        y = (uint16_t)(y - 2u);
        LB(E80E, left != 1u);
    }
    LR(E810, E814, 0u, y);
    return true;
}

#undef LR
#undef LB
#undef LC
static bool PrepareTableSearchClock(CardTableClock *clock, uint32_t pc) {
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
    case LUFIA2_CARD_TABLE_CHOOSE_PREFERRED_SYMBOL:
        planned = PlanSearchPreferred(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_SINGLE_MATCH:
        planned = PlanSearchSingle(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_DOUBLE_MATCH:
        planned = PlanSearchDouble(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_SCAN_SEVENTH_SYMBOL:
        planned = PlanSearchSeventh(clock, (uint16_t)pc);
        break;
    default:
        return false;
    }
    return planned && Lufia2CardTableTimingWindowSupported(cpu, binding->entry,
                                                           Lufia2CardTableSpanBudget(&clock->span));
}

static uint8_t TableSearchChild(void *context, Lufia2CpuState *state, uint32_t target,
                                uint32_t site, uint8_t frame_size) {
    return Lufia2CardTableRunChild(context, state, target, site, frame_size,
                                   PrepareTableSearchClock);
}

RecompReturn Lufia2TimedCardTableSearch(CpuState *cpu, Lufia2CardTableSearchEntry root) {
    assert((unsigned)root < LUFIA2_CARD_TABLE_SEARCH_ENTRY_COUNT);
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    CardTableClock clock;
    clock.root = root;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!PrepareTableSearchClock(&clock, entries[root].entry))
        return Lufia2BridgeFallback(cpu, &frame, entries[root].entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (root) {
    case LUFIA2_CARD_TABLE_CHOOSE_PREFERRED_SYMBOL:
        result = Lufia2CardTableChoosePreferredSymbol(&memory, &state, TableSearchChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_SINGLE_MATCH:
        result = Lufia2CardTableChooseSingleMatch(&memory, &state, TableSearchChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_DOUBLE_MATCH:
        result = Lufia2CardTableChooseDoubleMatch(&memory, &state, TableSearchChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_SCAN_SEVENTH_SYMBOL:
        result = Lufia2CardTableScanSeventhSymbol(&memory, &state, TableSearchChild, &clock);
        break;
    default:
        return Lufia2BridgeFallback(cpu, &frame, entries[root].entry);
    }
    return Lufia2CardTableFinishSpan(&clock, &state, result);
}
#endif
