#include "battle_graphics_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "bridge_call_frame.h"
#include "common_cpu_infra.h"
#include "dissolve_span_clock.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/battle.h"
#include "lufia2/decomp.h"
#include "native_opcode_window.h"
#include "nmi_hdma_window.h"
#include "nmi_owner.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_BACKGROUND_STEPS)
#include "lufia2/battle_background_steps.h"

enum { BACKGROUND_WORD_BUDGET = 320u };

void Lufia2BackgroundDecodeWordHook(CpuState *cpu, uint32_t entry);

bool Lufia2BackgroundWordHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x81ba59u && hook == Lufia2BackgroundDecodeWordHook;
}

#if defined(LUFIA2_HAVE_NATIVE_BACKGROUND_WORD_SPANS)
#include "lufia2/battle_background_steps.h"

enum {
    BACKGROUND_SPAN_MAX_OPCODES = LUFIA2_BACKGROUND_SPAN_MAX_WORDS * LUFIA2_BACKGROUND_WORD_OPCODES
};
_Static_assert(BACKGROUND_SPAN_MAX_OPCODES <= 32u, "Background span progress mask");

static unsigned BackgroundSpanReserve(const CpuState *cpu, unsigned words) {
    const unsigned fetched = 14u * cpu_region_speed(0x81ba59u);
    unsigned reserve = 40u;
    for (unsigned index = 0u; index < words; ++index)
        reserve += fetched + 68u + (cpu->X + 2u * index >= 0x100u ? 6u : 0u);
    return reserve;
}

static bool TryBackgroundWordSpan(CpuState *cpu, uint32_t entry) {
    if (!Lufia2BackgroundWordHookOwned(entry, Lufia2BackgroundDecodeWordHook) ||
        cpu != &g_cpu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        cpu->m_flag || cpu->x_flag || cpu->X < 2u || cpu->X >= 0x800u || (cpu->X & 1u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2DecompFrameRangeAllows(entry, 0x81ba67u, Lufia2BackgroundWordHookOwned))
        return false;
    unsigned words = Lufia2DecompFrameSpanBudget(entry, 0x81ba67u,
        Lufia2BackgroundDecodeWordHook) / LUFIA2_BACKGROUND_WORD_OPCODES;
    if (words > LUFIA2_BACKGROUND_SPAN_MAX_WORDS)
        words = LUFIA2_BACKGROUND_SPAN_MAX_WORDS;
    const unsigned remaining = (0x800u - cpu->X) / 2u;
    if (words > remaining)
        words = remaining;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (!words || deadline <= cpu->master_cycles)
        return false;
    const uint64_t room = deadline - cpu->master_cycles;
    while (words && BackgroundSpanReserve(cpu, words) > room)
        --words;
    const unsigned reserve = BackgroundSpanReserve(cpu, words);
    if (!words || cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, true, false))
        return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return false;
    FixedSpanOpcode timing[BACKGROUND_SPAN_MAX_OPCODES];
    for (unsigned index = 0u; index < words; ++index) {
        const unsigned offset = index * LUFIA2_BACKGROUND_WORD_OPCODES;
        const unsigned x = cpu->X + 2u * index;
        timing[offset] = (FixedSpanOpcode){0xba59u, 1u, 2u, 0u};
        timing[offset + 1u] = (FixedSpanOpcode){0xba5au, 3u,
            (uint8_t)(5u + (x >= 0x100u)), 2u};
        timing[offset + 2u] = (FixedSpanOpcode){0xba5du, 3u, 7u, 2u};
        timing[offset + 3u] = (FixedSpanOpcode){0xba60u, 1u, 2u, 0u};
        timing[offset + 4u] = (FixedSpanOpcode){0xba61u, 1u, 2u, 0u};
        timing[offset + 5u] = (FixedSpanOpcode){0xba62u, 3u, 3u, 0u};
        timing[offset + 6u] = (FixedSpanOpcode){0xba65u, 2u, x == 0x7feu ? 2u : 3u, 0u};
    }
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 14u, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing,
        .count = words * LUFIA2_BACKGROUND_WORD_OPCODES,
        .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattleDecodeBackgroundWordsSpan(&memory, &state, words);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        (result.pc == entry || result.pc == 0x81ba67u));
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
    return true;
}

#endif

static bool BackgroundWordClockSupported(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x81ba59u || cpu->m_flag || cpu->x_flag ||
        cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        cpu->X < 2u || cpu->X >= 0x0800u || (cpu->X & 1u) ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - BACKGROUND_WORD_BUDGET || !g_snes)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true,
            fence - BACKGROUND_WORD_BUDGET - 1u, BACKGROUND_WORD_BUDGET))
        return false;
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    return phase < 1364u && (!clock || clock == cpu->master_cycles) &&
        Lufia2DecompFrameRangeAllows(entry, 0x81ba67u, Lufia2BackgroundWordHookOwned);
}

void Lufia2BackgroundDecodeWordHook(CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_BACKGROUND_WORD_SPANS)
    if (!Lufia2DecompOpcodeWindowReady())
        return;
    if (TryBackgroundWordSpan(cpu, entry))
        return;
