#include "card_table_round.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_TABLE_ROUNDS)
#include "card_table_span.h"
#include "card_table_round_timing.h"
#include "lufia2/card_table.h"
#include "lufia2/menu_command.h"
#include "wram_words.h"

static const CardTableEntry entries[LUFIA2_CARD_TABLE_ROUND_ENTRY_COUNT] = {
    [LUFIA2_CARD_TABLE_CONSUME_COMMAND] = {0x849f1au, 0x849fffu},
    [LUFIA2_CARD_TABLE_REFRESH_ROUND_NUMBER] = {0x84dc60u, 0x84dc86u},
    [LUFIA2_CARD_TABLE_ADVANCE_ROUND] = {0x84dc87u, 0x84dd29u},
    [LUFIA2_CARD_TABLE_CHOOSE_ROUND_COLUMN] = {0x84de6eu, 0x84deb8u},
};

#define LR(first, last, x, y)                                                                      \
    do {                                                                                           \
        if (!Lufia2CardTableAppendRange(clock, lufia2_card_table_round_opcodes, ROUND_PC_##first,  \
                                        ROUND_PC_##last, (uint16_t)(x), (uint16_t)(y)))            \
            return false;                                                                          \
    } while (0)
#define LB(pc, taken)                                                                              \
    do {                                                                                           \
        if (!Lufia2CardTableAppendBranch(clock, lufia2_card_table_round_opcodes, ROUND_PC_##pc,    \
                                         taken))                                                   \
            return false;                                                                          \
    } while (0)
#define LC(site)                                                                                   \
    return Lufia2CardTablePlanChild(clock, &lufia2_card_table_round_opcodes[ROUND_PC_##site])

typedef struct RoundKeyTiming {
    unsigned first, armed_branch, held_first, held_branch, consumed_first, consumed_last;
    uint8_t armed, held, mask;
} RoundKeyTiming;

static bool PlanRoundKeyGroup(CardTableClock *clock, const RoundKeyTiming *keys, unsigned count) {
    const CpuState *cpu = clock->call.cpu;
    for (unsigned n = 0u; n < count; ++n) {
        const RoundKeyTiming *key = keys + n;
        const bool armed = (cpu->ram[key->armed] & key->mask) != 0u;
        if (!Lufia2CardTableAppendRange(clock, lufia2_card_table_round_opcodes, key->first,
                                        key->armed_branch - 1u, 0u, 0u) ||
            !Lufia2CardTableAppendBranch(clock, lufia2_card_table_round_opcodes, key->armed_branch,
                                         !armed))
            return false;
        if (!armed)
            continue;
        const bool held = (cpu->ram[key->held] & key->mask) != 0u;
        if (!Lufia2CardTableAppendRange(clock, lufia2_card_table_round_opcodes, key->held_first,
                                        key->held_branch - 1u, 0u, 0u) ||
            !Lufia2CardTableAppendBranch(clock, lufia2_card_table_round_opcodes, key->held_branch,
                                         !held))
            return false;
        if (!held)
            continue;
        return Lufia2CardTableAppendRange(clock, lufia2_card_table_round_opcodes,
                                          key->consumed_first, key->consumed_last, 0u, 0u);
    }
    return true;
}

#define RK(first, armed, held, branch, used, last, latch, buttons, mask)                           \
    {ROUND_PC_##first,                                                                             \
     ROUND_PC_##armed,                                                                             \
     ROUND_PC_##held,                                                                              \
     ROUND_PC_##branch,                                                                            \
     ROUND_PC_##used,                                                                              \
     ROUND_PC_##last,                                                                              \
     latch,                                                                                        \
     buttons,                                                                                      \
     mask}

static bool PlanRoundCommand(CardTableClock *clock, uint16_t pc) {
    static const RoundKeyTiming directions[] = {
        RK(9F1F, 9F23, 9F25, 9F29, 9F2B, 9F2F, 0x4bu, 0x47u, 8u),
        RK(9F32, 9F36, 9F38, 9F3C, 9F3E, 9F42, 0x4bu, 0x47u, 4u),
        RK(9F45, 9F49, 9F4B, 9F4F, 9F51, 9F55, 0x4bu, 0x47u, 1u),
        RK(9F58, 9F5C, 9F5E, 9F62, 9F64, 9F66, 0x4bu, 0x47u, 2u)};
    static const RoundKeyTiming buttons[] = {
        RK(9F69, 9F6D, 9F6F, 9F73, 9F75, 9F79, 0x4au, 0x46u, 0x80u),
        RK(9F7C, 9F80, 9F82, 9F86, 9F88, 9F8C, 0x4bu, 0x47u, 0x80u),
        RK(9F8F, 9F93, 9F95, 9F99, 9F9B, 9F9F, 0x4bu, 0x47u, 0x40u),
        RK(9FA2, 9FA6, 9FA8, 9FAC, 9FAE, 9FB2, 0x4au, 0x46u, 0x40u),
        RK(9FB5, 9FB9, 9FBB, 9FBF, 9FC1, 9FC5, 0x4au, 0x46u, 0x20u),
        RK(9FC8, 9FCC, 9FCE, 9FD2, 9FD4, 9FD8, 0x4au, 0x46u, 0x10u),
        RK(9FDB, 9FDF, 9FE1, 9FE5, 9FE7, 9FEB, 0x4bu, 0x47u, 0x20u),
        RK(9FEE, 9FF2, 9FF4, 9FF8, 9FFA, 9FFC, 0x4bu, 0x47u, 0x10u)};
    if (pc != 0x9f1au)
        return false;
    LR(9F1A, 9F1D, 0u, 0u);
    if (!PlanRoundKeyGroup(clock, directions, 4u))
        return false;
    LR(9F68, 9F68, 0u, 0u);
    if (!PlanRoundKeyGroup(clock, buttons, 8u))
        return false;
    LR(9FFE, 9FFE, 0u, 0u);
    return true;
}
#undef RK

static bool PlanRoundNumber(CardTableClock *clock, uint16_t pc) {
    switch (pc) {
    case 0xdc60u:
        LR(DC60, DC63, 0u, 0u);
        LB(DC66, (Lufia2ReadDataBankWramWord(clock->call.cpu, 0x7170u) & 8u) == 0u);
        if (!(Lufia2ReadDataBankWramWord(clock->call.cpu, 0x7170u) & 8u))
            return true;
        LR(DC68, DC71, 0u, 0u);
        LC(DC74);
    case 0xdc77u:
        LR(DC77, DC80, 0u, 0u);
        LC(DC83);
    case 0xdc86u:
        return true;
    default:
        return false;
    }
}

static bool PlanRoundColumn(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xde6eu) {
        LC(DE6E);
    }
    if (pc == 0xde71u) {
        LC(DE71);
    }
    if (pc != 0xde74u)
        return false;
    const unsigned command = cpu->A;
    LR(DE74, DE74, 0u, 0u);
    LB(DE77, command != 1u);
    if (command == 1u) {
        LR(DE79, DE79, 0u, 0u);
        LB(DE7C, Lufia2ReadDataBankWramWord(cpu, 0x7128u) == 0u);
        if (Lufia2ReadDataBankWramWord(cpu, 0x7128u)) {
            LR(DE7E, DE81, 0u, 0u);
            LR(DEB5, DEB5, 0u, 0u);
            return true;
        }
    } else {
        LR(DE83, DE83, 0u, 0u);
        LB(DE86, command != 4u);
        if (command == 4u) {
            LR(DE88, DE88, 0u, 0u);
            LB(DE8B, Lufia2ReadDataBankWramWord(cpu, 0x7126u) == 0u);
            if (Lufia2ReadDataBankWramWord(cpu, 0x7126u)) {
                LR(DE8D, DE90, 0u, 0u);
                LR(DEB5, DEB5, 0u, 0u);
                return true;
            }
        } else {
            LR(DE92, DE92, 0u, 0u);
            LB(DE95, command != 3u);
            if (command == 3u) {
                LR(DE97, DE97, 0u, 0u);
                LB(DE9A, Lufia2ReadDataBankWramWord(cpu, 0x7124u) == 0u);
                if (Lufia2ReadDataBankWramWord(cpu, 0x7124u)) {
                    LR(DE9C, DE9F, 0u, 0u);
                    LR(DEB5, DEB5, 0u, 0u);
                    return true;
                }
            } else {
                LR(DEA1, DEA1, 0u, 0u);
                LB(DEA4, command != 6u);
                if (command != 6u) {
                    LC(DE6E);
                }
            }
        }
    }
    LR(DEA6, DEA6, 0u, 0u);
    for (unsigned slot = 0u; slot < 3u; ++slot) {
        const bool active = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7124u + slot * 2u)) != 0u;
        LR(DEA9, DEA9, slot * 2u, 0u);
        LB(DEAC, active);
        if (active) {
            LR(DEB2, DEB5, slot * 2u, 0u);
            return true;
        }
        LR(DEAE, DEB0, slot * 2u, 0u);
    }
    return false;
}

static bool PlanRoundPassEnd(CardTableClock *clock) {
    const unsigned passes = Lufia2ReadWramWord(clock->call.cpu, 0x30u);
    if (!passes || passes > 2u)
        return false;
    LR(DE05, DE0A, 0u, 0u);
    LB(DE0C, passes != 1u);
    if (passes != 1u) {
        LC(DDA8);
    }
    LR(DE0E, DE11, 0u, 0u);
    LC(DE13);
}

static bool PlanRoundOrdinaryScan(CardTableClock *clock, uint16_t x, uint16_t y) {
    if (!x || x > 12u)
        return false;
    do {
        const bool marked =
            (Lufia2ReadDataBankWramWord(clock->call.cpu, (uint16_t)(0x7006u + y)) & 8u) != 0u;
        LR(DD10, DD13, x, y);
        LB(DD16, marked);
        if (marked) {
            LC(DD1F);
        }
        LR(DD18, DD1C, x, y);
        --x;
        y = (uint16_t)(y - 2u);
        LB(DD1D, x != 0u);
    } while (x);
    LC(DD1F);
}

static bool PlanRoundOrdinaryDraw(CardTableClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    if (cpu->A > 127u)
        return false;
    const uint16_t y = (uint16_t)((cpu->A + 1u) * 2u + Lufia2ReadWramWord(cpu, 8u));
    LR(DCE1, DCEC, 0u, y);
    LB(DCEF, Lufia2ReadWramWord(cpu, 0x0eu) == 7u);
    if (Lufia2ReadWramWord(cpu, 0x0eu) == 7u)
        return PlanRoundOrdinaryScan(clock, 12u, y);
    LR(DCF1, DCF1, 0u, 0u);
    LC(DCF4);
}

static bool PlanRoundSpecialStart(CardTableClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    LR(DD2A, DD2A, 0u, 0u);
    LB(DD2D, Lufia2ReadDataBankWramWord(cpu, 0x7178u) != 1u);
    if (Lufia2ReadDataBankWramWord(cpu, 0x7178u) == 1u) {
        LR(DD2F, DD35, 0u, 0u);
        LC(DD38);
    }
    LR(DD5E, DD5E, 0u, 0u);
    LB(DD61, Lufia2ReadDataBankWramWord(cpu, 0x7176u) != 1u);
    if (Lufia2ReadDataBankWramWord(cpu, 0x7176u) == 1u) {
        LR(DD63, DD8E, 0u, 0u);
        return true;
    }
    LC(DD90);
}

static bool PlanRoundOrdinaryStart(CardTableClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    LR(DC92, DC95, 0u, 0u);
    LB(DC98, Lufia2ReadDataBankWramWord(cpu, 0x7176u) != 1u);
    if (Lufia2ReadDataBankWramWord(cpu, 0x7176u) != 1u) {
        LR(DCD4, DCD7, 0u, 0u);
        LC(DCD9);
    }
    LR(DC9A, DC9A, 0u, 0u);
    LB(DC9D, Lufia2ReadDataBankWramWord(cpu, 0x717cu) != 1u);
    if (Lufia2ReadDataBankWramWord(cpu, 0x717cu) != 1u) {
        LR(DCAD, DCB9, 0u, 0u);
        LC(DCBC);
    }
    LR(DC9F, DCAB, 0u, 0u);
    LR(DCCD, DCD7, 0u, 0u);
    LC(DCD9);
}

static bool PlanRoundMatchSearch(CardTableClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    const unsigned count = Lufia2ReadDataBankWramWord(cpu, 0x7184u),
                   attempts = Lufia2ReadWramWord(cpu, 0x1cu);
    if (!count || count > 7u || !attempts || attempts > 7u)
        return false;
    uint16_t x = 0u, y = (uint16_t)(count * 2u - 1u);
    LR(DDC9, DDD0, 0u, 0u);
    do {
        const bool match = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7146u + x)) ==
                           Lufia2ReadWramWord(cpu, 0x2au);
        LR(DDD3, DDD6, x, y);
        LB(DDD8, !match);
        if (match) {
            const bool enough =
                (int16_t)(Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7162u + x)) - 3u) >= 0;
            LR(DDDA, DDE0, x, y);
            LB(DDE3, enough);
            if (enough)
                return PlanRoundPassEnd(clock);
        }
        LR(DDE5, DDE7, x, y);
        x = (uint16_t)(x + 2u);
        --y;
        LB(DDE8, y != 0u);
    } while (y);
    LR(DDEA, DDF1, Lufia2ReadWramWord(cpu, 0u), 0u);
    LB(DDF3, attempts != 1u);
    if (attempts != 1u) {
        LC(DDC6);
    }
    LC(DDF5);
}

