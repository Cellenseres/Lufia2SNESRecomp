#include "poker_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_POKER_ANIMATION)
#include "lufia2/poker.h"
#include "menu_span_timing.h"
#include "minigame_timed_span.h"
#include "poker_timing.h"
#include "wram_words.h"

static bool AppendPokerAnimationPhase(MinigameTimedSpan *clock, uint16_t pc,
                                      unsigned card_index) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const MinigameTimingPhase *phase = Lufia2FindPokerAnimationPhase(pc);
        if (!phase || phase->count + !!phase->branch > clock->capacity - clock->span.count)
            return false;
        if (pc == 0xc73au || pc == 0xc73fu) {
            const unsigned hand = pc == 0xc73au ? 3u : card_index / 10u;
            card_index = (uint16_t)(hand * 10u);
        }
        for (unsigned i = 0u; i < phase->count; ++i) {
            const FixedSpanOpcode *op = phase->opcodes + i;
            unsigned cycles = op->cycles;
            if (op->pc == 0xc5c9u || op->pc == 0xc74cu || op->pc == 0xc761u) {
                const unsigned base = op->pc == 0xc761u ? 0x709eu : 0x70c6u;
                const unsigned hand = op->pc == 0xc5c9u ? Lufia2ReadWramWord(cpu, 0x17u)
                    : pc == 0xc73au ? 3u : card_index / 10u;
                const unsigned index = op->pc == 0xc761u ? card_index : (uint16_t)(hand * 2u);
                cycles += (base >> 8) != ((base + index) >> 8);
            }
            Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){op->pc, op->fetched, (uint8_t)cycles, op->data_bytes});
        }
        if (phase->return_pc)
            clock->return_pc = 0x840000u | phase->return_pc;
        if (!phase->branch)
            return true;
        bool taken;
        uint16_t target;
        switch (phase->branch) {
        case 0xc611u:
            taken = cpu->ram[4u] != 1u;
            target = taken ? 0xc605u : 0xc613u;
            break;
        case 0xc620u:
            taken = Lufia2ReadWramWord(cpu, 0x30u) != 0u;
            target = taken ? 0xc629u : 0xc622u;
            break;
        case 0xc624u:
            taken = Lufia2ReadWramWord(cpu, 0x17u) == 0u;
            target = taken ? 0xc629u : 0xc626u;
            break;
        case 0xc65du:
            taken = pc == 0xc64bu ||
                !((uint16_t)(Lufia2ReadWramWord(cpu, 0x7131u) - 1u) & 0x8000u);
            target = taken ? 0xc67cu : 0xc65fu;
            break;
        case 0xc66cu:
            taken = (uint16_t)(Lufia2ReadWramWord(cpu, 0x2feu) + 1u) != 0x3508u;
            target = taken ? 0xc671u : 0xc66eu;
            break;
        case 0xc685u:
            taken = cpu->A == 0u;
            target = taken ? 0xc65au : 0xc687u;
            break;
        case 0xc782u:
            taken = !((uint16_t)(Lufia2ReadWramWord(cpu, 0x13u) - 1u) & 0x8000u);
            target = taken ? 0xc75cu : 0xc784u;
            card_index = (uint16_t)(Lufia2ReadWramWord(cpu, 0x11u) + 2u);
            break;
        case 0xc791u:
            taken = Lufia2ReadWramWord(cpu, 2u) != 1u;
            target = taken ? 0xc73fu : 0xc793u;
            card_index = (uint16_t)((Lufia2ReadWramWord(cpu, 2u) - 1u) * 10u);
            break;
        case 0xc79du:
            taken = cpu->A == 0u;
            target = taken ? 0xc794u : 0xc79fu;
            break;
        default:
            return false;
        }
        Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){phase->branch, 2u, (uint8_t)(taken ? 3u : 2u), 0u});
        pc = target;
    }
}

static bool PreparePokerAnimation(MinigameTimedSpan *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (!Lufia2PrepareMinigameTimedSpan(clock, pc))
        return false;
    const MinigameTimingPhase *phase = Lufia2FindPokerAnimationPhase((uint16_t)pc);
    if (!phase || (pc != 0x84c5afu && cpu->m_flag != phase->byte_mode))
        return false;
    return AppendPokerAnimationPhase(clock, (uint16_t)pc, cpu->X) &&
        Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

RecompReturn Lufia2TimedPokerAnimation(CpuState *cpu, uint32_t entry) {
    MinigameTimedFunction run;
    switch (entry) {
    case 0x84c5afu: run = Lufia2PokerDealCard; break;
    case 0x84c64bu: run = Lufia2PokerWaitMessage; break;
    case 0x84c73au: run = Lufia2PokerRevealOpponents; break;
    case 0x84c794u: run = Lufia2PokerWaitForInput; break;
    default: run = NULL; break;
    }
    FixedSpanOpcode opcodes[256u];
    MinigameTimedSpan clock = {.opcodes = opcodes, .capacity = sizeof opcodes / sizeof *opcodes,
                            .prepare = PreparePokerAnimation};
    return Lufia2RunMinigameTimedSpan(cpu, entry, run, &clock);
}
#endif