#endif
    if (!BackgroundWordClockSupported(cpu, entry))
        return;
    const FixedSpanOpcode timing[] = {
        {0xba59u, 1u, 2u, 0u},
        {0xba5au, 3u, (uint8_t)(5u + (cpu->X >= 0x100u)), 2u},
        {0xba5du, 3u, 7u, 2u}, {0xba60u, 1u, 2u, 0u},
        {0xba61u, 1u, 2u, 0u}, {0xba62u, 3u, 3u, 0u},
        {0xba65u, 2u, (uint8_t)(cpu->X == 0x07feu ? 2u : 3u), 0u}
    };
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
    clock.timing = timing;
    clock.count = 7u;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleDecodeBackgroundWordStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == 7u && !clock.remaining);
    assert(result.pc == 0x81ba59u || result.pc == 0x81ba67u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(7u, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_HDMA_BUILDERS)
typedef struct HdmaBuilderProfile {
    uint16_t entry, terminal, early_terminal, source;
    const FixedSpanOpcode *prefix, *loop, *suffix, *early;
    unsigned prefix_count, loop_count, suffix_count, early_count, iterations;
} HdmaBuilderProfile;

static const FixedSpanOpcode hdma_builder_0_prefix[] = {
    {0xaf5eu, 1u, 3u, 1u},
    {0xaf5fu, 2u, 2u, 0u},
    {0xaf61u, 1u, 3u, 1u},
    {0xaf62u, 1u, 4u, 1u},
    {0xaf63u, 3u, 5u, 2u},
    {0xaf66u, 1u, 4u, 2u},
    {0xaf67u, 3u, 3u, 0u},
};

static const FixedSpanOpcode hdma_builder_0_loop[] = {
    {0xaf6au, 2u, 3u, 0u},
    {0xaf6cu, 3u, 5u, 2u},
    {0xaf6fu, 1u, 2u, 0u},
    {0xaf70u, 3u, 5u, 2u},
    {0xaf73u, 4u, 6u, 2u},
    {0xaf77u, 2u, 3u, 0u},
    {0xaf79u, 1u, 2u, 0u},
    {0xaf7au, 1u, 2u, 0u},
    {0xaf7bu, 1u, 2u, 0u},
    {0xaf7cu, 1u, 2u, 0u},
    {0xaf7du, 3u, 3u, 0u},
    {0xaf80u, 2u, 2u, 0u},
};

static const FixedSpanOpcode hdma_builder_0_suffix[] = {
    {0xaf82u, 1u, 5u, 2u},
    {0xaf83u, 3u, 5u, 2u},
    {0xaf86u, 1u, 2u, 0u},
    {0xaf87u, 1u, 2u, 0u},
    {0xaf88u, 3u, 3u, 0u},
    {0xaf8bu, 2u, 2u, 0u},
    {0xaf8du, 3u, 3u, 0u},
    {0xaf90u, 2u, 3u, 0u},
    {0xaf92u, 1u, 2u, 0u},
    {0xaf93u, 3u, 5u, 2u},
    {0xaf96u, 2u, 3u, 0u},
    {0xaf98u, 2u, 2u, 0u},
    {0xaf9au, 3u, 4u, 1u},
    {0xaf9du, 1u, 4u, 1u},
};

static const FixedSpanOpcode hdma_builder_1_prefix[] = {
    {0xafe0u, 1u, 3u, 1u},
    {0xafe1u, 2u, 2u, 0u},
    {0xafe3u, 1u, 3u, 1u},
    {0xafe4u, 1u, 4u, 1u},
    {0xafe5u, 3u, 5u, 2u},
    {0xafe8u, 1u, 4u, 2u},
    {0xafe9u, 3u, 3u, 0u},
};

static const FixedSpanOpcode hdma_builder_1_loop[] = {
    {0xafecu, 2u, 3u, 0u},
    {0xafeeu, 3u, 5u, 2u},
    {0xaff1u, 1u, 2u, 0u},
    {0xaff2u, 3u, 5u, 2u},
    {0xaff5u, 4u, 6u, 2u},
    {0xaff9u, 2u, 3u, 0u},
    {0xaffbu, 1u, 2u, 0u},
    {0xaffcu, 1u, 2u, 0u},
    {0xaffdu, 1u, 2u, 0u},
    {0xaffeu, 1u, 2u, 0u},
    {0xafffu, 3u, 3u, 0u},
    {0xb002u, 2u, 2u, 0u},
};

static const FixedSpanOpcode hdma_builder_1_suffix[] = {
    {0xb004u, 1u, 5u, 2u},
    {0xb005u, 3u, 5u, 2u},
    {0xb008u, 1u, 2u, 0u},
    {0xb009u, 1u, 2u, 0u},
    {0xb00au, 2u, 2u, 0u},
    {0xb00cu, 3u, 3u, 0u},
    {0xb00fu, 2u, 3u, 0u},
    {0xb011u, 1u, 2u, 0u},
    {0xb012u, 3u, 5u, 2u},
    {0xb015u, 2u, 3u, 0u},
    {0xb017u, 2u, 2u, 0u},
    {0xb019u, 3u, 4u, 1u},
    {0xb01cu, 1u, 4u, 1u},
};

static const FixedSpanOpcode hdma_builder_2_prefix[] = {
    {0xb058u, 1u, 3u, 1u},
    {0xb059u, 2u, 2u, 0u},
    {0xb05bu, 1u, 3u, 1u},
    {0xb05cu, 1u, 4u, 1u},
    {0xb05du, 1u, 4u, 2u},
    {0xb05eu, 3u, 3u, 0u},
    {0xb061u, 1u, 2u, 0u},
};

static const FixedSpanOpcode hdma_builder_2_loop[] = {
    {0xb062u, 2u, 3u, 0u},
    {0xb064u, 3u, 5u, 2u},
    {0xb067u, 1u, 2u, 0u},
    {0xb068u, 3u, 5u, 2u},
    {0xb06bu, 4u, 6u, 2u},
    {0xb06fu, 2u, 3u, 0u},
    {0xb071u, 1u, 2u, 0u},
    {0xb072u, 1u, 2u, 0u},
    {0xb073u, 1u, 2u, 0u},
    {0xb074u, 1u, 2u, 0u},
    {0xb075u, 3u, 3u, 0u},
    {0xb078u, 2u, 2u, 0u},
};

static const FixedSpanOpcode hdma_builder_2_suffix[] = {
    {0xb07au, 1u, 5u, 2u},
    {0xb07bu, 2u, 2u, 0u},
    {0xb07du, 3u, 4u, 1u},
    {0xb080u, 1u, 4u, 1u},
};

static const FixedSpanOpcode hdma_builder_3_prefix[] = {
    {0xb0c3u, 1u, 3u, 1u},
    {0xb0c4u, 2u, 2u, 0u},
    {0xb0c6u, 1u, 3u, 1u},
    {0xb0c7u, 1u, 4u, 1u},
    {0xb0c8u, 3u, 5u, 2u},
    {0xb0cbu, 3u, 3u, 0u},
    {0xb0ceu, 2u, 2u, 0u},
    {0xb0d0u, 1u, 4u, 2u},
    {0xb0d1u, 3u, 3u, 0u},
};

static const FixedSpanOpcode hdma_builder_3_loop[] = {
    {0xb0d4u, 2u, 3u, 0u},
    {0xb0d6u, 3u, 5u, 2u},
    {0xb0d9u, 4u, 6u, 2u},
    {0xb0ddu, 2u, 3u, 0u},
    {0xb0dfu, 1u, 2u, 0u},
    {0xb0e0u, 1u, 2u, 0u},
    {0xb0e1u, 1u, 2u, 0u},
    {0xb0e2u, 1u, 2u, 0u},
    {0xb0e3u, 3u, 3u, 0u},
    {0xb0e6u, 2u, 2u, 0u},
};

static const FixedSpanOpcode hdma_builder_3_suffix[] = {
    {0xb0e8u, 1u, 5u, 2u},
    {0xb0e9u, 3u, 5u, 2u},
    {0xb0ecu, 2u, 2u, 0u},
    {0xb0eeu, 3u, 4u, 1u},
    {0xb0f1u, 1u, 4u, 1u},
};

static const FixedSpanOpcode hdma_builder_3_early[] = {
    {0xb0f3u, 1u, 4u, 1u},
    {0xb0f4u, 2u, 2u, 0u},
    {0xb0f6u, 2u, 5u, 2u},
    {0xb0f8u, 3u, 4u, 1u},
};

static const FixedSpanOpcode hdma_builder_4_prefix[] = {
    {0xb13bu, 1u, 3u, 1u},
    {0xb13cu, 2u, 2u, 0u},
    {0xb13eu, 1u, 3u, 1u},
    {0xb13fu, 1u, 4u, 1u},
    {0xb140u, 3u, 5u, 2u},
    {0xb143u, 2u, 2u, 0u},
    {0xb145u, 1u, 4u, 2u},
    {0xb146u, 3u, 3u, 0u},
};

static const FixedSpanOpcode hdma_builder_4_loop[] = {
    {0xb149u, 2u, 3u, 0u},
    {0xb14bu, 3u, 5u, 2u},
    {0xb14eu, 4u, 6u, 2u},
    {0xb152u, 2u, 3u, 0u},
    {0xb154u, 1u, 2u, 0u},
    {0xb155u, 1u, 2u, 0u},
    {0xb156u, 1u, 2u, 0u},
    {0xb157u, 1u, 2u, 0u},
    {0xb158u, 2u, 2u, 0u},
};

static const FixedSpanOpcode hdma_builder_4_suffix[] = {
    {0xb15au, 1u, 5u, 2u},
    {0xb15bu, 3u, 5u, 2u},
    {0xb15eu, 2u, 2u, 0u},
    {0xb160u, 3u, 4u, 1u},
    {0xb163u, 1u, 4u, 1u},
};

static const FixedSpanOpcode hdma_builder_4_early[] = {
    {0xb165u, 1u, 4u, 1u},
    {0xb166u, 2u, 2u, 0u},
    {0xb168u, 2u, 5u, 2u},
    {0xb16au, 3u, 4u, 1u},
};

static const FixedSpanOpcode hdma_builder_5_prefix[] = {
    {0xb1a4u, 1u, 3u, 1u},
    {0xb1a5u, 2u, 2u, 0u},
    {0xb1a7u, 1u, 3u, 1u},
    {0xb1a8u, 1u, 4u, 1u},
    {0xb1a9u, 1u, 4u, 2u},
    {0xb1aau, 3u, 3u, 0u},
    {0xb1adu, 1u, 2u, 0u},
};

static const FixedSpanOpcode hdma_builder_5_loop[] = {
    {0xb1aeu, 2u, 3u, 0u},
    {0xb1b0u, 3u, 5u, 2u},
    {0xb1b3u, 1u, 2u, 0u},
    {0xb1b4u, 3u, 5u, 2u},
    {0xb1b7u, 4u, 6u, 2u},
    {0xb1bbu, 2u, 3u, 0u},
    {0xb1bdu, 1u, 2u, 0u},
    {0xb1beu, 1u, 2u, 0u},
    {0xb1bfu, 1u, 2u, 0u},
    {0xb1c0u, 1u, 2u, 0u},
    {0xb1c1u, 3u, 3u, 0u},
    {0xb1c4u, 2u, 2u, 0u},
};

static const FixedSpanOpcode hdma_builder_5_suffix[] = {
    {0xb1c6u, 1u, 5u, 2u},
    {0xb1c7u, 2u, 2u, 0u},
    {0xb1c9u, 3u, 4u, 1u},
    {0xb1ccu, 1u, 4u, 1u},
};

static const HdmaBuilderProfile hdma_builder_profiles[] = {
    {0xaf5eu, 0xaf9eu, 0x0000u, 0xa31cu, hdma_builder_0_prefix, hdma_builder_0_loop, hdma_builder_0_suffix, NULL, 7u, 12u, 14u, 0u, 16u},
    {0xafe0u, 0xb01du, 0x0000u, 0xa31cu, hdma_builder_1_prefix, hdma_builder_1_loop, hdma_builder_1_suffix, NULL, 7u, 12u, 13u, 0u, 16u},
    {0xb058u, 0xb081u, 0x0000u, 0xa31cu, hdma_builder_2_prefix, hdma_builder_2_loop, hdma_builder_2_suffix, NULL, 7u, 12u, 4u, 0u, 16u},
    {0xb0c3u, 0xb0f2u, 0xb0fbu, 0xa3b2u, hdma_builder_3_prefix, hdma_builder_3_loop, hdma_builder_3_suffix, hdma_builder_3_early, 9u, 10u, 5u, 4u, 32u},
    {0xb13bu, 0xb164u, 0xb16du, 0xa3b2u, hdma_builder_4_prefix, hdma_builder_4_loop, hdma_builder_4_suffix, hdma_builder_4_early, 8u, 9u, 5u, 4u, 32u},
    {0xb1a4u, 0xb1cdu, 0x0000u, 0xa532u, hdma_builder_5_prefix, hdma_builder_5_loop, hdma_builder_5_suffix, NULL, 7u, 12u, 4u, 0u, 32u},
};

typedef struct HdmaBuilderPlan {
    const HdmaBuilderProfile *profile;
    unsigned mode, phase, opcode_count;
    bool early, reset;
    uint32_t landing;
} HdmaBuilderPlan;

static bool PlanHdmaBuilder(uint32_t entry, unsigned phase, HdmaBuilderPlan *plan) {
    unsigned mode = 0u;
    while (mode < 6u && (0x850000u | hdma_builder_profiles[mode].entry) != entry)
        ++mode;
    if (mode == 6u)
        return false;
    const HdmaBuilderProfile *profile = hdma_builder_profiles + mode;
    const bool early = (mode == 3u && phase == 0x180u) ||
        (mode == 4u && (phase & 0x8000u));
    const bool reset = (mode == 0u && (uint16_t)(phase + 2u) == 0x20u) ||
        (mode == 1u && ((uint16_t)(phase - 2u) & 0x8000u));
    *plan = (HdmaBuilderPlan){profile, mode, phase,
        early ? profile->prefix_count - 2u + profile->early_count :
            profile->prefix_count + profile->loop_count * profile->iterations +
                profile->suffix_count - (mode < 2u && !reset),
        early, reset, 0x850000u | (early ? profile->early_terminal : profile->terminal)};
    return true;
}

static FixedSpanOpcode HdmaBuilderOpcode(const HdmaBuilderPlan *plan, unsigned index) {
    const HdmaBuilderProfile *profile = plan->profile;
    assert(index < plan->opcode_count);
    if (plan->early) {
        const unsigned prefix_count = profile->prefix_count - 2u;
        if (index >= prefix_count)
            return profile->early[index - prefix_count];
        FixedSpanOpcode opcode = profile->prefix[index];
        if (index + 1u == prefix_count)
            opcode.cycles = 3u;
        return opcode;
    }
    if (index < profile->prefix_count)
        return profile->prefix[index];
    index -= profile->prefix_count;
    const unsigned loop_opcodes = profile->loop_count * profile->iterations;
    if (index < loop_opcodes) {
        unsigned position, iteration;
        if (profile->loop_count == 12u) {
            position = index % 12u;
            iteration = index / 12u;
        } else if (profile->loop_count == 10u) {
            position = index % 10u;
            iteration = index / 10u;
        } else {
            assert(profile->loop_count == 9u);
            position = index % 9u;
            iteration = index / 9u;
        }
        FixedSpanOpcode opcode = profile->loop[position];
        if (position == 1u) {
            const unsigned initial = plan->mode == 2u || plan->mode == 5u ? 0u : plan->phase;
            const uint16_t source_index = plan->mode == 4u
                ? (uint16_t)(initial - 2u * iteration) : (uint16_t)(initial + 2u * iteration);
            opcode.cycles = 5u + ((profile->source & 0xffu) + source_index >= 0x100u);
        }
        if (position + 1u == profile->loop_count)
            opcode.cycles = iteration + 1u == profile->iterations ? 2u : 3u;
        return opcode;
    }
    index -= loop_opcodes;
    if (plan->mode < 2u) {
        const unsigned branch = plan->mode == 0u ? 5u : 4u;
        if (index > branch && !plan->reset)
            ++index;
        FixedSpanOpcode opcode = profile->suffix[index];
        if (index == branch)
            opcode.cycles = plan->reset ? 2u : 3u;
        return opcode;
    }
    return profile->suffix[index];
}


/* Reverse source indices can wrap into bank $86. */
enum { HDMA_BUILDER_ROM_END = 0x323b3u };

_Static_assert(LUFIA2_NMI_HDMA_BUILDER_OPCODES >= 395u,
    "reserve the complete builder before its original RTS");

void Lufia2HdmaBuilderHook(CpuState *cpu, uint32_t entry);

uint32_t Lufia2HdmaBuilderEntry(unsigned mode) {
    return 0x850000u | hdma_builder_profiles[mode].entry;
}

bool Lufia2HdmaBuilderHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2HdmaBuilderHook)
        return false;
    for (unsigned mode = 0u; mode < 6u; ++mode)
        if (pc == (0x850000u | hdma_builder_profiles[mode].entry))
            return true;
    return false;
}

typedef struct HdmaBuilderClock {
    FixedSpanClock span;
    const HdmaBuilderPlan *plan;
    FixedSpanOpcode timing[32];
    unsigned completed, last_progress;
} HdmaBuilderClock;

static void PrepareHdmaBuilderClock(HdmaBuilderClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index < clock->span.count)
            return;
        for (unsigned opcode = 0u, mask = clock->span.progress_mask;
             mask; ++opcode, mask >>= 1u)
            if (mask & 1u)
                clock->last_progress = clock->completed + opcode + 1u;
        clock->completed += clock->span.count;
        const unsigned remaining = clock->plan->opcode_count - clock->completed;
        const unsigned count = remaining < 32u ? remaining : 32u;
        for (unsigned index = 0u; index < count; ++index)
            clock->timing[index] = HdmaBuilderOpcode(clock->plan, clock->completed + index);
        clock->span = (FixedSpanClock){.cpu = clock->span.cpu, .bank = 0x850000u,
            .timing = clock->timing, .count = count,
            .fetch_dispatch_opcode = clock->span.fetch_dispatch_opcode};
        if (!count)
            return;
    }
}

static uint8_t HdmaBuilderRead(void *context, uint32_t address) {
    HdmaBuilderClock *clock = context;
    PrepareHdmaBuilderClock(clock);
    return FixedSpanRead(&clock->span, address);
}