static bool PlanRoundFinalMatch(CardTableClock *clock, bool exact) {
    const CpuState *cpu = clock->call.cpu;
    const unsigned count = Lufia2ReadDataBankWramWord(cpu, 0x7184u);
    if (!count || count > 7u)
        return false;
    uint16_t x = 0u, y = (uint16_t)(count * 2u - 1u);
    if (exact) {
        LR(DE16, DE1D, 0u, 0u);
    } else {
        LR(DE43, DE4A, 0u, 0u);
    }
    do {
        const bool type = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7146u + x)) == 2u;
        if (exact) {
            LR(DE20, DE23, x, y);
            LB(DE26, !type);
        } else {
            LR(DE4D, DE50, x, y);
            LB(DE53, !type);
        }
        if (type) {
            const unsigned value = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7162u + x));
            const bool match = exact ? value == 8u : (int16_t)(value - 3u) < 0;
            if (exact) {
                LR(DE28, DE2B, x, y);
                LB(DE2E, !match);
            } else {
                LR(DE55, DE58, x, y);
                LB(DE5B, !match);
            }
            if (match) {
                if (exact) {
                    LR(DE30, DE37, 0u, 0u);
                } else {
                    LR(DE5D, DE5F, 0u, 0u);
                }
                break;
            }
        }
        if (exact) {
            LR(DE39, DE3B, x, y);
            LB(DE3C, y != 1u);
        } else {
            LR(DE61, DE63, x, y);
            LB(DE64, y != 1u);
        }
        x = (uint16_t)(x + 2u);
        --y;
    } while (y);
    if (exact) {
        LR(DE3E, DE3E, 0u, 0u);
        LC(DE40);
    }
    LR(DE66, DE66, 0u, 0u);
    LC(DE68);
}

