#include "card_animation_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "lufia2/card_game.h"

#include "fixed_span_window.h"
#include "menu_span_timing.h"
#include "minigame_timed_span.h"

static bool PrepareCardAnimationClock(MinigameTimedSpan *clock, uint32_t pc) {
    Lufia2ResetMinigameTimedSpan(clock);
    const CpuState *cpu = clock->call.cpu;
    if (!Lufia2MinigameRegistersSupported(cpu))
        return false;
    const bool word = pc == 0x84b11eu || pc == 0x84b121u ||
        pc == 0x84b124u || pc == 0x84b12cu || pc == 0x84b12fu ||
        pc == 0x84b13du || pc == 0x84b14eu || pc == 0x84b16cu ||
        pc == 0x84b22bu;
    if (cpu->m_flag == word)
        return false;
    switch (pc) {
    case 0x84b11eu: Lufia2AppendMinigameCall(clock, 0xb11eu); break;
    case 0x84b121u: Lufia2AppendMinigameCall(clock, 0xb121u); break;
    case 0x84b124u:
        Lufia2AppendMinigameInstruction(clock, 0xb124u, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb127u, 2u, 4u, 2u);
        Lufia2AppendMinigameCall(clock, 0xb129u);
        break;
    case 0x84b12cu: Lufia2AppendMinigameCall(clock, 0xb12cu); break;
    case 0x84b12fu:
        Lufia2AppendMinigameInstruction(clock, 0xb12fu, 2u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb131u, 2u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb133u, 2u, 3u, 1u);
        Lufia2AppendMinigameInstruction(clock, 0xb135u, 2u, 3u, 1u);
        Lufia2AppendMinigameCall(clock, 0xb137u);
        break;
    case 0x84b13au:
        Lufia2AppendMinigameInstruction(clock, 0xb13au, 2u, 3u, 0u);
        clock->return_pc = 0x84b13cu;
        break;
    case 0x84b13du:
        Lufia2AppendMinigameInstruction(clock, 0xb13du, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xb13fu, 1u, 3u, 0u);
        for (unsigned offset = 0u; offset < 3u; ++offset)
            Lufia2AppendMinigameInstruction(clock, 0xb140u + offset, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb143u, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xb145u, 1u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb146u, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xb148u, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xb14au, 1u, 2u, 0u);
        Lufia2AppendMinigameCall(clock, 0xb14bu);
        break;
    case 0x84b14eu:
        Lufia2AppendMinigameInstruction(clock, 0xb14eu, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xb150u, 2u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb152u, 2u, 2u, 0u);
        Lufia2AppendMinigameCall(clock, 0xb154u);
        break;
    case 0x84b157u: Lufia2AppendMinigameCall(clock, 0xb157u); break;
    case 0x84b15au:
        Lufia2AppendMinigameInstruction(clock, 0xb15au, 2u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb15cu, 2u, 3u, 1u);
        Lufia2AppendMinigameCall(clock, 0xb15eu);
        break;
    case 0x84b161u: {
        const bool more = ((cpu->ram[4u] - 1u) & 0x80u) == 0u;
        Lufia2AppendMinigameInstruction(clock, 0xb161u, 2u, 5u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xb163u, 2u, more ? 3u : 2u, 0u);
        if (more) {
            Lufia2AppendMinigameCall(clock, 0xb157u);
        } else {
            Lufia2AppendMinigameInstruction(clock, 0xb165u, 2u, 3u, 0u);
            Lufia2AppendMinigameInstruction(clock, 0xb167u, 2u, 4u, 2u);
            Lufia2AppendMinigameCall(clock, 0xb169u);
        }
        break;
    }
    case 0x84b16cu:
        clock->return_pc = pc;
        break;
    case 0x84b22bu:
        Lufia2AppendMinigameInstruction(clock, 0xb22bu, 2u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb22du, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb230u, 2u, 4u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xb232u, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb235u, 2u, 4u, 2u);
        Lufia2AppendMinigameCall(clock, 0xb237u);
        break;
    case 0x84b23au:
        Lufia2AppendMinigameInstruction(clock, 0xb23au, 2u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb23cu, 2u, 3u, 1u);
        Lufia2AppendMinigameCall(clock, 0xb23eu);
        break;
    case 0x84b241u: {
        const bool more = cpu->ram[4u] != 1u;
        Lufia2AppendMinigameInstruction(clock, 0xb241u, 2u, 5u, 2u);
        Lufia2AppendMinigameInstruction(clock, 0xb243u, 2u, more ? 3u : 2u, 0u);
        if (more) {
            Lufia2AppendMinigameCall(clock, 0xb237u);
        } else {
            Lufia2AppendMinigameInstruction(clock, 0xb245u, 2u, 2u, 0u);
            Lufia2AppendMinigameCall(clock, 0xb247u);
        }
        break;
    }
    case 0x84b24au:
        Lufia2AppendMinigameInstruction(clock, 0xb24au, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb24du, 2u, 4u, 2u);
        Lufia2AppendMinigameCall(clock, 0xb24fu);
        break;
    case 0x84b252u:
        Lufia2AppendMinigameInstruction(clock, 0xb252u, 2u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb254u, 2u, 3u, 1u);
        Lufia2AppendMinigameCall(clock, 0xb256u);
        break;
    case 0x84b259u: Lufia2AppendMinigameCall(clock, 0xb259u); break;
    case 0x84b25cu: Lufia2AppendMinigameCall(clock, 0xb25cu); break;
    case 0x84b25fu:
        Lufia2AppendMinigameInstruction(clock, 0xb25fu, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb262u, 2u, 4u, 2u);
        Lufia2AppendMinigameCall(clock, 0xb264u);
        break;
    case 0x84b267u:
        Lufia2AppendMinigameInstruction(clock, 0xb267u, 2u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xb269u, 2u, 3u, 1u);
        Lufia2AppendMinigameCall(clock, 0xb26bu);
        break;
    case 0x84b26eu: Lufia2AppendMinigameCall(clock, 0xb26eu); break;
    case 0x84b271u:
        Lufia2AppendMinigameInstruction(clock, 0xb271u, 2u, 3u, 0u);
        clock->return_pc = 0x84b273u;
        break;
    default:
        return false;
    }
    return Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

bool Lufia2TimedCardGameAnimationReady(CpuState *cpu, uint32_t entry) {
    FixedSpanOpcode opcodes[256u];
    MinigameTimedSpan clock = {.call.cpu = cpu, .opcodes = opcodes, .capacity = 256u};
    return PrepareCardAnimationClock(&clock, entry);
}

typedef struct CardAnimationRun {
    MinigameTimedSpan timing;
    uint32_t entry;
} CardAnimationRun;

static Lufia2ExecutionResult ResumeCardTurn(const Lufia2Memory *memory, Lufia2CpuState *state,
                                       Lufia2PushedChildCall child, void *context) {
    const CardAnimationRun *clock = context;
    return Lufia2CardGameResumeCardTurn(memory, state, child, context, clock->entry);
}

RecompReturn Lufia2TimedCardGameAnimation(CpuState *cpu, uint32_t entry) {
    MinigameTimedFunction run;
    switch (entry) {
    case 0x84b11eu: run = Lufia2CardGameRevealCard; break;
    case 0x84b13du: run = Lufia2CardGameAnimateReposition; break;
    case 0x84b161u: run = Lufia2CardGameResumeReposition; break;
    case 0x84b22bu: run = Lufia2CardGameTurnCardSprites; break;
    default: run = ResumeCardTurn; break;
    }
    FixedSpanOpcode opcodes[256u];
    CardAnimationRun clock = {
        .timing = {.opcodes = opcodes, .capacity = 256u, .prepare = PrepareCardAnimationClock},
        .entry = entry,
    };
    return Lufia2RunMinigameTimedSpan(cpu, entry, run, &clock.timing);
}

static bool StakeAnimationRegistersSupported(const CpuState *cpu) {
    return cpu->ram && cpu->PB == 0x84u && !cpu->emulation && cpu->m_flag <= 1u &&
        !cpu->x_flag && !cpu->D && !cpu->_flag_D && cpu->DB == 0x7eu &&
        cpu->S >= 0x1f20u && cpu->S <= 0x1ffcu;
}

static bool PrepareStakeAnimationClock(MinigameTimedSpan *clock, uint32_t pc) {
    Lufia2ResetMinigameTimedSpan(clock);
    const CpuState *cpu = clock->call.cpu;
    if (!StakeAnimationRegistersSupported(cpu))
        return false;
    if (pc == 0x84c243u) {
        if (cpu->m_flag)
            return false;
        Lufia2AppendMinigameInstruction(clock, 0xc243u, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xc246u, 2u, 4u, 2u);
    } else if (pc == 0x84c268u) {
        if (!cpu->m_flag)
            return false;
        const unsigned remaining = cpu->ram[0u] | (unsigned)cpu->ram[1u] << 8u;
        if (remaining > 23u)
            return false;
        Lufia2AppendMinigameInstruction(clock, 0xc268u, 2u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xc26au, 2u, 7u, 4u);
        Lufia2AppendMinigameInstruction(clock, 0xc26cu, 2u, remaining ? 3u : 2u, 0u);
        clock->return_pc = remaining ? 0u : 0x84c26eu;
    } else {
        return false;
    }
    if (!clock->return_pc) {
        Lufia2AppendMinigameInstruction(clock, 0xc248u, 3u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xc24bu, 3u, 3u, 0u);
        for (unsigned sprite = 0u; sprite < 12u; ++sprite) {
            Lufia2AppendMinigameInstruction(clock, 0xc24eu, 3u, 5u, 2u);
            Lufia2AppendMinigameInstruction(clock, 0xc251u, 1u, 2u, 0u);
            Lufia2AppendMinigameInstruction(clock, 0xc252u, 3u, 3u, 0u);
            Lufia2AppendMinigameInstruction(clock, 0xc255u, 3u, 7u, 2u);
            for (unsigned step = 0u; step < 5u; ++step)
                Lufia2AppendMinigameInstruction(clock, 0xc258u + step, 1u, 2u, 0u);
            Lufia2AppendMinigameInstruction(clock, 0xc25du, 2u, sprite < 11u ? 3u : 2u, 0u);
        }
        Lufia2AppendMinigameInstruction(clock, 0xc25fu, 2u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xc261u, 2u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, 0xc263u, 2u, 3u, 1u);
        Lufia2AppendMinigameInstruction(clock, 0xc265u, 3u, 6u, 2u);
    }
    return cpu->coprocessor_master_cycles == cpu->master_cycles &&
        Lufia2FixedSpanFitsBeforeBlankEdge(&clock->span, 0x840000u, clock->return_pc);
}

enum { STAKE_ANIMATION_MAX_OPCODES = 160u };

RecompReturn Lufia2TimedStakeAnimation(CpuState *cpu, uint32_t landing) {
    FixedSpanOpcode opcodes[STAKE_ANIMATION_MAX_OPCODES];
    MinigameTimedSpan clock = {
        .opcodes = opcodes,
        .capacity = STAKE_ANIMATION_MAX_OPCODES,
        .prepare = PrepareStakeAnimationClock,
    };
    const MinigameTimedFunction run = landing == 0x84c243u
        ? Lufia2CardGameAnimateStakeSprites : Lufia2CardGameResumeStakeAnimation;
    return Lufia2RunMinigameTimedSpan(cpu, landing, run, &clock);
}

bool Lufia2TimedStakeAnimationReady(CpuState *cpu, uint32_t landing) {
    if (landing != 0x84c268u || !cpu->m_flag || !StakeAnimationRegistersSupported(cpu) ||
        !cpu_dispatch_has_entry(cpu, 0x84c243u))
        return false;
    FixedSpanOpcode opcodes[STAKE_ANIMATION_MAX_OPCODES];
    MinigameTimedSpan clock = {
        .call.cpu = cpu,
        .opcodes = opcodes,
        .capacity = STAKE_ANIMATION_MAX_OPCODES,
    };
    return PrepareStakeAnimationClock(&clock, landing);
}
#endif