static void HdmaBuilderWrite(void *context, uint32_t address, uint8_t value) {
    HdmaBuilderClock *clock = context;
    PrepareHdmaBuilderClock(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static bool HdmaBuilderWindowSupported(const CpuState *cpu, const HdmaBuilderPlan *plan) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
    if (cpu != &g_cpu || !cpu->ram || cpu->PB != 0x85u || cpu->DB != 0x85u ||
        cpu->D || cpu->emulation || cpu->_flag_D || cpu->m_flag != 1u || cpu->x_flag ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) || cpu->S < 0x1f20u || cpu->S > 0x1ff8u ||
        !Lufia2DecompFrameReturnCpuReady() || !Lufia2DecompNmiHasInterruptOwner() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !g_snes || !g_snes->dma || !g_snes->apu || !g_snes->cart ||
        g_snes->ram != cpu->ram || !g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled || g_snes->hPos >= 1364u ||
        g_snes->vPos >= 262u || g_snes->beamMasterLast != cpu->master_cycles ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
        g_snes->cart->type != CART_LOROM || !g_snes->cart->rom ||
        g_snes->cart->romSize < HDMA_BUILDER_ROM_END ||
        (cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8) != 0x8f3bu)
        return false;
    if (g_snes->dma->hdmaPendingInit) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
        if (plan->mode != 1u || !g_snes->hdmaBeamOff || snesrecomp_beam_hold_active())
            return false;
#else
        return false;
#endif
    }
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    if ((plan->mode < 2u && plan->phase >= 0x20u) ||
        ((plan->mode == 3u || plan->mode == 4u) && plan->phase > 0x180u))
        return false;
    uint64_t budget = 0u;
    for (unsigned index = 0u; index < plan->opcode_count; ++index) {
        const FixedSpanOpcode opcode = HdmaBuilderOpcode(plan, index);
        budget += opcode.fetched * cpu_region_speed(0x850000u | opcode.pc) +
            opcode.data_bytes * 8u + (opcode.cycles - opcode.fetched - opcode.data_bytes) * 6u;
    }
    budget += 40u * (budget / 1324u + 1u);
    if (cpu->master_cycles > UINT64_MAX - budget)
        return false;
    uint64_t phase, refresh_clock;
    snes_refresh_state_get(&phase, &refresh_clock);
    if (phase >= 1364u || refresh_clock != cpu->master_cycles)
        return false;
    const unsigned edge = g_snes->vPos < 225u ? 225u : 262u;
    const uint32_t end = (0x850000u | (plan->profile->early_terminal
        ? plan->profile->early_terminal : plan->profile->terminal)) + 1u;
    return budget < (uint64_t)(edge - g_snes->vPos) * 1364u - g_snes->hPos &&
        NmiSpanAvoidsHdma(g_snes, budget, true) &&
        Lufia2DecompFrameRangeAllows(0x850000u | plan->profile->entry,
            end, Lufia2HdmaBuilderHookOwned);
#else
    (void)cpu;
    (void)plan;
    return false;
#endif
}

void Lufia2HdmaBuilderHook(CpuState *cpu, uint32_t entry) {
    if (!cpu->ram)
        return;
    const unsigned phase = cpu->ram[0x1b22u] | (unsigned)cpu->ram[0x1b23u] << 8;
    HdmaBuilderPlan plan;
    if (!PlanHdmaBuilder(entry, phase, &plan) || !HdmaBuilderWindowSupported(cpu, &plan))
        return;
    typedef Lufia2ExecutionResult (*HdmaBuilderRoutine)(const Lufia2Memory *, Lufia2CpuState *);
    static const HdmaBuilderRoutine builders[] = {
        Lufia2BattleHdmaBuildMode5, Lufia2BattleHdmaBuildMode6, Lufia2BattleHdmaBuildMode7,
        Lufia2BattleHdmaBuildMode8, Lufia2BattleHdmaBuildMode9, Lufia2BattleHdmaBuildMode10
    };
    HdmaBuilderClock clock = {
        .span = {.cpu = cpu, .fetch_dispatch_opcode = g_snes->dma->hdmaPendingInit != 0u},
        .plan = &plan,
    };
    const Lufia2Memory memory = {HdmaBuilderRead, HdmaBuilderWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = builders[plan.mode](&memory, &state);
    PrepareHdmaBuilderClock(&clock);
    assert(clock.completed == plan.opcode_count && !clock.span.remaining &&
        result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == plan.landing);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnCompleteSpan(clock.completed, clock.last_progress);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
static bool ReserveNmiRefresh(const CpuState *cpu, bool allow_deferred,
                              uint64_t *budget) {
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged > cpu->master_cycles ||
        charged != cpu->coprocessor_master_cycles)
        return false;
    const uint64_t deferred = cpu->master_cycles - charged;
    if (deferred) {
        if (!allow_deferred || !charged || !g_snes->hdmaBeamOff || deferred >= 262u * 1364u)
            return false;
        /* The first timed opcode pays any refresh still owed after DMA. */
        *budget += ((phase + deferred) / 1364u) * 40u;
    }
    return cpu->master_cycles <= UINT64_MAX - *budget;
}

static bool NmiTimerClockSupported(const CpuState *cpu, uint32_t entry,
                                   unsigned opcode_reservation,
                                   uint64_t master_budget) {
    if (!((entry == 0x85a8e7u && opcode_reservation == 555u) ||
          (entry == 0x85a736u && opcode_reservation == 277u)) ||
        !Lufia2DecompNmiHasInterruptOwner() ||
        !Lufia2DecompFrameReturnCpuReady() || !master_budget ||
        cpu->PB != 0x85u || cpu->DB != 0x85u || cpu->D ||
        cpu->emulation || cpu->_flag_D || cpu->m_flag != 1u || cpu->x_flag ||
        !cpu->ram || cpu->S < 0x1f20u || cpu->S > 0x1ffbu ||
        cpu->master_cycles > UINT64_MAX - master_budget)
        return false;
    if (!g_snes || g_snes->ram != cpu->ram || !g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->hPos >= 1364u || g_snes->vPos >= 262u ||
        g_snes->beamMasterLast != cpu->master_cycles || !g_snes->dma ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer)
        return false;
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    if (cpu->ram[(uint16_t)(cpu->S + 1u)] != 0x3bu ||
        cpu->ram[(uint16_t)(cpu->S + 2u)] != 0x8fu)
        return false;
    bool allow_deferred_refresh = false;
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
    allow_deferred_refresh = entry == 0x85a736u &&
        cpu->coprocessor_master_cycles != cpu->master_cycles && !snesrecomp_beam_hold_active();
#endif
    if (!ReserveNmiRefresh(cpu, allow_deferred_refresh, &master_budget))
        return false;
    const unsigned next_line = g_snes->vPos < 225u ? 225u : 262u;
    const uint64_t before_edge =
        (uint64_t)(next_line - g_snes->vPos) * 1364u - g_snes->hPos;
    return master_budget < before_edge &&
        NmiSpanAvoidsHdma(g_snes, master_budget, false);
}
typedef enum PrimaryWaveStage {
    WAVE_OPEN, WAVE_PREFIX, WAVE_ROWS, WAVE_SUFFIX
} PrimaryWaveStage;

typedef struct PrimaryWaveClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[28];
    PrimaryWaveStage stage;
    unsigned opcodes;
    unsigned row;
    unsigned remaining;
    bool fixed;
} PrimaryWaveClock;