static bool PlanRoundAdvance(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    switch (pc) {
    case 0xdc87u:
        LR(DC87, DC8A, 0u, 0u);
        LB(DC8D, (Lufia2ReadDataBankWramWord(cpu, 0x7170u) & 8u) == 0u);
        if (Lufia2ReadDataBankWramWord(cpu, 0x7170u) & 8u) {
            LR(DC8F, DC8F, 0u, 0u);
            return PlanRoundSpecialStart(clock);
        }
        return PlanRoundOrdinaryStart(clock);
    case 0xdcc0u:
        LR(DCC0, DCCA, 0u, 0u);
        LR(DCCD, DCD7, 0u, 0u);
        LC(DCD9);
    case 0xdcdcu:
        LR(DCDC, DCDC, 0u, 0u);
        LC(DCDE);
    case 0xdce1u:
        return PlanRoundOrdinaryDraw(clock);
    case 0xdcf8u:
        LR(DCF8, DCF8, 0u, 0u);
        LB(DCFB, cpu->A != 0u);
        if (cpu->A)
            return PlanRoundOrdinaryScan(clock, cpu->X, cpu->Y);
        LR(DCFD, DD00, cpu->X, cpu->Y);
        LB(DD03, (Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7006u + cpu->Y)) & 8u) == 0u);
        if (Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x7006u + cpu->Y)) & 8u) {
            LR(DD05, DD07, 0u, 0u);
            LB(DD0A, Lufia2ReadWramWord(cpu, 2u) == 6u);
            if (Lufia2ReadWramWord(cpu, 2u) != 6u) {
                LR(DD0C, DD0E, 0u, 0u);
            }
        }
        LC(DD1F);
    case 0xdd22u: {
        const unsigned passes = Lufia2ReadWramWord(cpu, 0x30u);
        if (!passes || passes > 3u)
            return false;
        LR(DD22, DD22, 0u, 0u);
        LB(DD24, passes != 1u);
        if (passes != 1u) {
            LC(DCD9);
        }
        LR(DD26, DD26, 0u, 0u);
        return true;
    }
    case 0xdd3bu:
        LR(DD3B, DD44, 0u, 0u);
        LC(DD47);
    case 0xdd4au:
        LR(DD4A, DD5B, 0u, 0u);
        return true;
    case 0xdd93u:
        LR(DD93, DD93, 0u, 0u);
        LC(DD96);
    case 0xdd9au:
        LR(DD9A, DDA6, 0u, 0u);
        LC(DDA8);
    case 0xddabu:
        LC(DDAB);
    case 0xddaeu:
        LC(DDAE);
    case 0xddb1u:
        LC(DDB1);
    case 0xddb4u:
        LR(DDB4, DDC4, 0u, 0u);
        LC(DDC6);
    case 0xddc9u:
        return PlanRoundMatchSearch(clock);
    case 0xddf8u:
        LR(DDF8, DE03, 0u, 0u);
        return PlanRoundPassEnd(clock);
    case 0xde16u:
        return PlanRoundFinalMatch(clock, true);
    case 0xde43u:
        return PlanRoundFinalMatch(clock, false);
    case 0xde6bu:
        LR(DE6B, DE6B, 0u, 0u);
        LR(DD26, DD26, 0u, 0u);
        return true;
    default:
        return false;
    }
}

