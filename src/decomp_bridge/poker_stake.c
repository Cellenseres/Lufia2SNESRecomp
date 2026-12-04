#include "poker_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_POKER_STAKE)
#include "lufia2/poker.h"
#include "menu_span_timing.h"
#include "minigame_timed_span.h"
#include "poker_timing.h"
#include "wram_words.h"

typedef struct PokerStakeProjection {
    uint16_t seat;
    uint16_t rank_index;
    uint16_t budget;
} PokerStakeProjection;

static bool AppendPokerStakePhase(MinigameTimedSpan *clock, uint16_t pc,
                                    PokerStakeProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const MinigameTimingPhase *phase = Lufia2FindPokerStakePhase(pc);
        if (!phase || phase->count + !!phase->branch > clock->capacity - clock->span.count)
            return false;
        if (pc == 0xbf0bu)
            projection.seat = 1u;
        if (pc == 0xbf55u) {
            if (projection.seat >= 4u)
                return false;
            ++projection.seat;
        }
        if (pc == 0xbf6au)
            projection.rank_index = 0u;
        if (pc == 0xbf74u)
            projection.rank_index += 2u;
        if (pc == 0xbfafu)
            projection.budget = (uint16_t)(cpu->A + Lufia2ReadWramWord(cpu, 0u));
        if (pc == 0xbfb9u)
            projection.budget = (uint16_t)(projection.budget + Lufia2ReadWramWord(cpu, 0x711fu));
        for (unsigned i = 0u; i < phase->count; ++i) {
            const FixedSpanOpcode *op = phase->opcodes + i;
            unsigned cycles = op->cycles;
            unsigned base = 0u, index = 0u;
            switch (op->pc) {
            case 0xbc7du:
            case 0xbf20u: base = 0x7107u; index = (uint16_t)(projection.seat * 2u); break;
            case 0xbf25u: base = 0x7127u; index = (uint16_t)(projection.seat * 2u); break;
            case 0xbcb5u:
            case 0xbf2du: base = 0x711fu; index = (uint16_t)(projection.seat * 2u); break;
            case 0xbcafu:
            case 0xbf33u: base = 0x7117u; index = (uint16_t)(projection.seat * 2u); break;
            case 0xbf6du: base = 0x7141u; index = projection.rank_index; break;
            case 0xbf80u:
            case 0xbfb4u: base = 0x70e7u; index = projection.rank_index; break;
            default: break;
            }
            if (base && (base >> 8) != ((base + index) >> 8))
                ++cycles;
            Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){op->pc, op->fetched, (uint8_t)cycles, op->data_bytes});
        }
        if (phase->return_pc)
            clock->return_pc = 0x840000u | phase->return_pc;
        if (!phase->branch)
            return true;
        const unsigned seat_index = (uint16_t)(projection.seat * 2u);
        bool taken;
        uint16_t target;
        switch (phase->branch) {
        case 0xbc80u:
            taken = Lufia2ReadWramWord(cpu, 0x7107u + seat_index) != 0u;
            target = taken ? 0xbc85u : 0xbc82u;
            break;
        case 0xbcc0u:
            taken = !Lufia2ReadWramWord(cpu, 4u);
            target = taken ? 0xbd39u : 0xbcc2u;
            break;
        case 0xbcc8u:
            taken = Lufia2ReadWramWord(cpu, 4u) == 1u;
            target = taken ? 0xbd34u : 0xbccau;
            break;
        case 0xbd0cu:
            taken = (uint16_t)(Lufia2ReadWramWord(cpu, 0x22u) - 1u) != 0u;
            target = taken ? 0xbcdcu : 0xbd0eu;
            break;
        case 0xbf23u:
            taken = !Lufia2ReadWramWord(cpu, 0x7107u + seat_index);
            target = taken ? 0xbf55u : 0xbf25u;
            break;
        case 0xbf2bu:
            taken = Lufia2ReadWramWord(cpu, 0x7127u + seat_index) == Lufia2ReadWramWord(cpu, 0x7127u);
            target = taken ? 0xbf55u : 0xbf2du;
            break;
        case 0xbf5cu:
            taken = projection.seat != 4u;
            target = taken ? 0xbf1bu : 0xbf5eu;
            break;
        case 0xbf72u:
            taken = Lufia2ReadWramWord(cpu, 0x7141u + projection.rank_index) == projection.seat;
            target = taken ? 0xbf7bu : 0xbf74u;
            break;
        case 0xbf79u:
            taken = projection.rank_index != 8u;
            target = taken ? 0xbf6du : 0xbf7bu;
            break;
        case 0xbf7eu:
            taken = !projection.rank_index;
            target = taken ? 0xbfc8u : 0xbf80u;
            break;
        case 0xbf83u:
            taken = Lufia2ReadWramWord(cpu, 0x70e7u + projection.rank_index) != 0u;
            target = taken ? 0xbf91u : 0xbf85u;
            break;
        case 0xbf8fu:
            taken = ((uint16_t)(cpu->A - Lufia2ReadWramWord(cpu, 0x711fu)) & 0x8000u) != 0u;
            target = taken ? 0xbfc8u : 0xbf91u;
            break;
        case 0xbfb7u:
            taken = !Lufia2ReadWramWord(cpu, 0x70e7u + projection.rank_index);
            target = taken ? 0xbfc1u : 0xbfb9u;
            break;
        case 0xbfc6u:
            taken = ((uint16_t)(projection.budget - Lufia2ReadWramWord(cpu, 0x7127u)) & 0x8000u) != 0u;
            target = taken ? 0xbfddu : 0xbfc8u;
            break;
        default:
            return false;
        }
        Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){phase->branch, 2u, (uint8_t)(taken ? 3u : 2u), 0u});
        pc = target;
    }
}

static bool PreparePokerStake(MinigameTimedSpan *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (!Lufia2PrepareMinigameTimedSpan(clock, pc))
        return false;
    const MinigameTimingPhase *phase = Lufia2FindPokerStakePhase((uint16_t)pc);
    if (!phase || cpu->m_flag != phase->byte_mode)
        return false;
    const PokerStakeProjection projection = {
        Lufia2ReadWramWord(cpu, 0x11u), cpu->X, Lufia2ReadWramWord(cpu, 0u)};
    return AppendPokerStakePhase(clock, (uint16_t)pc, projection) &&
        Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

RecompReturn Lufia2TimedPokerStake(CpuState *cpu, uint32_t entry) {
    MinigameTimedFunction run;
    switch (entry) {
    case 0x84bf0bu: run = Lufia2PokerMatchOpponentStakes; break;
    case 0x84bf67u: run = Lufia2PokerMatchOpponentStake; break;
    case 0x84bc78u: run = Lufia2PokerTakeOpponentTurn; break;
#if defined(LUFIA2_HAVE_NATIVE_POKER_WINDOW)
    case 0x84bee0u: run = Lufia2PokerPushStakeWindow; break;
#endif
    default: run = NULL; break;
    }
    FixedSpanOpcode opcodes[256u];
    MinigameTimedSpan clock = {.opcodes = opcodes, .capacity = sizeof opcodes / sizeof *opcodes,
                            .prepare = PreparePokerStake};
    return Lufia2RunMinigameTimedSpan(cpu, entry, run, &clock);
}
#endif