static void WaveOpcode(PrimaryWaveClock *wave, uint16_t pc, unsigned fetched,
                        unsigned cycles, unsigned data_bytes) {
    assert(wave->span.count < 28u);
    wave->timing[wave->span.count++] = (FixedSpanOpcode){pc,
        (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data_bytes};
}

static void WavePrefix(PrimaryWaveClock *wave) {
    WaveOpcode(wave, 0xa8eau, 2u, wave->fixed ? 3u : 2u, 0u);
    if (wave->fixed) {
        static const FixedSpanOpcode fixed[] = {
            {0xa933u, 1u, 4u, 2u}, {0xa934u, 1u, 3u, 1u},
            {0xa935u, 2u, 2u, 0u}, {0xa937u, 1u, 3u, 1u},
            {0xa938u, 1u, 4u, 1u}, {0xa939u, 3u, 3u, 0u},
            {0xa93cu, 2u, 3u, 0u}, {0xa93eu, 3u, 3u, 0u},
            {0xa941u, 3u, 3u, 0u}
        };
        for (unsigned i = 0u; i < sizeof fixed / sizeof fixed[0]; ++i)
            wave->timing[wave->span.count++] = fixed[i];
    } else {
        static const FixedSpanOpcode moving[] = {
            {0xa8ecu, 3u, 4u, 1u}, {0xa8efu, 1u, 4u, 2u},
            {0xa8f0u, 2u, 3u, 0u}, {0xa8f2u, 1u, 2u, 0u},
            {0xa8f3u, 2u, 2u, 0u}, {0xa8f5u, 2u, 3u, 1u},
            {0xa8f7u, 2u, 2u, 0u}, {0xa8f9u, 1u, 2u, 0u},
            {0xa8fau, 2u, 3u, 1u}, {0xa8fcu, 2u, 3u, 1u},
            {0xa8feu, 1u, 2u, 0u}, {0xa8ffu, 2u, 3u, 1u},
            {0xa901u, 1u, 2u, 0u}, {0xa902u, 1u, 2u, 0u},
            {0xa903u, 1u, 2u, 0u}, {0xa904u, 1u, 2u, 0u},
            {0xa905u, 2u, 2u, 0u}, {0xa907u, 1u, 2u, 0u},
            {0xa908u, 1u, 3u, 1u}, {0xa909u, 2u, 2u, 0u},
            {0xa90bu, 1u, 3u, 1u}, {0xa90cu, 1u, 4u, 1u},
            {0xa90du, 2u, 3u, 0u}, {0xa90fu, 4u, 6u, 2u},
            {0xa913u, 2u, 2u, 0u}
        };
        for (unsigned i = 0u; i < sizeof moving / sizeof moving[0]; ++i)
            wave->timing[wave->span.count++] = moving[i];
    }
    wave->stage = WAVE_PREFIX;
}

static void WaveFixedRow(PrimaryWaveClock *wave) {
    const unsigned row = wave->row;
    if (row == 8u || row == 64u) {
        const uint16_t pc = row == 8u ? 0xa94cu : 0xa95au;
        WaveOpcode(wave, pc, 3u, 3u, 0u);
        WaveOpcode(wave, (uint16_t)(pc + 3u), 3u, 3u, 0u);
    }
    const uint16_t pc = row < 8u ? 0xa944u : row < 64u ? 0xa952u : 0xa960u;
    WaveOpcode(wave, pc, 3u, 7u, 2u);
    WaveOpcode(wave, (uint16_t)(pc + 3u), 1u, 2u, 0u);
    WaveOpcode(wave, (uint16_t)(pc + 4u), 1u, 2u, 0u);
    WaveOpcode(wave, (uint16_t)(pc + 5u), 1u, 2u, 0u);
    const bool band_end = row == 7u || row == 63u || row == 71u;
    WaveOpcode(wave, (uint16_t)(pc + 6u), 2u, band_end ? 2u : 3u, 0u);
}

static void WaveMovingRow(PrimaryWaveClock *wave) {
    assert(wave->remaining);
    WaveOpcode(wave, 0xa915u, 3u, wave->row >= 26u ? 7u : 6u, 2u);
    WaveOpcode(wave, 0xa918u, 1u, 2u, 0u);
    --wave->remaining;
    WaveOpcode(wave, 0xa919u, 2u, wave->remaining ? 3u : 2u, 0u);
    if (!wave->remaining) {
        WaveOpcode(wave, 0xa91bu, 2u, 2u, 0u);
        WaveOpcode(wave, 0xa91du, 1u, 2u, 0u);
        WaveOpcode(wave, 0xa91eu, 3u, 3u, 0u);
        wave->remaining = 12u;
    }
    WaveOpcode(wave, 0xa921u, 1u, 2u, 0u);
    WaveOpcode(wave, 0xa922u, 1u, 2u, 0u);
    WaveOpcode(wave, 0xa923u, 2u, 2u, 0u);
    WaveOpcode(wave, 0xa925u, 2u, wave->row == 71u ? 2u : 3u, 0u);
}

static void WaveSuffix(PrimaryWaveClock *wave) {
    if (wave->fixed) {
        static const FixedSpanOpcode fixed[] = {
            {0xa968u, 2u, 3u, 0u}, {0xa96au, 1u, 4u, 1u},
            {0xa96bu, 1u, 5u, 2u}, {0xa96cu, 2u, 2u, 0u},
            {0xa96eu, 3u, 4u, 1u}
        };
        for (unsigned i = 0u; i < sizeof fixed / sizeof fixed[0]; ++i)
            wave->timing[wave->span.count++] = fixed[i];
    } else {
        static const FixedSpanOpcode moving[] = {
            {0xa927u, 1u, 4u, 1u}, {0xa928u, 2u, 3u, 0u},
            {0xa92au, 2u, 3u, 0u}, {0xa92cu, 1u, 5u, 2u},
            {0xa92du, 2u, 2u, 0u}, {0xa92fu, 3u, 4u, 1u}
        };
        for (unsigned i = 0u; i < sizeof moving / sizeof moving[0]; ++i)
            wave->timing[wave->span.count++] = moving[i];
    }
    wave->stage = WAVE_SUFFIX;
}

static void WaveNextSegment(PrimaryWaveClock *wave) {
    BeginFixedSpanOpcode(&wave->span);
    if (wave->span.remaining)
        return;
    assert(wave->span.index == wave->span.count);
    wave->opcodes += wave->span.count;
    CpuState *cpu = wave->span.cpu;
    wave->span = (FixedSpanClock){0};
    wave->span.cpu = cpu;
    wave->span.bank = 0x850000u;
    wave->span.timing = wave->timing;
    if (wave->stage == WAVE_OPEN) {
        WavePrefix(wave);
    } else if (wave->row < 72u) {
        if (wave->fixed)
            WaveFixedRow(wave);
        else
            WaveMovingRow(wave);
        ++wave->row;
        wave->stage = WAVE_ROWS;
    } else {
        assert(wave->stage == WAVE_ROWS);
        WaveSuffix(wave);
    }
    BeginFixedSpanOpcode(&wave->span);
    assert(wave->span.remaining);
}

static uint8_t WaveClockRead(void *context, uint32_t address) {
    PrimaryWaveClock *wave = context;
    const bool opening = wave->stage == WAVE_OPEN && !wave->span.index;
    if (!opening)
        WaveNextSegment(wave);
    const uint8_t value = FixedSpanRead(&wave->span, address);
    if (opening) {
        assert(address == 0x851b23u);
        wave->fixed = value != 0u;
    } else if (address == 0x851b22u) {
        wave->remaining = 3u * (4u - (value & 3u));
    }
    return value;
}

static void WaveClockWrite(void *context, uint32_t address, uint8_t value) {
    PrimaryWaveClock *wave = context;
    WaveNextSegment(wave);
    FixedSpanWrite(&wave->span, address, value);
}

void Lufia2PrimaryWaveClockHook(CpuState *cpu, uint32_t entry) {
    if (!NmiTimerClockSupported(cpu, entry, 555u, 13600u))
        return;
    PrimaryWaveClock wave = {0};
    wave.span.cpu = cpu;
    wave.span.bank = 0x850000u;
    wave.span.timing = wave.timing;
    WaveOpcode(&wave, 0xa8e7u, 3u, 4u, 1u);
    const Lufia2Memory memory = {WaveClockRead, WaveClockWrite, &wave, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleBuildPrimaryWaveTable(&memory, &state, NULL, NULL);
    BeginFixedSpanOpcode(&wave.span);
    wave.opcodes += wave.span.count;
    assert(wave.stage == WAVE_SUFFIX && wave.row == 72u && !wave.span.remaining);
    assert(wave.span.index == wave.span.count);
    assert(wave.opcodes == (wave.fixed ? 380u : 555u));
    assert(result.flow == LUFIA2_EXECUTION_RETURNED);
    assert(result.pc == (wave.fixed ? 0x85a971u : 0x85a932u));
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(wave.opcodes, 0u);
    interp_bridge_pre_opcode_redirect(result.pc);
}
enum { RIPPLE_CLOCK_OPCODES = 277u, RIPPLE_CLOCK_BUDGET = 8000u };

static const FixedSpanOpcode ripple_prefix[] = {
    {0xa736u, 1u, 3u, 1u}, {0xa737u, 2u, 2u, 0u},
    {0xa739u, 1u, 3u, 1u}, {0xa73au, 1u, 4u, 1u},
    {0xa73bu, 1u, 2u, 0u}, {0xa73cu, 3u, 4u, 1u},
    {0xa73fu, 1u, 2u, 0u}, {0xa740u, 1u, 2u, 0u},
    {0xa741u, 3u, 4u, 1u}, {0xa744u, 2u, 2u, 0u},
    {0xa746u, 1u, 2u, 0u}, {0xa747u, 1u, 4u, 2u},
    {0xa748u, 3u, 3u, 0u}, {0xa74bu, 2u, 2u, 0u},
    {0xa74du, 2u, 3u, 1u}
};

static const FixedSpanOpcode ripple_row[] = {
    {0xa74fu, 3u, 4u, 1u}, {0xa752u, 1u, 2u, 0u},
    {0xa753u, 3u, 4u, 1u}, {0xa756u, 4u, 5u, 1u},
    {0xa75au, 1u, 2u, 0u}, {0xa75bu, 1u, 2u, 0u},
    {0xa75cu, 2u, 5u, 2u}, {0xa75eu, 2u, 3u, 0u}
};

static const FixedSpanOpcode ripple_suffix[] = {
    {0xa760u, 1u, 5u, 2u}, {0xa761u, 3u, 6u, 2u},
    {0xa764u, 3u, 6u, 2u}, {0xa767u, 2u, 2u, 0u},
    {0xa769u, 3u, 4u, 1u}, {0xa76cu, 1u, 4u, 1u}
};

typedef struct RippleClock {
    CpuState *cpu;
    FixedSpanClock span;
    FixedSpanOpcode row_timing[8];
    unsigned stage, rows, opcodes;
} RippleClock;

static void RippleClockSpan(RippleClock *clock,
                             const FixedSpanOpcode *timing, unsigned count) {
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->cpu;
    clock->span.bank = 0x850000u;
    clock->span.timing = timing;
    clock->span.count = count;
}

static void RippleClockPrepare(RippleClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count)
        return;
    clock->opcodes += clock->span.count;
    if (!clock->stage) {
        clock->stage = 1u;
        memcpy(clock->row_timing, ripple_row, sizeof ripple_row);
    } else {
        assert(clock->stage == 1u);
        ++clock->rows;
    }
    if (clock->rows == 32u) {
        clock->stage = 2u;
        RippleClockSpan(clock, ripple_suffix, 6u);
    } else {
        clock->row_timing[7].cycles = clock->rows == 31u ? 2u : 3u;
        RippleClockSpan(clock, clock->row_timing, 8u);
    }
}

static uint8_t RippleClockRead(void *context, uint32_t address) {
    RippleClock *clock = context;
    RippleClockPrepare(clock);
    return FixedSpanRead(&clock->span, address);
}

static void RippleClockWrite(void *context, uint32_t address, uint8_t value) {
    RippleClock *clock = context;
    RippleClockPrepare(clock);
    FixedSpanWrite(&clock->span, address, value);
}

void Lufia2RippleRowClockHook(CpuState *cpu, uint32_t entry) {
    if (!NmiTimerClockSupported(cpu, entry, 277u, RIPPLE_CLOCK_BUDGET))
        return;
    RippleClock clock = {0};
    clock.cpu = cpu;
    RippleClockSpan(&clock, ripple_prefix, 15u);
    clock.span.fetch_dispatch_opcode = cpu->coprocessor_master_cycles != cpu->master_cycles;
    const Lufia2Memory memory = {
        RippleClockRead, RippleClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleRippleRow(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x85a76du);
    assert(clock.stage == 2u && clock.rows == 32u &&
        clock.span.index == clock.span.count && !clock.span.remaining);
    clock.opcodes += clock.span.count;
    assert(clock.opcodes == RIPPLE_CLOCK_OPCODES);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.opcodes, 0u);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_RIPPLE_STEPS)
#include "lufia2/battle_ripple_steps.h"

static unsigned RippleStepBudget(uint32_t entry) {
    return entry == 0x85a736u ? 448u : 272u;
}

static bool RippleStepClockSupported(const CpuState *cpu, uint32_t entry) {
    if ((entry != 0x85a736u && entry != 0x85a74fu && entry != 0x85a760u) ||
        cpu->PB != 0x85u || cpu->D || cpu->_flag_D ||
        cpu->m_flag != 1u || cpu->x_flag || !cpu->ram ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        (entry != 0x85a736u && cpu->DB != 0x85u) ||
        !Lufia2DecompFrameReturnCpuReady() || !g_snes || g_snes->vPos >= 262u ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - RippleStepBudget(entry))
        return false;
    if (entry == 0x85a74fu &&
        (cpu->X >= 32u || cpu->Y >= 64u || !cpu->ram[0x33u] ||
         cpu->ram[0x33u] > 32u))
        return false;
    const unsigned budget = RippleStepBudget(entry);
    if (g_snes->inNmi) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
        const unsigned frame_offset = entry == 0x85a736u ? 1u : 4u;
        if (!Lufia2DecompNmiHasInterruptOwner() || cpu->DB != 0x85u ||
            cpu->emulation || cpu->S < 0x1f00u || cpu->S > 0x1ffau ||
            !g_snes->dma || g_snes->ram != cpu->ram || g_snes->inIrq ||
            g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
            g_snes->hPos >= 1364u ||
            g_snes->beamMasterLast != cpu->master_cycles ||
            g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
            cpu->ram[cpu->S + frame_offset] != 0x3bu ||
            cpu->ram[cpu->S + frame_offset + 1u] != 0x8fu)
            return false;
        for (unsigned channel = 0u; channel < 8u; ++channel)
            if (g_snes->dma->channel[channel].dmaActive)
                return false;
        uint64_t phase, clock;
        snes_refresh_state_get(&phase, &clock);
        if (phase >= 1364u || clock != cpu->master_cycles)
            return false;
        const unsigned next_line = g_snes->vPos < 225u ? 225u : 262u;
        const uint64_t before_edge =
            (uint64_t)(next_line - g_snes->vPos) * 1364u - g_snes->hPos;
        return budget < before_edge && NmiSpanAvoidsHdma(g_snes, budget, true);
#else
        return false;
#endif
    }
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry,
            entry == 0x85a760u ? 0x1ffcu : 0x1fffu,
            entry == 0x85a736u, fence - budget - 1u, budget))
        return false;
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    return phase < 1364u && clock == cpu->master_cycles;
}

void Lufia2RippleStepClockHook(CpuState *cpu, uint32_t entry) {
    if (!RippleStepClockSupported(cpu, entry))
        return;
    static const FixedSpanOpcode prepare[] = {
        {0xa736u, 1u, 3u, 1u}, {0xa737u, 2u, 2u, 0u},
        {0xa739u, 1u, 3u, 1u}, {0xa73au, 1u, 4u, 1u},
        {0xa73bu, 1u, 2u, 0u}, {0xa73cu, 3u, 4u, 1u},
        {0xa73fu, 1u, 2u, 0u}, {0xa740u, 1u, 2u, 0u},
        {0xa741u, 3u, 4u, 1u}, {0xa744u, 2u, 2u, 0u},
        {0xa746u, 1u, 2u, 0u}, {0xa747u, 1u, 4u, 2u},
        {0xa748u, 3u, 3u, 0u}, {0xa74bu, 2u, 2u, 0u},
        {0xa74du, 2u, 3u, 1u}
    };
    FixedSpanOpcode row[] = {
        {0xa74fu, 3u, 4u, 1u}, {0xa752u, 1u, 2u, 0u},
        {0xa753u, 3u, 4u, 1u}, {0xa756u, 4u, 5u, 1u},
        {0xa75au, 1u, 2u, 0u}, {0xa75bu, 1u, 2u, 0u},
        {0xa75cu, 2u, 5u, 2u}, {0xa75eu, 2u, 3u, 0u}
    };
    static const FixedSpanOpcode finish[] = {
        {0xa760u, 1u, 5u, 2u}, {0xa761u, 3u, 6u, 2u},
        {0xa764u, 3u, 6u, 2u}, {0xa767u, 2u, 2u, 0u},
        {0xa769u, 3u, 4u, 1u}, {0xa76cu, 1u, 4u, 1u}
    };
    row[7].cycles = cpu->ram[0x33u] == 1u ? 2u : 3u;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x850000u;
    clock.timing = entry == 0x85a736u ? prepare
        : entry == 0x85a74fu ? row : finish;
    clock.count = entry == 0x85a736u ? 15u : entry == 0x85a74fu ? 8u : 6u;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = entry == 0x85a736u
        ? Lufia2BattleRipplePrepareStep(&memory, &state)
        : entry == 0x85a74fu ? Lufia2BattleRippleRowStep(&memory, &state)
        : Lufia2BattleRippleFinishStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_RIPPLE_WORD_STEPS)
