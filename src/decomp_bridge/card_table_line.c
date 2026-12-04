#include "card_table_line.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_TABLE_LINES)
#include "card_table_span.h"
#include "card_table_line_timing.h"
#include "lufia2/card_table.h"
#include "wram_words.h"

static const CardTableEntry entries[LUFIA2_CARD_TABLE_LINE_ENTRY_COUNT] = {
    [LUFIA2_CARD_TABLE_CHOOSE_LINES] = {0x84e194u, 0x84e2a7u},
    [LUFIA2_CARD_TABLE_SPEND_CREDIT] = {0x84e2a8u, 0x84e30eu},
    [LUFIA2_CARD_TABLE_MARK_EXTRA_LINES] = {0x84e30fu, 0x84e333u},
    [LUFIA2_CARD_TABLE_DRAW_NUMBER] = {0x84eb36u, 0x84ebbfu},
    [LUFIA2_CARD_TABLE_DIVIDE_NUMBER] = {0x84ebc0u, 0x84ebdau},
    [LUFIA2_CARD_TABLE_ANIMATE_NUMBERS] = {0x84ebdbu, 0x84ec17u},
    [LUFIA2_CARD_TABLE_ADVANCE_NUMBER_SPRITES] = {0x84ec18u, 0x84ec4eu},
    [LUFIA2_CARD_TABLE_READ_COMMAND] = {0x84dc55u, 0x84dc5fu},
};

