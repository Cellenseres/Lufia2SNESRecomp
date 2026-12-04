#include "minigame_selection_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_ROUND_SELECTION)
#include "lufia2/board_game.h"
#include "lufia2/card_game.h"
#include "menu_span_timing.h"
#include "minigame_selection_timing.h"
#include "minigame_timed_span.h"
#include "wram_words.h"

typedef struct RoundSelectionProjection {
    uint16_t index;
    uint16_t remaining;
    unsigned scanned;
} RoundSelectionProjection;

static bool AppendRoundSelectionPhase(MinigameTimedSpan *clock, uint16_t pc,
                                        RoundSelectionProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const MinigameTimingPhase *phase = Lufia2FindRoundSelectionPhase(pc);
        if (!phase || clock->span.count + phase->count + 1u >= clock->capacity)
            return false;
        if (pc == 0xb049u)
            projection.index = (uint16_t)(Lufia2ReadWramWord(cpu, 0x689cu) * 2u);
        if (pc == 0xb09bu || pc == 0xb0e0u) {
            projection.index = 0u;
            projection.remaining = cpu->A;
            projection.scanned = 1u;
        }
        if (pc == 0xb0a4u || pc == 0xb0e8u) {
            if (++projection.scanned > 16u)
                return false;
            projection.index = (uint16_t)(projection.index + 2u);
        }
        if (pc == 0xb0acu)
            --projection.remaining;
        for (unsigned i = 0u; i < phase->count; ++i) {
            const FixedSpanOpcode *op = phase->opcodes + i;
            unsigned cycles = op->cycles;
            if (op->pc == 0xb06fu || op->pc == 0xb0b5u || op->pc == 0xb0f2u)
                cycles += (0x7036u >> 8) != ((0x7036u + projection.index) >> 8);
            if (op->pc == 0xb0a6u)
                cycles += (0x7000u >> 8) != ((0x7000u + projection.index) >> 8);
            Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){op->pc, op->fetched, (uint8_t)cycles, op->data_bytes});
        }
        if (phase->return_pc)
            clock->return_pc = 0x840000u | phase->return_pc;
        if (!phase->branch)
            return true;
        bool taken;
        uint16_t target;
        switch (phase->branch) {
        case 0xb0aau:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0x7000u + projection.index) - 1u) & 0x8000u) != 0u;
            target = taken ? 0xb0a4u : 0xb0acu;
            break;
        case 0xb0adu:
            taken = !(projection.remaining & 0x8000u);
            target = taken ? 0xb0a4u : 0xb0afu;
            break;
        case 0xb0edu:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0x7000u + projection.index) - 1u) & 0x8000u) != 0u;
            target = taken ? 0xb0e8u : 0xb0efu;
            break;
        case 0xcb7bu:
            taken = Lufia2ReadWramWord(cpu, 0x30u) != 0u;
            target = taken ? 0xcb73u : 0xcb7du;
            break;
        case 0xcb96u:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0x22u) - Lufia2ReadWramWord(cpu, 0x71cau)) & 0x8000u) != 0u;
            target = taken ? 0xcb9du : 0xcb98u;
            break;
        case 0xcbc9u:
            taken = cpu->A == 0u;
            target = taken ? 0xcbc0u : 0xcbcbu;
            break;
        default:
            return false;
        }
        Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){phase->branch, 2u, (uint8_t)(taken ? 3u : 2u), 0u});
        pc = target;
    }
}

static bool PrepareRoundSelection(MinigameTimedSpan *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    if (!Lufia2PrepareMinigameTimedSpan(clock, pc))
        return false;
    const MinigameTimingPhase *phase = Lufia2FindRoundSelectionPhase((uint16_t)pc);
    if (!phase || (pc != 0x84cb64u && cpu->m_flag != phase->byte_mode))
        return false;
    const RoundSelectionProjection projection = {cpu->X, cpu->Y, 0u};
    return AppendRoundSelectionPhase(clock, (uint16_t)pc, projection) &&
        Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

RecompReturn Lufia2TimedRoundSelection(CpuState *cpu, uint32_t entry) {
    MinigameTimedFunction run;
    switch (entry) {
    case 0x84b027u: run = Lufia2CardGameSelectOpeningCards; break;
    case 0x84cb64u: run = Lufia2BoardGameContinueRound; break;
    default: run = NULL; break;
    }
    FixedSpanOpcode opcodes[256u];
    MinigameTimedSpan clock = {.opcodes = opcodes, .capacity = sizeof opcodes / sizeof *opcodes,
                               .prepare = PrepareRoundSelection};
    return Lufia2RunMinigameTimedSpan(cpu, entry, run, &clock);
}
#endif