#include "lufia2/battle_ripple_steps.h"
#include "nmi_owner.h"

void Lufia2RippleWordClockHook(CpuState *cpu, uint32_t entry);

bool Lufia2RippleWordRowHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x85aa61u && hook == Lufia2RippleWordClockHook;
}

static bool RippleWordClockReady(CpuState *cpu, uint32_t entry, bool *fetch_dispatch_opcode) {
    *fetch_dispatch_opcode = false;
    if (entry != 0x85aa61u || cpu->PB != 0x85u || cpu->emulation ||
        cpu->m_flag || !cpu->x_flag || cpu->X >= 0xa8u || (cpu->X & 1u) ||
        !cpu->Y || cpu->Y > 12u || !cpu->ram || !g_snes ||
        g_snes->ram != cpu->ram || g_snes->vPos >= 262u ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) || !Lufia2DecompFrameReturnCpuReady())
        return false;
    const bool next_run = cpu->Y == 1u;
    const unsigned count = next_run ? 10u : 7u;
    const unsigned fetched = next_run ? 19u : 13u;
    const unsigned master = fetched * cpu_region_speed(entry) + 46u -
        (cpu->X == 0xa6u ? 6u : 0u);
    const unsigned budget = master + 40u;
    if (cpu->master_cycles > UINT64_MAX - budget)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return false;
    if (g_snes->inNmi) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
        if (!Lufia2DecompNmiHasInterruptOwner() || cpu->DB != 0x85u ||
            cpu->D || cpu->_flag_D || cpu->S < 0x1f00u || cpu->S > 0x1ffbu ||
            !g_snes->dma || g_snes->inIrq || g_snes->hIrqEnabled ||
            g_snes->vIrqEnabled || g_snes->hPos >= 1364u ||
            g_snes->beamMasterLast != cpu->master_cycles ||
            g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
            cpu->ram[cpu->S + 3u] != 0x3bu || cpu->ram[cpu->S + 4u] != 0x8fu ||
            current != cpu->master_cycles)
            return false;
        for (unsigned channel = 0u; channel < 8u; ++channel)
            if (g_snes->dma->channel[channel].dmaActive)
                return false;
        const unsigned next_line = g_snes->vPos < 225u ? 225u : 262u;
        const uint64_t before_edge =
            (uint64_t)(next_line - g_snes->vPos) * 1364u - g_snes->hPos;
        const bool reaches_phase_edge = budget >= before_edge;
        if (reaches_phase_edge) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
            if (!g_snes->hdmaBeamOff || Lufia2DecompFrameReturnDeadline() || snesrecomp_beam_hold_active())
                return false;
#else
            return false;
#endif
        }
        if (!NmiSpanAvoidsHdma(g_snes, budget, true) ||
            !Lufia2DecompFrameRangeAllows(entry, 0x85aa74u, Lufia2RippleWordRowHookOwned))
            return false;
        *fetch_dispatch_opcode = reaches_phase_edge;
        return true;
#else
        return false;
#endif
    }
    if (Lufia2DecompFrameOwnedSpanBudget(entry, 0x85aa74u,
            Lufia2RippleWordClockHook) < count)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
        g_snes->hPos < 1024u ? 1024u : 1364u;
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true,
        fence - budget - 1u, budget);
}

void Lufia2RippleWordClockHook(CpuState *cpu, uint32_t entry) {
    bool fetch_dispatch_opcode;
    if (!RippleWordClockReady(cpu, entry, &fetch_dispatch_opcode))
        return;
    FixedSpanOpcode timing[10] = {
        {0xaa61u, 4u, 6u, 2u}, {0xaa65u, 1u, 2u, 0u},
        {0xaa66u, 2u, cpu->Y == 1u ? 2u : 3u, 0u}
    };
    unsigned count = 3u;
    if (cpu->Y == 1u) {
        timing[count++] = (FixedSpanOpcode){0xaa68u, 2u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0xaa6au, 1u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0xaa6bu, 3u, 3u, 0u};
    }
    timing[count++] = (FixedSpanOpcode){0xaa6eu, 1u, 2u, 0u};
    timing[count++] = (FixedSpanOpcode){0xaa6fu, 1u, 2u, 0u};
    timing[count++] = (FixedSpanOpcode){0xaa70u, 2u, 2u, 0u};
    timing[count++] = (FixedSpanOpcode){0xaa72u, 2u,
        cpu->X == 0xa6u ? 2u : 3u, 0u};
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x850000u;
    clock.timing = timing;
    clock.count = count;
    clock.fetch_dispatch_opcode = fetch_dispatch_opcode;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleRippleWordRowStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#if defined(LUFIA2_HAVE_NATIVE_RIPPLE_WORD_PHASES)
#include "ripple_word_clock.h"

void Lufia2RippleWordPhaseClockHook(CpuState *cpu, uint32_t entry);

uint32_t Lufia2DecompRippleWordPhaseHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2RippleWordPhaseClockHook)
        return 0u;
    return pc == 0x85aa3du ? 0x85aa61u : pc == 0x85aa74u ? 0x85aa7eu : 0u;
}

bool Lufia2RippleWordPhaseHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2DecompRippleWordPhaseHookEnd(pc, hook) != 0u;
}

static unsigned RippleWordPhaseClockBudget(CpuState *cpu, uint32_t entry) {
    const bool prepare = entry == 0x85aa3du;
    uint64_t reserve = prepare ? 512u : 192u;
    const unsigned return_offset = prepare ? 1u : 3u;
    const uint32_t end = prepare ? 0x85aa61u : 0x85aa7eu;
    if ((!prepare && entry != 0x85aa74u) || cpu != &g_cpu ||
        cpu->PB != 0x85u || cpu->DB != 0x85u || cpu->D || cpu->_flag_D ||
        cpu->emulation || cpu->m_flag != prepare || cpu->x_flag != !prepare ||
        !cpu->ram || !g_snes || g_snes->ram != cpu->ram ||
        !g_snes->inNmi || g_snes->inIrq || g_snes->vPos >= 262u ||
        cpu->S < (prepare ? 0x1f02u : 0x1f00u) || cpu->S > 0x1ffbu ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompNmiHasInterruptOwner() || !Lufia2DecompFrameReturnCpuReady() ||
        !g_snes->dma || !g_snes->apu || !g_snes->cart ||
        !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize < 0x2aa7eu ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled || g_snes->hPos >= 1364u ||
        g_snes->beamMasterLast != cpu->master_cycles ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
        (g_snes->dma->hdmaPendingInit && !g_snes->hdmaBeamOff) || snesrecomp_beam_hold_active() ||
        cpu->ram[cpu->S + return_offset] != 0x3bu ||
        cpu->ram[cpu->S + return_offset + 1u] != 0x8fu ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2RippleWordPhaseHookOwned))
        return 0u;
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return 0u;
    if (!ReserveNmiRefresh(cpu, prepare, &reserve))
        return 0u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline && (deadline <= cpu->master_cycles ||
        deadline - cpu->master_cycles < reserve))
        return 0u;
    const unsigned next_line = g_snes->vPos < 225u ? 225u : 262u;
    const uint64_t before_edge =
        (uint64_t)(next_line - g_snes->vPos) * 1364u - g_snes->hPos;
    return reserve < before_edge && NmiSpanAvoidsHdma(g_snes, reserve, true) ? (unsigned)reserve : 0u;
}

void Lufia2RippleWordPhaseClockHook(CpuState *cpu, uint32_t entry) {
    const unsigned budget = RippleWordPhaseClockBudget(cpu, entry);
    if (!budget)
        return;
    static const FixedSpanOpcode prepare[] = {
        {0xaa3du, 3u, 4u, 1u}, {0xaa40u, 1u, 4u, 2u},
        {0xaa41u, 2u, 3u, 0u}, {0xaa43u, 1u, 2u, 0u},
        {0xaa44u, 2u, 2u, 0u}, {0xaa46u, 2u, 3u, 1u},
        {0xaa48u, 2u, 2u, 0u}, {0xaa4au, 1u, 2u, 0u},
        {0xaa4bu, 2u, 3u, 1u}, {0xaa4du, 2u, 3u, 1u},
        {0xaa4fu, 1u, 2u, 0u}, {0xaa50u, 2u, 3u, 1u},
        {0xaa52u, 1u, 2u, 0u}, {0xaa53u, 1u, 2u, 0u},
        {0xaa54u, 1u, 2u, 0u}, {0xaa55u, 1u, 2u, 0u},
        {0xaa56u, 2u, 2u, 0u}, {0xaa58u, 1u, 2u, 0u},
        {0xaa59u, 2u, 3u, 0u}, {0xaa5bu, 4u, 6u, 2u},
        {0xaa5fu, 2u, 2u, 0u}
    };
    static const FixedSpanOpcode finish[] = {
        {0xaa74u, 2u, 3u, 0u}, {0xaa76u, 2u, 3u, 0u},
        {0xaa78u, 1u, 5u, 2u}, {0xaa79u, 2u, 2u, 0u},
        {0xaa7bu, 3u, 4u, 1u}
    };
    _Static_assert(sizeof prepare / sizeof *prepare ==
        LUFIA2_NMI_RIPPLE_WORD_PREPARE_OPCODES, "word ripple preparation budget");
    _Static_assert(sizeof finish / sizeof *finish ==
        LUFIA2_NMI_RIPPLE_WORD_FINISH_OPCODES, "word ripple completion budget");
    const bool preparing = entry == 0x85aa3du;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x850000u,
        .timing = preparing ? prepare : finish,
        .count = preparing ? LUFIA2_NMI_RIPPLE_WORD_PREPARE_OPCODES
                           : LUFIA2_NMI_RIPPLE_WORD_FINISH_OPCODES,
        .fetch_dispatch_opcode = g_snes->dma->hdmaPendingInit != 0u ||
            cpu->coprocessor_master_cycles != cpu->master_cycles};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = preparing
        ? Lufia2BattleRippleWordPrepareStep(&memory, &state)
        : Lufia2BattleRippleWordFinishStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        result.pc == (preparing ? 0x85aa61u : 0x85aa7eu));
    assert(cpu->master_cycles - start <= budget);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_WAVE_FILL_STEPS)
#include "lufia2/battle_wave_fill_steps.h"

enum { WAVE_FILL_WORD_BUDGET = 448u, WAVE_FILL_WORD_OPCODES = 15u };

void Lufia2WaveFillWordHook(CpuState *cpu, uint32_t entry);

static bool WaveFillWordHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x85aef5u && hook == Lufia2WaveFillWordHook;
}

static bool WaveFillWordClockSupported(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x85aef5u || cpu->PB != 0x85u || cpu->DB != 0x85u ||
        cpu->D || cpu->emulation || cpu->_flag_D || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->X >= 0x0160u || (cpu->X & 1u) ||
        cpu->Y >= 0x0040u || (cpu->Y & 1u) ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) || !cpu->ram ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->master_cycles > UINT64_MAX - WAVE_FILL_WORD_BUDGET ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !g_snes || !g_snes->dma || g_snes->ram != cpu->ram ||
        g_snes->beamMasterLast != cpu->master_cycles)
        return false;
    uint64_t phase, refresh_clock;
    snes_refresh_state_get(&phase, &refresh_clock);
    if (phase >= 1364u || refresh_clock != cpu->master_cycles ||
        !Lufia2DecompFrameRangeAllows(entry, 0x85af15u, WaveFillWordHookOwned))
        return false;
    if (!g_snes->inNmi) {
        const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
            ? 1024u : 1364u;
        return Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu,
            false, fence - WAVE_FILL_WORD_BUDGET - 1u, WAVE_FILL_WORD_BUDGET);
    }
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
    if (!Lufia2DecompNmiHasInterruptOwner() || g_snes->inIrq ||
        !g_snes->hdmaBeamOff || g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->hPos >= 1364u || g_snes->vPos >= 262u ||
        cpu->S < 0x1f00u || cpu->S > 0x1ffau ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
        cpu->ram[cpu->S + 4u] != 0x3bu || cpu->ram[cpu->S + 5u] != 0x8fu)
        return false;
    for (unsigned channel = 0; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    const unsigned next_line = g_snes->vPos < 225u ? 225u : 262u;
    const uint64_t before_edge =
        (uint64_t)(next_line - g_snes->vPos) * 1364u - g_snes->hPos;
    return WAVE_FILL_WORD_BUDGET < before_edge;
#else
    return false;
#endif
}

