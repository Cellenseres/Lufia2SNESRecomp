#include "special_fade_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "lufia2/special_menu.h"

#include "menu_span_timing.h"
#include "minigame_timed_span.h"

static bool SpecialFadeRegistersSupported(const CpuState *cpu, bool entering) {
    return cpu->ram && cpu->PB == 0x84u && !cpu->emulation && cpu->m_flag <= 1u &&
        (entering || cpu->m_flag == 1u) &&
        !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        (cpu->DB == 0x7eu || cpu->DB < 0x40u ||
         (cpu->DB >= 0x80u && cpu->DB < 0xc0u)) &&
        cpu->S >= 0x1f20u && cpu->S <= 0x1ffcu;
}

static bool PrepareSpecialFadeClock(MinigameTimedSpan *clock, uint32_t pc) {
    Lufia2ResetMinigameTimedSpan(clock);
    const CpuState *cpu = clock->call.cpu;
    const bool entering = pc == 0x84a5b5u || pc == 0x84a5cau;
    if (!SpecialFadeRegistersSupported(cpu, entering))
        return false;
    if (entering) {
        const uint16_t entry = (uint16_t)pc;
        Lufia2AppendMinigameInstruction(clock, entry, 1u, 3u, 1u);
        Lufia2AppendMinigameInstruction(clock, entry + 1u, 2u, 3u, 0u);
        Lufia2AppendMinigameInstruction(clock, entry + 3u, 3u, 4u, 1u);
        Lufia2AppendMinigameInstruction(clock, entry + 6u, 2u, 2u, 0u);
        Lufia2AppendMinigameInstruction(clock, entry + 8u, 3u, 4u, 1u);
        Lufia2AppendMinigameCall(clock, entry + 11u);
    } else if (pc == 0x84a5c3u || pc == 0x84a5d8u) {
        const uint16_t landing = (uint16_t)pc;
        const bool waiting = cpu->ram[0x0581u] != 0u;
        Lufia2AppendMinigameInstruction(clock, landing, 3u, 4u, 1u);
        Lufia2AppendMinigameInstruction(clock, landing + 3u, 2u, waiting ? 3u : 2u, 0u);
        if (waiting) {
            Lufia2AppendMinigameCall(clock, landing - 3u);
        } else {
            Lufia2AppendMinigameInstruction(clock, landing + 5u, 1u, 4u, 1u);
            clock->return_pc = pc + 6u;
        }
    } else {
        return false;
    }
    return Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

bool Lufia2TimedSpecialMenuFadeReady(CpuState *cpu, uint32_t entry) {
    FixedSpanOpcode opcodes[256u];
    MinigameTimedSpan clock = {.call.cpu = cpu, .opcodes = opcodes, .capacity = 256u};
    return PrepareSpecialFadeClock(&clock, entry);
}

typedef struct SpecialFadeRun {
    MinigameTimedSpan timing;
    uint32_t entry;
} SpecialFadeRun;

static Lufia2ExecutionResult ResumeSpecialFade(const Lufia2Memory *memory, Lufia2CpuState *state,
                                          Lufia2PushedChildCall child, void *context) {
    const SpecialFadeRun *clock = context;
    return Lufia2SpecialMenuResumeFade(memory, state, child, context, clock->entry);
}

RecompReturn Lufia2TimedSpecialMenuFade(CpuState *cpu, uint32_t entry) {
    ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    const bool resuming = entry == 0x84a5c3u || entry == 0x84a5d8u;
    if (resuming && cpu->ram && cpu->S < 0x1ffcu) {
        ++frame.entry_s;
        frame.host_return_pc24 = 0x840000u | (uint16_t)((cpu->ram[cpu->S + 2u] |
            (uint16_t)cpu->ram[cpu->S + 3u] << 8u) + 1u);
    }
    if (resuming && cpu->S >= 0x1ffcu)
        return Lufia2BridgeFallback(cpu, &frame, entry);
    MinigameTimedFunction run = resuming ? ResumeSpecialFade :
        entry == 0x84a5b5u ? Lufia2SpecialMenuFadeIn : Lufia2SpecialMenuFadeOut;
    FixedSpanOpcode opcodes[256u];
    SpecialFadeRun clock = {
        .timing = {.opcodes = opcodes, .capacity = 256u, .prepare = PrepareSpecialFadeClock},
        .entry = entry,
    };
    return Lufia2RunMinigameTimedFrame(cpu, entry, frame, run, &clock.timing);
}
#endif