#define LR(first, last, x, y)                                                                      \
    do {                                                                                           \
        if (!Lufia2CardTableAppendRange(clock, lufia2_card_table_line_opcodes, LINE_PC_##first,    \
                                        LINE_PC_##last, (uint16_t)(x), (uint16_t)(y)))             \
            return false;                                                                          \
    } while (0)
#define LB(pc, taken)                                                                              \
    do {                                                                                           \
        if (!Lufia2CardTableAppendBranch(clock, lufia2_card_table_line_opcodes, LINE_PC_##pc,      \
                                         taken))                                                   \
            return false;                                                                          \
    } while (0)
#define LC(site)                                                                                   \
    return Lufia2CardTablePlanChild(clock, &lufia2_card_table_line_opcodes[LINE_PC_##site])

static bool PlanTableChoicePoll(CardTableClock *clock, bool additional) {
    if (additional) {
        LC(E21E);
    }
    LC(E1A6);
}
static bool PlanTableChoiceFinish(CardTableClock *clock) {
    LR(E27D, E27D, 0u, 0u);
    LC(E280);
}
static bool PlanTableChoiceRestore(CardTableClock *clock) {
    LR(E283, E295, 0u, 0u);
    LC(E297);
}
static bool PlanTableLineChoice(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    switch (pc) {
    case 0xe194u:
        LR(E194, E1A3, 0u, 0u);
        return PlanTableChoicePoll(clock, false);
    case 0xe1a9u:
        LC(E1A9);
    case 0xe1acu:
        LC(E1AC);
    case 0xe1afu:
        LR(E1AF, E1AF, 0u, 0u);
        LB(E1B2, cpu->A != 7u);
        if (cpu->A == 7u) {
            LC(E1B4);
        }
        LR(E1B9, E1B9, 0u, 0u);
        LB(E1BC, cpu->A != 2u);
        if (cpu->A == 2u) {
            LR(E1BE, E1BE, 0u, 0u);
            LC(E1C1);
        }
        LR(E1C7, E1C7, 0u, 0u);
        LB(E1CA, (cpu->A & 0x100u) == 0u);
        if (!(cpu->A & 0x100u))
            return PlanTableChoicePoll(clock, false);
        LR(E1CC, E1CC, 0u, 0u);
        LC(E1CF);
    case 0xe1b7u:
        LR(E1B7, E1B7, 0u, 0u);
        return PlanTableChoicePoll(clock, false);
    case 0xe1c4u:
        LR(E1C4, E1C4, 0u, 0u);
        return PlanTableChoiceRestore(clock);
    case 0xe1d2u:
        LC(E1D2);
    case 0xe1d5u:
        LC(E1D5);
    case 0xe1d8u:
        LR(E1D8, E1EA, 0u, 0u);
        LC(E1EC);
    case 0xe1efu:
        LR(E1EF, E1F3, 0u, 0u);
        LC(E1F5);
    case 0xe1f8u: {
        LR(E1F8, E1FD, 0u, 0u);
        const unsigned variant = Lufia2ReadDataBankWramWord(cpu, 0x7170u);
        LB(E200, variant == 0u);
        if (variant) {
            LR(E202, E202, 0u, 0u);
            LB(E205, (variant & 9u) == 0u);
            if (!(variant & 9u))
                return PlanTableChoiceFinish(clock);
        }
        LR(E207, E219, 0u, 0u);
        LC(E21B);
    }
    case 0xe21eu:
        LC(E21E);
    case 0xe221u:
        LC(E221);
    case 0xe224u:
        LR(E224, E224, 0u, 0u);
        LB(E227, cpu->A == 1u);
        if (cpu->A == 1u)
            return PlanTableChoiceFinish(clock);
        LR(E229, E229, 0u, 0u);
        LB(E22C, (cpu->A & 0x100u) == 0u);
        if (!(cpu->A & 0x100u))
            return PlanTableChoicePoll(clock, true);
        LR(E22E, E22E, 0u, 0u);
        LC(E231);
    case 0xe234u:
        LC(E234);
    case 0xe237u: {
        LR(E237, E237, 0u, 0u);
        LB(E238, ((uint16_t)(cpu->A - 1u) & 0x8000u) != 0u);
        if ((uint16_t)(cpu->A - 1u) & 0x8000u)
            return PlanTableChoicePoll(clock, true);
        const unsigned selected = Lufia2ReadDataBankWramWord(cpu, 0x7184u);
        if (!selected || selected > 2u)
            return false;
        LR(E23A, E24C, 0u, 0u);
        LR(E24E, E25F, (selected - 1u) * 8u + 4u, 0u);
        LC(E261);
    }
    case 0xe264u:
        if (!cpu->Y || cpu->Y > 2u || cpu->X > 20u || (cpu->X & 3u))
            return false;
        LR(E264, E264, 0u, 0u);
        LB(E265, cpu->Y != 1u);
        if (cpu->Y != 1u) {
            LR(E24E, E25F, cpu->X, 0u);
            LC(E261);
        }
        LR(E267, E26B, 0u, 0u);
        LC(E26D);
    case 0xe270u: {
        const unsigned selected = Lufia2ReadDataBankWramWord(cpu, 0x7184u);
        LR(E270, E278, 0u, 0u);
        LB(E27B, (uint16_t)(selected + 1u) != 3u);
        return (uint16_t)(selected + 1u) == 3u ? PlanTableChoiceFinish(clock)
                                               : PlanTableChoicePoll(clock, true);
    }
    case 0xe283u:
        return PlanTableChoiceRestore(clock);
    case 0xe29au:
        LR(E29A, E2A2, 0u, 0u);
        LC(E2A4);
    case 0xe2a7u:
        return true;
    default:
        return false;
    }
}
static bool PlanTableCredit(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe2ccu) {
        LR(E2CC, E2CC, 0u, 0u);
        LR(E30B, E30B, 0u, 0u);
        return true;
    }
    if (pc == 0xe30bu) {
        LR(E30B, E30B, 0u, 0u);
        return true;
    }
    if (pc == 0xe2bdu) {
        LR(E2BD, E2C6, 0u, 0u);
        LC(E2C9);
    }
    if (pc != 0xe2a8u)
        return false;
    LR(E2A8, E2A8, 0u, 0u);
    const bool currency = Lufia2ReadDataBankWramWord(cpu, 0x71aeu) == 0u;
    LB(E2AB, currency);
    if (!currency) {
        LR(E2AD, E2B7, 0u, 0u);
        LC(E2BA);
    }
    LR(E2CE, E2D2, 0u, 0u);
    const bool enough = Lufia2ReadDataBankWramWord(cpu, 0x0b55u) >= 10u;
    LB(E2D5, enough);
    if (!enough) {
        LR(E2D7, E2DE, 0u, 0u);
        const bool borrow = Lufia2ReadDataBankWramWord(cpu, 0x0b57u) != 0u;
        LB(E2E1, borrow);
        if (!borrow) {
            LR(E2E3, E2E6, 0u, 0u);
            clock->next = 0x84e2e9u;
            return true;
        }
    }
    LR(E2EA, E304, 0u, 0u);
    LC(E307);
}
static bool PlanTableExtraLines(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xe30fu) {
        LR(E30F, E318, 0u, 0u);
        LR(E31A, E32B, 20u, 0u);
        LC(E32D);
    }
    if (pc != 0xe330u || !cpu->Y || cpu->Y > 3u || cpu->X > 32u || (cpu->X & 3u))
        return false;
    LR(E330, E330, 0u, 0u);
    LB(E331, cpu->Y != 1u);
    if (cpu->Y != 1u) {
        LR(E31A, E32B, cpu->X, 0u);
        LC(E32D);
    }
    return true;
}
static uint16_t TableLineTile(unsigned digit) {
    const unsigned offset = 0x272dcu + digit * 2u;
    return g_snes->cart->rom[offset] | (uint16_t)g_snes->cart->rom[offset + 1u] << 8;
}
static bool PlanTableNumber(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc == 0xeb36u) {
        const unsigned slot = Lufia2ReadDataBankWramWord(cpu, 0x7196u);
        if (slot > 2u || Lufia2ReadDataBankWramWord(cpu, 0x7194u) > 99u)
            return false;
        LR(EB36, EB57, 0u, 0u);
        for (unsigned word = 0u; word < 4u; ++word) {
            LR(EB5A, EB62, 0x120u + slot * 16u + word * 2u, 0u);
            LB(EB63, word != 3u);
        }
        LR(EB65, EB65, 0u, 0u);
        LC(EB68);
    }
    if (pc != 0xeb6bu)
        return false;
    const unsigned value = Lufia2ReadDataBankWramWord(cpu, 0x7194u), quotient = cpu->A;
    const unsigned offset = Lufia2ReadDataBankWramWord(cpu, 0x719au);
    if (value > 99u || quotient != value / 10u || offset < 0x120u || offset > 0x140u ||
        (offset & 15u))
        return false;
    LR(EB6B, EB78, offset, 0u);
    const bool same_tens =
        TableLineTile(quotient) == Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x102u + offset));
    LB(EB7B, same_tens);
    if (!same_tens) {
        LR(EB7D, EB86, offset, 0u);
    }
    LR(EB89, EB8C, 0u, 0u);
    for (unsigned count = quotient;; --count) {
        LR(EB8F, EB8F, 0u, 0u);
        LB(EB90, count == 0u);
        if (!count)
            break;
        LR(EB92, EB96, 0u, 0u);
    }
    LR(EB98, EBA2, offset, 0u);
    const bool same_units = TableLineTile(value - quotient * 10u) ==
                            Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x106u + offset));
    LB(EBA5, same_units);
    if (!same_units) {
        LR(EBA7, EBBB, offset, 0u);
    }
    LR(EBBE, EBBE, 0u, 0u);
    return true;
}
static bool PlanTableDivision(CardTableClock *clock, uint16_t pc) {
    if (pc != 0xebc0u)
        return false;
    LR(EBC0, EBD6, 0u, 0u);
    return true;
}
static bool PlanTablePendingNumbers(CardTableClock *clock, unsigned first) {
    const CpuState *cpu = clock->call.cpu;
    for (unsigned slot = first; slot < 3u; ++slot) {
        const bool pending = Lufia2ReadDataBankWramWord(cpu, (uint16_t)(0x71a0u + slot * 2u)) != 0u;
        switch (slot) {
        case 0u:
            LR(EBDE, EBDE, 0u, 0u);
            LB(EBE1, !pending);
            if (pending) {
                LR(EBE3, EBE6, 0u, 0u);
                LC(EBE9);
            }
            break;
        case 1u:
            LR(EBEC, EBEC, 0u, 0u);
            LB(EBEF, !pending);
            if (pending) {
                LR(EBF1, EBF4, 0u, 0u);
                LC(EBF7);
            }
            break;
        default:
            LR(EBFA, EBFA, 0u, 0u);
            LB(EBFD, !pending);
            if (pending) {
                LR(EBFF, EC02, 0u, 0u);
                LC(EC05);
            }
            break;
        }
    }
    LC(EC08);
}
static bool PlanTableNumberAnimation(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    switch (pc) {
    case 0xebdbu:
        LR(EBDB, EBDB, 0u, 0u);
        return PlanTablePendingNumbers(clock, 0u);
    case 0xebecu:
        return PlanTablePendingNumbers(clock, 1u);
    case 0xebfau:
        return PlanTablePendingNumbers(clock, 2u);
    case 0xec08u:
        LC(EC08);
    case 0xec0bu:
        if (!cpu->Y || cpu->Y > 4u)
            return false;
        LR(EC0B, EC0B, 0u, 0u);
        LB(EC0C, cpu->Y != 1u);
        if (cpu->Y != 1u)
            return PlanTablePendingNumbers(clock, 0u);
        LR(EC0E, EC14, 0u, 0u);
        return true;
    default:
        return false;
    }
}
static bool PlanTableDigitMotion(CardTableClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (pc != 0xec18u || cpu->X < 0x120u || cpu->X > 0x140u || (cpu->X & 15u))
        return false;
    LR(EC18, EC1A, 0u, 0u);
    LB(EC1D, (cpu->A & 1u) == 0u);
    if (cpu->A & 1u) {
        LR(EC1F, EC30, cpu->X, 0u);
    }
    LR(EC33, EC34, 0u, 0u);
    LB(EC37, (cpu->A & 2u) == 0u);
    if (cpu->A & 2u) {
        LR(EC39, EC4A, cpu->X, 0u);
    }
    LR(EC4D, EC4D, 0u, 0u);
    return true;
}