void Lufia2WaveFillWordHook(CpuState *cpu, uint32_t entry) {
    if (!WaveFillWordClockSupported(cpu, entry))
        return;
    FixedSpanOpcode timing[15] = {
        {0xaef5u, 2u, 3u, 0u}, {0xaef7u, 3u, 5u, 2u},
        {0xaefau, 1u, 2u, 0u}, {0xaefbu, 3u, 5u, 2u},
        {0xaefeu, 4u, 6u, 2u}, {0xaf02u, 2u, 3u, 0u},
        {0xaf04u, 1u, 2u, 0u}, {0xaf05u, 1u, 2u, 0u},
        {0xaf06u, 1u, 2u, 0u}, {0xaf07u, 1u, 2u, 0u},
        {0xaf08u, 3u, 3u, 0u},
        {0xaf0bu, 2u, (uint8_t)(cpu->Y == 0x003eu ? 2u : 3u), 0u}
    };
    unsigned count = 12u;
    if (cpu->Y == 0x003eu)
        timing[count++] = (FixedSpanOpcode){0xaf0du, 3u, 3u, 0u};
    timing[count++] = (FixedSpanOpcode){0xaf10u, 3u, 3u, 0u};
    timing[count++] = (FixedSpanOpcode){0xaf13u, 2u,
        (uint8_t)(cpu->X == 0x015eu ? 2u : 3u), 0u};
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x850000u;
    clock.timing = timing;
    clock.count = count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleWaveFillWordStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    assert(result.pc == 0x85aef5u || result.pc == 0x85af15u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_SPRITE_OVERLAYS)
enum { SPRITE_OVERLAY_MAX_COUNT = 6u };

typedef struct SpriteOverlayPlan {
    unsigned count;
    unsigned opcode_count;
    unsigned cycles;
    uint16_t sprite_counts[SPRITE_OVERLAY_MAX_COUNT];
} SpriteOverlayPlan;

static const FixedSpanOpcode sprite_overlay_setup[] = {
    {0xb680u, 3u, 4u, 1u}, {0xb683u, 2u, 2u, 0u},
    {0xb685u, 2u, 3u, 0u}, {0xb687u, 2u, 2u, 0u},
    {0xb689u, 2u, 3u, 1u}
};
static const FixedSpanOpcode sprite_overlay_assign[] = {
    {0xb68bu, 3u, 5u, 1u}, {0xb68eu, 1u, 2u, 0u},
    {0xb68fu, 3u, 4u, 1u}, {0xb692u, 1u, 2u, 0u},
    {0xb693u, 3u, 4u, 1u}, {0xb696u, 2u, 3u, 0u}
};
static const FixedSpanOpcode sprite_overlay_visit_setup[] = {
    {0xb698u, 2u, 3u, 0u}, {0xb69au, 3u, 4u, 1u},
    {0xb69du, 2u, 3u, 0u}, {0xb6a0u, 2u, 3u, 1u},
    {0xb6a2u, 3u, 3u, 0u}
};
static const FixedSpanOpcode sprite_overlay_disabled[] = {
    {0xb6a5u, 3u, 4u, 1u}, {0xb6a8u, 2u, 3u, 0u},
    {0xb6f6u, 1u, 2u, 0u}, {0xb6f7u, 3u, 3u, 0u},
    {0xb6fau, 2u, 5u, 2u}, {0xb6fcu, 2u, 2u, 0u},
    {0xb6feu, 2u, 3u, 0u}
};

static const FixedSpanOpcode sprite_overlay_active_setup[] = {
    {0xb6aau, 3u, 4u, 1u},
    {0xb6adu, 2u, 3u, 1u},
    {0xb6afu, 3u, 4u, 1u},
    {0xb6b2u, 2u, 3u, 1u},
    {0xb6b4u, 3u, 4u, 1u},
    {0xb6b7u, 2u, 3u, 1u},
    {0xb6b9u, 3u, 4u, 1u},
    {0xb6bcu, 1u, 4u, 2u},
    {0xb6bdu, 2u, 3u, 0u},
    {0xb6bfu, 3u, 3u, 0u},
    {0xb6c2u, 1u, 2u, 0u},
    {0xb6c3u, 1u, 2u, 0u},
    {0xb6c4u, 1u, 2u, 0u},
    {0xb6c5u, 3u, 5u, 2u},
    {0xb6c8u, 3u, 3u, 0u},
    {0xb6cbu, 2u, 4u, 2u},
    {0xb6cdu, 1u, 2u, 0u},
    {0xb6ceu, 1u, 2u, 0u},
    {0xb6cfu, 2u, 4u, 2u},
    {0xb6d1u, 1u, 2u, 0u},
    {0xb6d2u, 2u, 3u, 0u},
};

static const FixedSpanOpcode sprite_overlay_active_sprite[] = {
    {0xb6d4u, 2u, 3u, 1u},
    {0xb6d6u, 1u, 2u, 0u},
    {0xb6d7u, 4u, 5u, 1u},
    {0xb6dbu, 3u, 6u, 1u},
    {0xb6deu, 1u, 2u, 0u},
    {0xb6dfu, 1u, 2u, 0u},
    {0xb6e0u, 2u, 3u, 1u},
    {0xb6e2u, 1u, 2u, 0u},
    {0xb6e3u, 4u, 5u, 1u},
    {0xb6e7u, 3u, 6u, 1u},
    {0xb6eau, 1u, 2u, 0u},
    {0xb6ebu, 1u, 2u, 0u},
    {0xb6ecu, 1u, 2u, 0u},
    {0xb6edu, 1u, 2u, 0u},
    {0xb6eeu, 1u, 2u, 0u},
    {0xb6efu, 1u, 2u, 0u},
    {0xb6f0u, 1u, 2u, 0u},
    {0xb6f1u, 2u, 5u, 2u},
    {0xb6f3u, 2u, 2u, 0u},
};

static bool PlanSpriteOverlays(const uint8_t *ram, SpriteOverlayPlan *plan) {
    const unsigned count = ram[0x154eu];
    if (count > SPRITE_OVERLAY_MAX_COUNT)
        return false;
    *plan = (SpriteOverlayPlan){.count = count,
        .opcode_count = count ? 9u + 13u * count : 2u,
        .cycles = count ? 27u + 42u * count : 7u};
    for (unsigned overlay = 0u; overlay < count; ++overlay) {
        if (!ram[0x1534u + overlay])
            continue;
        const unsigned sprites = ram[0x157fu + overlay] ? ram[0x157fu + overlay] : 256u;
        plan->sprite_counts[overlay] = (uint16_t)sprites;
        plan->opcode_count += 22u + 19u * sprites;
        plan->cycles += 69u + 58u * sprites;
    }
    return true;
}

static FixedSpanOpcode SpriteOverlayOpcode(const SpriteOverlayPlan *plan, unsigned index) {
    assert(index < plan->opcode_count);
    if (!plan->count) {
        FixedSpanOpcode opcode = sprite_overlay_setup[index];
        if (index == 1u)
            ++opcode.cycles;
        return opcode;
    }
    if (index < 5u)
        return sprite_overlay_setup[index];
    index -= 5u;
    if (index < 6u * plan->count) {
        FixedSpanOpcode opcode = sprite_overlay_assign[index % 6u];
        if (index + 1u == 6u * plan->count)
            --opcode.cycles;
        return opcode;
    }
    index -= 6u * plan->count;
    if (index < 5u)
        return sprite_overlay_visit_setup[index];
    index -= 5u;
    if (plan->opcode_count == 9u + 13u * plan->count) {
        FixedSpanOpcode opcode = sprite_overlay_disabled[index % 7u];
        if (index + 2u == 7u * plan->count)
            ++opcode.cycles;
        return opcode;
    }
    for (unsigned overlay = 0u; overlay < plan->count; ++overlay) {
        const unsigned sprites = plan->sprite_counts[overlay];
        const unsigned active_length = sprites ? 22u + 19u * sprites : 0u;
        const unsigned length = 7u + active_length - (overlay + 1u == plan->count);
        if (index >= length) {
            index -= length;
            continue;
        }
        if (index < 2u) {
            FixedSpanOpcode opcode = sprite_overlay_disabled[index];
            if (sprites && index == 1u)
                --opcode.cycles;
            return opcode;
        }
        index -= 2u;
        if (sprites) {
            if (index < 21u)
                return sprite_overlay_active_setup[index];
            index -= 21u;
            if (index < 19u * sprites) {
                FixedSpanOpcode opcode = sprite_overlay_active_sprite[index % 19u];
                if (index % 19u == 18u && index + 1u < 19u * sprites)
                    ++opcode.cycles;
                return opcode;
            }
            index -= 19u * sprites;
            if (!index)
                return (FixedSpanOpcode){0xb6f5u, 1u, 5u, 2u};
            --index;
        }
        FixedSpanOpcode opcode = sprite_overlay_disabled[index + 2u];
        if (overlay + 1u == plan->count && index == 3u)
            ++opcode.cycles;
        return opcode;
    }
    assert(false);
    return (FixedSpanOpcode){0};
}


void Lufia2SpriteOverlaysHook(CpuState *cpu, uint32_t entry);

bool Lufia2SpriteOverlayHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x81b680u && hook == Lufia2SpriteOverlaysHook;
}

typedef struct SpriteOverlayClock {
    FixedSpanClock span;
    const SpriteOverlayPlan *plan;
    FixedSpanOpcode timing[32];
    unsigned completed, last_progress;
} SpriteOverlayClock;

static void PrepareSpriteOverlayClock(SpriteOverlayClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index < clock->span.count)
            return;
        for (unsigned opcode = 0u, mask = clock->span.progress_mask;
             mask; ++opcode, mask >>= 1u)
            if (mask & 1u)
                clock->last_progress = clock->completed + opcode + 1u;
        clock->completed += clock->span.count;
        const unsigned remaining = clock->plan->opcode_count - clock->completed;
        const unsigned count = remaining < 32u ? remaining : 32u;
        for (unsigned index = 0u; index < count; ++index)
            clock->timing[index] = SpriteOverlayOpcode(clock->plan, clock->completed + index);
        clock->span = (FixedSpanClock){.cpu = clock->span.cpu, .bank = 0x810000u,
            .timing = clock->timing, .count = count};
        if (!count)
            return;
    }
}

static uint8_t SpriteOverlayRead(void *context, uint32_t address) {
    SpriteOverlayClock *clock = context;
    PrepareSpriteOverlayClock(clock);
    return FixedSpanRead(&clock->span, address);
}

