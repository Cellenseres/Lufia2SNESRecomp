#include "minigame_selection_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_CARD_OPENING)
#include "lufia2/board_game.h"
#include "lufia2/card_game.h"
#include "menu_span_timing.h"
#include "minigame_selection_timing.h"
#include "minigame_timed_span.h"
#include "wram_words.h"

static void CardOpeningOpcode(MinigameTimedSpan *clock, const FixedSpanOpcode *opcode) {
    const CpuState *cpu = clock->call.cpu;
    FixedSpanOpcode timed = *opcode;
    if (opcode->pc == 0xb001u || opcode->pc == 0xb1a7u) {
        const unsigned offset = opcode->pc == 0xb001u ? 0x15u : 0x17u;
        unsigned index = Lufia2ReadWramWord(cpu, offset);
        const unsigned base = opcode->pc == 0xb001u ? 0x7036u : 0x70c6u;
        if (opcode->pc == 0xb1a7u)
            index = (uint16_t)(index * 2u);
        timed.cycles += (base >> 8) != ((base + index) >> 8);
    }
    Lufia2AppendMinigameOpcode(clock, timed);
}

static bool AppendCardOpeningPhase(MinigameTimedSpan *clock, const MinigameTimingPhase *phase) {
    if (!phase || phase->count > clock->capacity - clock->span.count)
        return false;
    for (unsigned index = 0u; index < phase->count; ++index)
        CardOpeningOpcode(clock, &phase->opcodes[index]);
    if (phase->return_pc)
        clock->return_pc = 0x840000u | phase->return_pc;
    return true;
}

static bool PrepareCardOpening(MinigameTimedSpan *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (!Lufia2PrepareMinigameTimedSpan(clock, pc))
        return false;
    const MinigameTimingPhase *phase = Lufia2FindCardOpeningPhase((uint16_t)pc);
    if (!phase || cpu->m_flag != phase->byte_mode || !AppendCardOpeningPhase(clock, phase))
        return false;
    if (phase->branch) {
        if (clock->span.count == clock->capacity)
            return false;
        uint16_t target;
        bool taken;
        switch (phase->branch) {
        case 0xb203u:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0x17u) - 1u) & 0x8000u) != 0u;
            target = taken ? 0xb208u : 0xb205u;
            break;
        case 0xaff5u:
            taken = cpu->ram[6u] != 1u;
            target = taken ? 0xafe9u : 0xaff7u;
            break;
        case 0xb1f3u:
            taken = cpu->ram[4u] != 1u;
            target = taken ? 0xb1e7u : 0xb1f5u;
            break;
        default:
            return false;
        }
        Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){phase->branch, 2u, (uint8_t)(taken ? 3u : 2u), 0u});
        const MinigameTimingPhase *landing = Lufia2FindCardOpeningPhase(target);
        if (!landing || landing->branch || !AppendCardOpeningPhase(clock, landing))
            return false;
    }
    return Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

RecompReturn Lufia2TimedCardOpening(CpuState *cpu, uint32_t entry) {
    MinigameTimedFunction run;
    switch (entry) {
    case 0x84af4bu: run = Lufia2CardGameDealOpeningHands; break;
    case 0x84afb8u: run = Lufia2CardGameAnimateOpeningCard; break;
    case 0x84affcu: run = Lufia2CardGameShowOpeningCard; break;
    case 0x84b18eu: run = Lufia2CardGameAnimateDeal; break;
    default: run = NULL; break;
    }
    FixedSpanOpcode opcodes[256u];
    MinigameTimedSpan clock = {.opcodes = opcodes, .capacity = sizeof opcodes / sizeof *opcodes,
                               .prepare = PrepareCardOpening};
    return Lufia2RunMinigameTimedSpan(cpu, entry, run, &clock);
}
#endif