static bool PlanTableInputCommand(CardTableClock *clock, uint16_t pc) {
    switch (pc) {
    case 0xdc55u:
        LC(DC55);
    case 0xdc59u:
        LC(DC59);
    case 0xdc5cu:
        LC(DC5C);
    case 0xdc5fu:
        return true;
    default:
        return false;
    }
}

#undef LR
#undef LB
#undef LC
static bool PrepareTableLineClock(CardTableClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    const CardTableEntry *binding = &entries[clock->root];
    Lufia2CardTableStartPlan(clock, binding->return_pc);
    if (!Lufia2CardTableCallSupported(&clock->call, pc))
        return false;
    const bool entry = pc == binding->entry;
    if ((entry && cpu->host_return_valid != 2u) || cpu->x_flag ||
        (entry && cpu->m_flag && clock->root != LUFIA2_CARD_TABLE_DRAW_NUMBER))
        return false;
    if (!entry && cpu->m_flag && pc != 0x84e1f8u && pc != 0x84e270u)
        return false;
    bool planned;
    switch (clock->root) {
    case LUFIA2_CARD_TABLE_CHOOSE_LINES:
        planned = PlanTableLineChoice(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_SPEND_CREDIT:
        planned = PlanTableCredit(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_MARK_EXTRA_LINES:
        planned = PlanTableExtraLines(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_DRAW_NUMBER:
        planned = PlanTableNumber(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_DIVIDE_NUMBER:
        planned = PlanTableDivision(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_ANIMATE_NUMBERS:
        planned = PlanTableNumberAnimation(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_ADVANCE_NUMBER_SPRITES:
        planned = PlanTableDigitMotion(clock, (uint16_t)pc);
        break;
    case LUFIA2_CARD_TABLE_READ_COMMAND:
        planned = PlanTableInputCommand(clock, (uint16_t)pc);
        break;
    default:
        return false;
    }
    return planned && Lufia2CardTableTimingWindowSupported(cpu, binding->entry,
                                                           Lufia2CardTableSpanBudget(&clock->span));
}

static uint8_t TableLineChild(void *context, Lufia2CpuState *state, uint32_t target, uint32_t site,
                              uint8_t frame_size) {
    return Lufia2CardTableRunChild(context, state, target, site, frame_size, PrepareTableLineClock);
}

RecompReturn Lufia2TimedCardTableLine(CpuState *cpu, Lufia2CardTableLineEntry root) {
    assert((unsigned)root < LUFIA2_CARD_TABLE_LINE_ENTRY_COUNT);
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    CardTableClock clock;
    clock.root = root;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!PrepareTableLineClock(&clock, entries[root].entry))
        return Lufia2BridgeFallback(cpu, &frame, entries[root].entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (root) {
    case LUFIA2_CARD_TABLE_CHOOSE_LINES:
        result = Lufia2CardTableChooseLines(&memory, &state, TableLineChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_SPEND_CREDIT:
        result = Lufia2CardTableSpendCredit(&memory, &state, TableLineChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_MARK_EXTRA_LINES:
        result = Lufia2CardTableMarkExtraLines(&memory, &state, TableLineChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_DRAW_NUMBER:
        result = Lufia2CardTableDrawNumber(&memory, &state, TableLineChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_DIVIDE_NUMBER:
        result = Lufia2CardTableDivideNumberByTen(&memory, &state);
        break;
    case LUFIA2_CARD_TABLE_ANIMATE_NUMBERS:
        result = Lufia2CardTableAnimateNumbers(&memory, &state, TableLineChild, &clock);
        break;
    case LUFIA2_CARD_TABLE_ADVANCE_NUMBER_SPRITES:
        result = Lufia2CardTableAdvanceNumberSprites(&memory, &state);
        break;
    case LUFIA2_CARD_TABLE_READ_COMMAND:
        result = Lufia2CardTableReadCommand(&memory, &state, TableLineChild, &clock);
        break;
    default:
        return Lufia2BridgeFallback(cpu, &frame, entries[root].entry);
    }
    return Lufia2CardTableFinishSpan(&clock, &state, result);
}
#endif