static void SpriteOverlayWrite(void *context, uint32_t address, uint8_t value) {
    SpriteOverlayClock *clock = context;
    PrepareSpriteOverlayClock(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static unsigned SpriteOverlayReserve(const SpriteOverlayPlan *plan) {
    const unsigned master = 8u * plan->cycles;
    return master + 80u * (master / 1284u + 2u);
}

static bool SpriteOverlayWindowSupported(const CpuState *cpu, unsigned reserve) {
#if defined(SNES_COSIM) || (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return false;
#endif
    if (cpu != &g_cpu || !cpu->ram || cpu->PB != 0x81u || cpu->emulation ||
        cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !((cpu->DB & 0x7fu) < 0x40u || cpu->DB == 0x7eu) ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0xb700u ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x81b680u, 0x1ffcu,
            false, 1363u, reserve) || g_snes->vPos >= 262u ||
        (!g_snes->hdmaBeamOff && g_snes->vPos < 225u) ||
        g_snes->dma->hdmaPendingInit)
        return false;
    const unsigned edge = g_snes->vPos < 225u ? 225u : 262u;
    if ((edge - g_snes->vPos) * 1364u - g_snes->hPos < reserve)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

void Lufia2SpriteOverlaysHook(CpuState *cpu, uint32_t entry) {
    if (entry != 0x81b680u || !SpriteOverlayWindowSupported(cpu, 0u))
        return;
    SpriteOverlayPlan plan;
    if (!PlanSpriteOverlays(cpu->ram, &plan) ||
        !Lufia2DecompFrameRangeAllows(entry, 0x81b700u, Lufia2SpriteOverlayHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, 0x81b700u,
            Lufia2SpriteOverlaysHook) < plan.opcode_count)
        return;
    const unsigned reserve = SpriteOverlayReserve(&plan);
    if (!SpriteOverlayWindowSupported(cpu, reserve))
        return;
    const uint64_t start = cpu->master_cycles;
    SpriteOverlayClock clock = {.span = {.cpu = cpu}, .plan = &plan};
    const Lufia2Memory memory = {SpriteOverlayRead, SpriteOverlayWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleApplySpritePositionOverlays(&memory, &state);
    PrepareSpriteOverlayClock(&clock);
    assert(clock.completed == plan.opcode_count && !clock.span.remaining &&
        result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == 0x81b700u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2DecompFrameReturnCompleteSpan(clock.completed, clock.last_progress);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TRANSITION_STEPS)
#include "lufia2/battle_transition_steps.h"

enum { SWIRL_RIM_CLOCK_BUDGET = 532u };

void Lufia2SwirlRimStepHook(CpuState *cpu, uint32_t entry);

bool Lufia2SwirlRimHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x848c91u && hook == Lufia2SwirlRimStepHook;
}

static bool SwirlRimClockSupported(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x848c91u || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        cpu->X > 0xffu || cpu->Y >= 0x40u || (cpu->Y & 1u) ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        cpu->S < 0x1f10u || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - SWIRL_RIM_CLOCK_BUDGET || !g_snes)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false,
            fence - SWIRL_RIM_CLOCK_BUDGET - 1u, SWIRL_RIM_CLOCK_BUDGET))
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    return refresh_phase < 1364u &&
        (!refresh_clock || refresh_clock == cpu->master_cycles) &&
        Lufia2DecompFrameRangeAllows(entry, 0x848cbfu, Lufia2SwirlRimHookOwned);
}

void Lufia2SwirlRimStepHook(CpuState *cpu, uint32_t entry) {
    if (!SwirlRimClockSupported(cpu, entry))
        return;
    FixedSpanOpcode timing[] = {
        {0x8c91u, 4u, 5u, 1u}, {0x8c95u, 4u, 5u, 1u},
        {0x8c99u, 2u, 3u, 0u}, {0x8c9bu, 4u, 6u, 2u},
        {0x8c9fu, 1u, 2u, 0u}, {0x8ca0u, 4u, 6u, 2u},
        {0x8ca4u, 3u, 3u, 0u}, {0x8ca7u, 3u, 3u, 0u},
        {0x8caau, 3u, 7u, 2u}, {0x8cadu, 1u, 2u, 0u},
        {0x8caeu, 1u, 2u, 0u}, {0x8cafu, 3u, 3u, 0u},
        {0x8cb2u, 3u, 3u, 0u}, {0x8cb5u, 1u, 2u, 0u},
        {0x8cb6u, 2u, 3u, 0u}, {0x8cb8u, 1u, 2u, 0u},
        {0x8cb9u, 1u, 2u, 0u}, {0x8cbau, 3u, 3u, 0u},
        {0x8cbdu, 2u, 3u, 0u}
    };
    if (cpu->Y == 0x3eu)
        timing[18].cycles = 2u;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x840000u;
    clock.timing = timing;
    clock.count = 19u;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleSwirlRimRowStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
void Lufia2SwirlHdmaRowHook(CpuState *cpu, uint32_t entry);
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_SWIRL_PARTS)
void Lufia2SwirlPartClockHook(CpuState *cpu, uint32_t entry);
void Lufia2SwirlHdmaDispatchHook(CpuState *cpu, uint32_t entry);
#endif

bool Lufia2SwirlHdmaHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook == Lufia2SwirlHdmaRowHook)
        return pc == 0x848cddu;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_SWIRL_PARTS)
    if (hook == Lufia2SwirlHdmaDispatchHook)
        return pc == 0x848cddu;
    if (hook == Lufia2SwirlPartClockHook)
        return pc == 0x848cddu || pc == 0x848ce7u || pc == 0x848cf3u;
#endif
    return false;
}

enum { SWIRL_HDMA_ROW_BUDGET = 514u };

static bool SwirlHdmaClockSupported(const CpuState *cpu, uint32_t entry) {
    const bool first_half = cpu->Y < 0xe0u && !(cpu->Y & 1u);
    const bool second_half = cpu->Y >= 0xe1u && cpu->Y < 0x1c1u && (cpu->Y & 1u);
    if (entry != 0x848cddu || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || cpu->X > 0xffu ||
        (!first_half && !second_half) ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - SWIRL_HDMA_ROW_BUDGET || !g_snes)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false,
            fence - SWIRL_HDMA_ROW_BUDGET - 1u, SWIRL_HDMA_ROW_BUDGET))
        return false;
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    return phase < 1364u && (!clock || clock == cpu->master_cycles) &&
        Lufia2DecompFrameRangeAllows(entry, 0x848d08u, Lufia2SwirlHdmaHookOwned);
}

void Lufia2SwirlHdmaRowHook(CpuState *cpu, uint32_t entry) {
    if (!SwirlHdmaClockSupported(cpu, entry))
        return;
    FixedSpanOpcode timing[19] = {
        {0x8cddu, 4u, 5u, 1u}, {0x8ce1u, 4u, 5u, 1u},
        {0x8ce5u, 2u, 3u, 0u}, {0x8ce7u, 4u, 6u, 2u},
        {0x8cebu, 1u, 2u, 0u}, {0x8cecu, 4u, 6u, 2u},
        {0x8cf0u, 3u, 7u, 2u}, {0x8cf3u, 1u, 2u, 0u},
        {0x8cf4u, 1u, 2u, 0u}, {0x8cf5u, 3u, 3u, 0u},
        {0x8cf8u, 1u, 2u, 0u}, {0x8cf9u, 2u, 3u, 0u},
        {0x8cfbu, 1u, 2u, 0u}, {0x8cfcu, 1u, 2u, 0u},
        {0x8cfdu, 3u, 3u, 0u}, {0x8d00u, 2u, 3u, 0u}
    };
    unsigned count = 16u;
    if (cpu->Y == 0xdeu) {
        timing[15].cycles = 2u;
        timing[count++] = (FixedSpanOpcode){0x8d02u, 1u, 2u, 0u};
    }
    timing[count++] = (FixedSpanOpcode){0x8d03u, 3u, 3u, 0u};
    timing[count++] = (FixedSpanOpcode){0x8d06u, 2u,
        (uint8_t)(cpu->Y == 0x1bfu ? 2u : 3u), 0u};
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x840000u;
    clock.timing = timing;
    clock.count = count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleSwirlHdmaRowStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    assert(result.pc == 0x848cddu || result.pc == 0x848d08u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_SWIRL_PARTS)
#include "lufia2/battle_swirl_steps.h"

static unsigned SwirlPartBudget(const CpuState *cpu, uint32_t entry) {
    if (entry == 0x848cddu)
        return 144u;
    if (entry == 0x848ce7u)
        return 208u;
    const unsigned fetch = cpu_region_speed(entry);
    unsigned budget = 20u * fetch + 88u;
    if (cpu->Y == 0xdeu)
        budget += fetch;
    if (cpu->Y == 0x1bfu)
        budget -= 6u;
    return budget;
}

static bool SwirlPartClockSupported(const CpuState *cpu, uint32_t entry) {
    const bool prepare = entry == 0x848cddu;
    const bool first_half = cpu->Y < 0xe0u && !(cpu->Y & 1u);
    const bool second_half = cpu->Y >= 0xe1u && cpu->Y < 0x1c1u && (cpu->Y & 1u);
    if ((!prepare && entry != 0x848ce7u && entry != 0x848cf3u) ||
        cpu->PB != 0x84u || cpu->m_flag != (unsigned)prepare || cpu->x_flag ||
        cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || cpu->X > 0xffu ||
        (!first_half && !second_half) ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() || !g_snes || g_snes->vPos >= 262u ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - SwirlPartBudget(cpu, entry))
        return false;
    const unsigned budget = SwirlPartBudget(cpu, entry);
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu,
            !prepare, fence - budget - 1u, budget))
        return false;
    const uint32_t end = prepare ? 0x848ce7u
        : entry == 0x848ce7u ? 0x848cf3u : 0x848d08u;
    if (!Lufia2DecompFrameRangeQuiet(entry + 1u, end))
        return false;
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    return phase < 1364u && (!clock || clock == cpu->master_cycles);
}