#undef LR
#undef LB
#undef LC
static bool PrepareTableRoundClock(CardTableClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const CardTableEntry *binding = &entries[clock->root];
    Lufia2CardTableStartPlan(clock, binding->return_pc);
    if (!Lufia2CardTableCallSupported(&clock->call, pc))
        return false;
    const bool entry = pc == binding->entry;
    if ((entry && cpu->host_return_valid != 2u) ||
        (clock->root != LUFIA2_CARD_TABLE_CONSUME_COMMAND && (cpu->x_flag || cpu->m_flag)))
        return false;
    if (clock->root == LUFIA2_CARD_TABLE_CONSUME_COMMAND &&
        !Lufia2DecompFrameRangeQuiet(0x849f1au, 0x84a000u))
        return false;
    bool planned;
    switch (clock->root) {
    case LUFIA2_CARD_TABLE_CONSUME_COMMAND:
        planned = PlanRoundCommand(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_REFRESH_ROUND_NUMBER:
        planned = PlanRoundNumber(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_ADVANCE_ROUND:
        planned = PlanRoundAdvance(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_ROUND_COLUMN:
        planned = PlanRoundColumn(clock, (uint16_t)pc);
        break;
    default:
        return false;
    }
    return planned && Lufia2CardTableTimingWindowSupported(cpu, binding->entry,
                                                           Lufia2CardTableSpanBudget(&clock->span));
}

static uint8_t TableRoundChild(void *context, Lufia2CpuState *state, uint32_t target, uint32_t site,
                               uint8_t frame_size) {
    return Lufia2CardTableRunChild(context, state, target, site, frame_size,
                                   PrepareTableRoundClock);
}

RecompReturn Lufia2TimedCardTableRound(CpuState *cpu, Lufia2CardTableRoundEntry root) {
    assert((unsigned)root < LUFIA2_CARD_TABLE_ROUND_ENTRY_COUNT);
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    CardTableClock clock;
    clock.root = root;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!PrepareTableRoundClock(&clock, entries[root].entry))
        return Lufia2BridgeFallback(cpu, &frame, entries[root].entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (root) {
    case LUFIA2_CARD_TABLE_CONSUME_COMMAND:
        result = Lufia2MenuConsumeCommand(&memory, &state);
        break;
    case LUFIA2_CARD_TABLE_REFRESH_ROUND_NUMBER:
        result = Lufia2CardTableRefreshRoundNumber(&memory, &state, TableRoundChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_ADVANCE_ROUND:
        result = Lufia2CardTableAdvanceRound(&memory, &state, TableRoundChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_CHOOSE_ROUND_COLUMN:
        result = Lufia2CardTableChooseRoundColumn(&memory, &state, TableRoundChild, &clock);
        break;
    default:
        return Lufia2BridgeFallback(cpu, &frame, entries[root].entry);
    }
    return Lufia2CardTableFinishSpan(&clock, &state, result);
}
#endif
