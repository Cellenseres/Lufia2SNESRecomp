#include "card_score_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "lufia2/card_game.h"

#include "menu_span_timing.h"
#include "minigame_timed_span.h"

static void CardScoreLabelRow(MinigameTimedSpan *clock, uint16_t pc) {
    for (unsigned column = 0u; column < 6u; ++column) {
        Lufia2AppendMinigameInstruction(clock, pc, 3u, 7u, 2u);
        for (unsigned step = 3u; step < 7u; ++step)
            Lufia2AppendMinigameInstruction(clock, pc + step, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, pc + 7u, 2u, column < 5u ? 3u : 2u, 0u);
    }
}

static void CardScoreLabels(MinigameTimedSpan *clock) {
    Lufia2AppendMinigameInstruction(clock, 0xb54fu, 3u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xb552u, 3u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xb555u, 3u, 3u, 0u);
    CardScoreLabelRow(clock, 0xb558u);
    Lufia2AppendMinigameInstruction(clock, 0xb561u, 3u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xb564u, 3u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xb567u, 3u, 3u, 0u);
    CardScoreLabelRow(clock, 0xb56au);
    Lufia2AppendMinigameInstruction(clock, 0xb573u, 2u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xb575u, 2u, 2u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xb577u, 2u, 3u, 1u);
    Lufia2AppendMinigameCall(clock, 0xb579u);
}

static void CardScoreFrame(MinigameTimedSpan *clock) {
    Lufia2AppendMinigameInstruction(clock, 0xadc0u, 3u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xadc3u, 3u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xadc6u, 3u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xadc9u, 2u, 4u, 2u);
    for (unsigned row = 0u; row < 4u; ++row) {
        Lufia2AppendMinigameInstruction(clock, 0xadcbu, 3u, 3u, 0u);
        CardScoreLabelRow(clock, 0xadceu);
        for (unsigned step = 0u; step < 3u; ++step)
            Lufia2AppendMinigameInstruction(clock, 0xadd7u + step, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xaddau, 3u, 3u, 0u);
        for (unsigned step = 0u; step < 3u; ++step)
            Lufia2AppendMinigameInstruction(clock, 0xadddu + step, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xade0u, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xade3u, 2u, 7u, 4u);
        Lufia2AppendMinigameInstruction(clock, 0xade5u, 2u, row < 3u ? 3u : 2u, 0u);
    }
    Lufia2AppendMinigameInstruction(clock, 0xade7u, 2u, 3u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xade9u, 2u, 2u, 0u);
    Lufia2AppendMinigameInstruction(clock, 0xadebu, 2u, 3u, 1u);
    Lufia2AppendMinigameCall(clock, 0xadedu);
}

static bool PrepareCardScoreClock(MinigameTimedSpan *clock, uint32_t pc) {
    Lufia2ResetMinigameTimedSpan(clock);
    if (!Lufia2MinigameRegistersSupported(clock->call.cpu))
        return false;
    switch (pc) {
    case 0x84b54fu: CardScoreLabels(clock); break;
    case 0x84adc0u: CardScoreFrame(clock); break;
    case 0x84adf3u: Lufia2AppendMinigameCall(clock, 0xadf3u); break;
    case 0x84adf6u:
        Lufia2AppendMinigameInstruction(clock, 0xadf6u, 2u, 4u, 2u);
        Lufia2AppendMinigameCall(clock, 0xadf8u);
        break;
    case 0x84adfbu:
        Lufia2AppendMinigameInstruction(clock, 0xadfbu, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xadfcu, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xadffu, 3u, 3u, 0u);
        Lufia2AppendMinigameCall(clock, 0xae02u);
        break;
    case 0x84ae05u:
        Lufia2AppendMinigameInstruction(clock, 0xae05u, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xae07u, 1u, 2u, 0u);
        Lufia2AppendMinigameCall(clock, 0xae08u);
        break;
    case 0x84ae0bu:
        Lufia2AppendMinigameInstruction(clock, 0xae0bu, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae0cu, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae0du, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xae0fu, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae10u, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae11u, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae12u, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xae14u, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xae16u, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae17u, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae18u, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xae1au, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae1bu, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae1eu, 3u, 3u, 0u);
        Lufia2AppendMinigameCall(clock, 0xae21u);
        break;
    case 0x84ae24u:
        Lufia2AppendMinigameInstruction(clock, 0xae24u, 2u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae26u, 2u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xae28u, 2u, 3u, 1u);
        Lufia2AppendMinigameCall(clock, 0xae2au);
        break;
    case 0x84b57cu:
    case 0x84adf0u:
    case 0x84ae2du:
        Lufia2AppendMinigameInstruction(clock, (uint16_t)pc, 2u, 3u, 0u);
        clock->return_pc = pc + 2u;
        break;
    default:
        return false;
    }
    return Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

RecompReturn Lufia2TimedCardGameScore(CpuState *cpu, uint32_t entry) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (cpu->m_flag)
        return Lufia2BridgeFallback(cpu, &frame, entry);
    MinigameTimedFunction run;
    switch (entry) {
    case 0x84b54fu: run = Lufia2CardGameDrawSceneLabels; break;
    case 0x84adc0u: run = Lufia2CardGameDrawScoreFrame; break;
    case 0x84adf3u: run = Lufia2CardGameDrawHandScore; break;
    default: return Lufia2BridgeFallback(cpu, &frame, entry);
    }
    FixedSpanOpcode opcodes[256u];
    MinigameTimedSpan clock = {
        .opcodes = opcodes, .capacity = 256u, .prepare = PrepareCardScoreClock,
    };
    return Lufia2RunMinigameTimedFrame(cpu, entry, frame, run, &clock);
}
#endif