void Lufia2SwirlPartClockHook(CpuState *cpu, uint32_t entry) {
    if (!SwirlPartClockSupported(cpu, entry))
        return;
    static const FixedSpanOpcode prepare[] = {
        {0x8cddu, 4u, 5u, 1u}, {0x8ce1u, 4u, 5u, 1u},
        {0x8ce5u, 2u, 3u, 0u}
    };
    static const FixedSpanOpcode store[] = {
        {0x8ce7u, 4u, 6u, 2u}, {0x8cebu, 1u, 2u, 0u},
        {0x8cecu, 4u, 6u, 2u}, {0x8cf0u, 3u, 7u, 2u}
    };
    FixedSpanOpcode advance[12] = {
        {0x8cf3u, 1u, 2u, 0u}, {0x8cf4u, 1u, 2u, 0u},
        {0x8cf5u, 3u, 3u, 0u}, {0x8cf8u, 1u, 2u, 0u},
        {0x8cf9u, 2u, 3u, 0u}, {0x8cfbu, 1u, 2u, 0u},
        {0x8cfcu, 1u, 2u, 0u}, {0x8cfdu, 3u, 3u, 0u},
        {0x8d00u, 2u, 3u, 0u}
    };
    unsigned count = 9u;
    if (cpu->Y == 0xdeu) {
        advance[8].cycles = 2u;
        advance[count++] = (FixedSpanOpcode){0x8d02u, 1u, 2u, 0u};
    }
    advance[count++] = (FixedSpanOpcode){0x8d03u, 3u, 3u, 0u};
    advance[count++] = (FixedSpanOpcode){0x8d06u, 2u,
        (uint8_t)(cpu->Y == 0x1bfu ? 2u : 3u), 0u};
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x840000u;
    clock.timing = entry == 0x848cddu ? prepare
        : entry == 0x848ce7u ? store : advance;
    clock.count = entry == 0x848cddu ? 3u : entry == 0x848ce7u ? 4u : count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = entry == 0x848cddu
        ? Lufia2BattleSwirlHdmaPrepareStep(&memory, &state)
        : entry == 0x848ce7u ? Lufia2BattleSwirlHdmaStoreStep(&memory, &state)
        : Lufia2BattleSwirlHdmaAdvanceStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

void Lufia2SwirlHdmaDispatchHook(CpuState *cpu, uint32_t entry) {
    if (SwirlHdmaClockSupported(cpu, entry))
        Lufia2SwirlHdmaRowHook(cpu, entry);
    else
        Lufia2SwirlPartClockHook(cpu, entry);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_DISSOLVE_SETUP)
static const FixedSpanOpcode dissolve_mask_begin[] = {
    {0xe7c5u, 1u, 3u, 1u},
    {0xe7c6u, 2u, 2u, 0u},
    {0xe7c8u, 1u, 3u, 1u},
    {0xe7c9u, 1u, 4u, 1u},
    {0xe7cau, 3u, 3u, 0u},
    {0xe7cdu, 3u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_mask_tile[] = {
    {0xe7d0u, 2u, 4u, 2u},
    {0xe7d2u, 2u, 4u, 2u},
    {0xe7d4u, 2u, 2u, 0u},
    {0xe7d6u, 2u, 3u, 1u},
};

static const FixedSpanOpcode dissolve_mask_row[] = {
    {0xe7d8u, 3u, 4u, 1u},
    {0xe7dbu, 3u, 4u, 1u},
    {0xe7deu, 3u, 4u, 1u},
    {0xe7e1u, 3u, 4u, 1u},
    {0xe7e4u, 3u, 6u, 1u},
    {0xe7e7u, 3u, 6u, 1u},
    {0xe7eau, 1u, 2u, 0u},
    {0xe7ebu, 1u, 2u, 0u},
    {0xe7ecu, 1u, 2u, 0u},
    {0xe7edu, 1u, 2u, 0u},
    {0xe7eeu, 2u, 5u, 2u},
    {0xe7f0u, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_mask_advance[] = {
    {0xe7f2u, 2u, 3u, 0u},
    {0xe7f4u, 2u, 4u, 2u},
    {0xe7f6u, 1u, 2u, 0u},
    {0xe7f7u, 3u, 3u, 0u},
    {0xe7fau, 1u, 2u, 0u},
    {0xe7fbu, 2u, 4u, 2u},
    {0xe7fdu, 1u, 2u, 0u},
    {0xe7feu, 3u, 3u, 0u},
    {0xe801u, 1u, 2u, 0u},
    {0xe802u, 2u, 3u, 0u},
    {0xe804u, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_mask_row_end[] = {
    {0xe7d8u, 3u, 4u, 1u},
    {0xe7dbu, 3u, 4u, 1u},
    {0xe7deu, 3u, 4u, 1u},
    {0xe7e1u, 3u, 4u, 1u},
    {0xe7e4u, 3u, 6u, 1u},
    {0xe7e7u, 3u, 6u, 1u},
    {0xe7eau, 1u, 2u, 0u},
    {0xe7ebu, 1u, 2u, 0u},
    {0xe7ecu, 1u, 2u, 0u},
    {0xe7edu, 1u, 2u, 0u},
    {0xe7eeu, 2u, 5u, 2u},
    {0xe7f0u, 2u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_mask_advance_end[] = {
    {0xe7f2u, 2u, 3u, 0u},
    {0xe7f4u, 2u, 4u, 2u},
    {0xe7f6u, 1u, 2u, 0u},
    {0xe7f7u, 3u, 3u, 0u},
    {0xe7fau, 1u, 2u, 0u},
    {0xe7fbu, 2u, 4u, 2u},
    {0xe7fdu, 1u, 2u, 0u},
    {0xe7feu, 3u, 3u, 0u},
    {0xe801u, 1u, 2u, 0u},
    {0xe802u, 2u, 3u, 0u},
    {0xe804u, 2u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_counts_prefix[] = {
    {0xe8e8u, 2u, 3u, 0u},
    {0xe8eau, 2u, 4u, 2u},
    {0xe8ecu, 1u, 2u, 0u},
    {0xe8edu, 3u, 3u, 0u},
    {0xe8f0u, 2u, 4u, 2u},
    {0xe8f2u, 2u, 3u, 0u},
    {0xe8f4u, 2u, 3u, 1u},
    {0xe8f6u, 2u, 3u, 1u},
    {0xe8f8u, 2u, 4u, 2u},
    {0xe8fau, 2u, 4u, 2u},
    {0xe8fcu, 2u, 4u, 2u},
    {0xe8feu, 2u, 4u, 2u},
    {0xe900u, 2u, 2u, 0u},
    {0xe902u, 2u, 3u, 1u},
    {0xe904u, 1u, 2u, 0u},
    {0xe905u, 2u, 3u, 0u},
    {0xe907u, 2u, 6u, 4u},
    {0xe909u, 1u, 2u, 0u},
    {0xe90au, 2u, 3u, 0u},
    {0xe90cu, 1u, 4u, 2u},
    {0xe90du, 2u, 3u, 1u},
    {0xe90fu, 2u, 3u, 1u},
    {0xe911u, 1u, 2u, 0u},
    {0xe912u, 2u, 5u, 3u},
    {0xe914u, 1u, 2u, 0u},
    {0xe915u, 2u, 3u, 0u},
    {0xe917u, 1u, 2u, 0u},
    {0xe918u, 1u, 2u, 0u},
    {0xe919u, 4u, 6u, 2u},
    {0xe91du, 2u, 4u, 2u},
};


typedef struct DissolveMaskClock {
    FixedSpanClock span;
    const Lufia2CpuState *state;
    uint64_t reserved_until;
    unsigned budget;
    unsigned opcodes;
    unsigned last_write;
    uint8_t advance_low;
} DissolveMaskClock;

#define DISSOLVE_MASK_PLAN(clock, name) do { \
    (clock)->span.timing = dissolve_mask_##name; \
    (clock)->span.count = sizeof dissolve_mask_##name / sizeof dissolve_mask_##name[0]; \
} while (0)

static void FinishDissolveMaskPhase(DissolveMaskClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    assert(!clock->span.remaining && clock->span.index == clock->span.count);
    clock->opcodes += clock->span.count;
    clock->span.count = clock->span.index = clock->span.progress_mask = 0u;
}

static uint8_t DissolveMaskRead(void *context, uint32_t address) {
    DissolveMaskClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    const uint16_t pc = clock->span.timing[clock->span.index].pc;
    const bool indexed = pc == 0xe7d8u || pc == 0xe7dbu ||
        pc == 0xe7deu || pc == 0xe7e1u;
    const unsigned low = pc == 0xe7dbu ? 1u : pc == 0xe7deu ? 16u :
        pc == 0xe7e1u ? 17u : 0u;
    const unsigned remaining = clock->span.remaining;
    const uint8_t value = indexed && clock->state->x + low > 0xffu
        ? ReadDissolveCrossedPage(&clock->span, address)
        : FixedSpanRead(&clock->span, address);
    if (pc == 0xe7fbu) {
        if (remaining == 2u) clock->advance_low = value;
        else if ((uint16_t)(clock->advance_low | ((uint16_t)value << 8)) < 32u)
            DISSOLVE_MASK_PLAN(clock, advance_end);
    }
    return value;
}

static void DissolveMaskWrite(void *context, uint32_t address, uint8_t value) {
    DissolveMaskClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    const uint16_t pc = clock->span.timing[clock->span.index].pc;
    FixedSpanWrite(&clock->span, address, value);
    clock->last_write = clock->opcodes + clock->span.index +
        (clock->span.remaining != 0u);
    if (pc == 0xe7eeu && !value)
        DISSOLVE_MASK_PLAN(clock, row_end);
}

static uint64_t DissolveMaskPhaseRoom(uint32_t pc) {
    return pc == 0x85e8e8u ? 1024u : pc == 0x85e7c5u ? 192u : pc == 0x85e7d0u ? 160u :
        pc == 0x85e7d8u ? 400u : 288u;
}

static bool PrepareDissolveMaskClock(DissolveMaskClock *clock, CpuState *cpu,
    uint32_t entry, bool parent) {
    const bool counts = entry == 0x85e8e8u;
    const uint64_t required = DissolveMaskPhaseRoom(entry);
    if (cpu->PB != 0x85u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || (!parent && cpu->DB != 0x7eu) ||
        cpu->S < (parent ? 0x1f10u : counts ? 0x1f14u : 0x1f00u) ||
        (parent ? cpu->host_return_valid != 3u : counts ? cpu->host_return_valid != 2u :
            (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
             cpu->host_return_valid != 3u)) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffbu,
            false, 1363u, required) || g_snes->vPos >= 262u ||
        (parent && !Lufia2DecompFrameRangeQuiet(0x85e7c5u, 0x85e7d0u)) ||
        (counts && !Lufia2DecompFrameRangeQuiet(0x85e8e8u, 0x85e91fu)))
        return false;
    const unsigned budget = counts ? 0u : Lufia2DecompFrameOwnedSpanBudget(
        0x85e7d0u, 0x85e806u, Lufia2DissolveMaskHook);
    if (!counts && !budget)
        return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
        g_snes->hPos < 1024u ? 1024u : 1364u;
    uint64_t room = fence - g_snes->hPos - 1u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (room > deadline - cpu->master_cycles)
        room = deadline - cpu->master_cycles;
    if (room < required || room > UINT64_MAX - cpu->master_cycles)
        return false;
    *clock = (DissolveMaskClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x850000u;
    clock->budget = budget;
    clock->reserved_until = cpu->master_cycles + room;
    return true;
}

static uint8_t DissolveMaskBudget(void *context,
    const Lufia2CpuState *state, uint32_t pc) {
    DissolveMaskClock *clock = context;
    FinishDissolveMaskPhase(clock);
    const unsigned count = pc == 0x85e7c5u ? 6u :
        pc == 0x85e7d0u ? 4u : pc == 0x85e7d8u ? 12u : 11u;
    const uint64_t required = DissolveMaskPhaseRoom(pc);
    if (pc == 0x85e806u || clock->opcodes > clock->budget ||
        count > clock->budget - clock->opcodes ||
        clock->span.cpu->master_cycles > clock->reserved_until ||
        required > clock->reserved_until - clock->span.cpu->master_cycles)
        return 0u;
    clock->state = state;
    if (pc == 0x85e7c5u) DISSOLVE_MASK_PLAN(clock, begin);
    else if (pc == 0x85e7d0u) DISSOLVE_MASK_PLAN(clock, tile);
    else if (pc == 0x85e7d8u) DISSOLVE_MASK_PLAN(clock, row);
    else {
        DISSOLVE_MASK_PLAN(clock, advance);
    }
    return 1u;
}

static uint8_t DissolveMaskChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    (void)context; (void)site; (void)frame_size;
    state->program_bank = (uint8_t)(target >> 16);
    state->resume_pc = target;
    return 0u;
}

void Lufia2DissolveMaskHook(CpuState *cpu, uint32_t pc) {
    if (pc != 0x85e7d0u && pc != 0x85e7d8u && pc != 0x85e7f2u)
        return;
    DissolveMaskClock clock;
    if (!PrepareDissolveMaskClock(&clock, cpu, pc, false))
        return;
    const Lufia2Memory memory =
        {DissolveMaskRead, DissolveMaskWrite, &clock, NULL, NULL};
    Lufia2CpuState state = {0};
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleContinueDissolveMask(
        &memory, &state, pc, DissolveMaskBudget, &clock);
    FinishDissolveMaskPhase(&clock);
    if (!clock.opcodes)
        return;
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnCompleteSpan(clock.opcodes, clock.last_write);
    interp_bridge_pre_opcode_redirect(result.pc);
}

RecompReturn Lufia2DissolveSetup(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    DissolveMaskClock clock;
    if (!PrepareDissolveMaskClock(&clock, cpu, 0x85e7c5u, true))
        return Lufia2BridgeFallback(cpu, &frame, 0x85e7c5u);
    const Lufia2Memory memory =
        {DissolveMaskRead, DissolveMaskWrite, &clock, NULL, NULL};
    Lufia2CpuState state = {0};
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleRunDissolveEffectWithBudget(
        &memory, &state, DissolveMaskChild, &clock, DissolveMaskBudget, &clock);
    FinishDissolveMaskPhase(&clock);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return interp_tier_dispatch_tail(cpu, result.pc, result.pc,
        frame.entry_s, frame.hrv);
}

static uint8_t DissolveCountsBudget(void *context,
    const Lufia2CpuState *state, uint32_t pc) {
    DissolveMaskClock *clock = context;
    FinishDissolveMaskPhase(clock);
    if (pc != 0x85e8e8u)
        return 0u;
    clock->state = state;
    clock->span.timing = dissolve_counts_prefix;
    clock->span.count = sizeof dissolve_counts_prefix / sizeof dissolve_counts_prefix[0];
    return 1u;
}

RecompReturn Lufia2DissolveTransition(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    DissolveMaskClock clock;
    if (!cpu->ram || cpu->ram[0x19u] != 0u || cpu->ram[0x1au] != 0xa0u ||
        cpu->ram[0x1fu] != 0u || cpu->ram[0x20u] != 0xdfu ||
        !PrepareDissolveMaskClock(&clock, cpu, 0x85e8e8u, false))
        return Lufia2BridgeFallback(cpu, &frame, 0x85e8e8u);
    const Lufia2Memory memory =
        {DissolveMaskRead, DissolveMaskWrite, &clock, NULL, NULL};
    Lufia2CpuState state = {0};
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleRunDissolveTransitionWithBudget(&memory, &state,
            DissolveMaskChild, &clock, DissolveCountsBudget, &clock);
    FinishDissolveMaskPhase(&clock);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return interp_tier_dispatch_tail(cpu, result.pc, result.pc,
        frame.entry_s, frame.hrv);
}

#undef DISSOLVE_MASK_PLAN
#endif
#endif
