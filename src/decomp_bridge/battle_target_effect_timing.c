#include "battle_target_effect_timing.h"

#include "lufia2/battle.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && \
    (defined(LUFIA2_BATTLE_LISTED_TARGET_SCRIPTS_API) || defined(LUFIA2_BATTLE_TARGET_RECORD_RESET_API))
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"

static bool TargetWindowReady(const CpuState *cpu, uint32_t entry, unsigned budget) {
    return !cpu->x_flag && cpu->host_return_valid == 2u && cpu->S >= 0x1f30u &&
        Lufia2DecompFrameReturnCpuReady() &&
        cpu->coprocessor_master_cycles == cpu->master_cycles &&
        cpu->master_cycles <= UINT64_MAX - budget &&
        Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu,
            false, LUFIA2_SCANLINE_CLOCKS - 1u, budget);
}

static bool TargetWindowAligned(const CpuState *cpu, unsigned budget) {
    return (g_snes->vPos >= 225u || g_snes->hdmaBeamOff) &&
        Lufia2ClocksUntilBlankEdge() > budget && Lufia2RuntimeRefreshAligned(cpu);
}

#if defined(LUFIA2_BATTLE_LISTED_TARGET_SCRIPTS_API)
static const FixedSpanOpcode target_scripts_display_other[] = {
    {0x9d75u, 2u, 2u, 0u},
    {0x9d77u, 1u, 3u, 1u},
    {0x9d78u, 1u, 4u, 1u},
    {0x9d79u, 1u, 4u, 2u},
    {0x9d7au, 2u, 3u, 0u},
    {0x9d7cu, 2u, 7u, 5u},
    {0x9d7eu, 2u, 7u, 4u},
    {0x9d80u, 2u, 7u, 4u},
    {0x9d82u, 2u, 3u, 0u},
    {0x9d84u, 3u, 4u, 1u},
    {0x9d87u, 1u, 3u, 0u},
    {0x9d88u, 3u, 4u, 1u},
    {0x9d8bu, 3u, 4u, 1u},
    {0x9d8eu, 3u, 4u, 1u},
    {0x9d91u, 1u, 2u, 0u},
    {0x9d92u, 3u, 5u, 1u},
    {0x9d95u, 2u, 2u, 0u},
    {0x9d97u, 2u, 2u, 0u},
    {0x9d99u, 2u, 3u, 0u},
    {0x9dc7u, 1u, 5u, 2u},
};

static const FixedSpanOpcode target_scripts_display_special[] = {
    {0x9d75u, 2u, 2u, 0u},
    {0x9d77u, 1u, 3u, 1u},
    {0x9d78u, 1u, 4u, 1u},
    {0x9d79u, 1u, 4u, 2u},
    {0x9d7au, 2u, 3u, 0u},
    {0x9d7cu, 2u, 7u, 5u},
    {0x9d7eu, 2u, 7u, 4u},
    {0x9d80u, 2u, 7u, 4u},
    {0x9d82u, 2u, 3u, 0u},
    {0x9d84u, 3u, 4u, 1u},
    {0x9d87u, 1u, 3u, 0u},
    {0x9d88u, 3u, 4u, 1u},
    {0x9d8bu, 3u, 4u, 1u},
    {0x9d8eu, 3u, 4u, 1u},
    {0x9d91u, 1u, 2u, 0u},
    {0x9d92u, 3u, 5u, 1u},
    {0x9d95u, 2u, 2u, 0u},
    {0x9d97u, 2u, 2u, 0u},
    {0x9d99u, 2u, 2u, 0u},
    {0x9d9bu, 3u, 4u, 1u},
    {0x9d9eu, 1u, 2u, 0u},
    {0x9d9fu, 3u, 4u, 1u},
    {0x9da2u, 3u, 4u, 1u},
    {0x9da5u, 3u, 4u, 1u},
    {0x9da8u, 1u, 2u, 0u},
    {0x9da9u, 2u, 2u, 0u},
    {0x9dabu, 3u, 4u, 1u},
    {0x9daeu, 3u, 4u, 1u},
    {0x9db1u, 3u, 4u, 1u},
    {0x9db4u, 1u, 2u, 0u},
    {0x9db5u, 3u, 4u, 1u},
    {0x9db8u, 3u, 4u, 1u},
    {0x9dbbu, 3u, 4u, 1u},
    {0x9dbeu, 1u, 2u, 0u},
    {0x9dbfu, 2u, 2u, 0u},
    {0x9dc1u, 3u, 4u, 1u},
    {0x9dc4u, 3u, 4u, 1u},
    {0x9dc7u, 1u, 5u, 2u},
};

static const FixedSpanOpcode target_scripts_display_enemy[] = {
    {0x9d75u, 2u, 2u, 0u},
    {0x9d77u, 1u, 3u, 1u},
    {0x9d78u, 1u, 4u, 1u},
    {0x9d79u, 1u, 4u, 2u},
    {0x9d7au, 2u, 3u, 0u},
    {0x9d7cu, 2u, 7u, 5u},
    {0x9d7eu, 2u, 7u, 4u},
    {0x9d80u, 2u, 7u, 4u},
    {0x9d82u, 2u, 3u, 0u},
    {0x9d84u, 3u, 4u, 1u},
    {0x9d87u, 1u, 3u, 0u},
    {0x9d88u, 3u, 4u, 1u},
    {0x9d8bu, 3u, 4u, 1u},
    {0x9d8eu, 3u, 4u, 1u},
    {0x9d91u, 1u, 2u, 0u},
    {0x9d92u, 3u, 5u, 1u},
    {0x9d95u, 2u, 3u, 0u},
    {0x9dc7u, 1u, 5u, 2u},
};

static const FixedSpanOpcode target_scripts_listed_empty[] = {
    {0x9fabu, 2u, 2u, 0u},
    {0x9fadu, 1u, 3u, 1u},
    {0x9faeu, 1u, 4u, 1u},
    {0x9fafu, 2u, 3u, 0u},
    {0x9fb1u, 2u, 7u, 5u},
    {0x9fb3u, 2u, 4u, 2u},
    {0x9fb5u, 2u, 7u, 4u},
    {0x9fb7u, 2u, 7u, 4u},
    {0x9fb9u, 3u, 5u, 2u},
    {0x9fbcu, 3u, 3u, 0u},
    {0x9fbfu, 2u, 3u, 0u},
    {0xa037u, 2u, 3u, 0u},
};

static const FixedSpanOpcode target_scripts_listed_start[] = {
    {0x9fabu, 2u, 2u, 0u},
    {0x9fadu, 1u, 3u, 1u},
    {0x9faeu, 1u, 4u, 1u},
    {0x9fafu, 2u, 3u, 0u},
    {0x9fb1u, 2u, 7u, 5u},
    {0x9fb3u, 2u, 4u, 2u},
    {0x9fb5u, 2u, 7u, 4u},
    {0x9fb7u, 2u, 7u, 4u},
    {0x9fb9u, 3u, 5u, 2u},
    {0x9fbcu, 3u, 3u, 0u},
    {0x9fbfu, 2u, 2u, 0u},
    {0x9fc1u, 2u, 4u, 2u},
    {0x9fc3u, 3u, 6u, 2u},
    {0x9fc6u, 2u, 4u, 2u},
    {0x9fc8u, 3u, 6u, 2u},
    {0x9fcbu, 2u, 4u, 2u},
    {0x9fcdu, 3u, 6u, 2u},
    {0x9fd0u, 2u, 4u, 2u},
    {0x9fd2u, 3u, 6u, 2u},
    {0x9fd5u, 2u, 4u, 2u},
    {0x9fd7u, 1u, 4u, 2u},
    {0x9fd8u, 3u, 3u, 0u},
    {0x9fdbu, 2u, 3u, 0u},
    {0x9fddu, 3u, 6u, 2u},
};

static const FixedSpanOpcode target_scripts_listed_last[] = {
    {0x9fe0u, 2u, 3u, 0u},
    {0x9fe2u, 2u, 4u, 2u},
    {0x9fe4u, 3u, 7u, 2u},
    {0x9fe7u, 2u, 4u, 2u},
    {0x9fe9u, 3u, 7u, 2u},
    {0x9fecu, 2u, 4u, 2u},
    {0x9feeu, 3u, 7u, 2u},
    {0x9ff1u, 2u, 4u, 2u},
    {0x9ff3u, 3u, 7u, 2u},
    {0x9ff6u, 2u, 4u, 2u},
    {0x9ff8u, 3u, 7u, 2u},
    {0x9ffbu, 3u, 6u, 2u},
    {0x9ffeu, 3u, 3u, 0u},
    {0xa001u, 3u, 7u, 2u},
    {0xa004u, 3u, 6u, 2u},
    {0xa007u, 3u, 3u, 0u},
    {0xa00au, 3u, 7u, 2u},
    {0xa00du, 3u, 7u, 2u},
    {0xa010u, 3u, 7u, 2u},
    {0xa013u, 3u, 6u, 2u},
    {0xa016u, 3u, 7u, 2u},
    {0xa019u, 3u, 3u, 0u},
    {0xa01cu, 3u, 7u, 2u},
    {0xa01fu, 3u, 7u, 2u},
    {0xa022u, 3u, 6u, 2u},
    {0xa025u, 1u, 2u, 0u},
    {0xa026u, 3u, 7u, 2u},
    {0xa029u, 1u, 2u, 0u},
    {0xa02au, 1u, 2u, 0u},
    {0xa02bu, 3u, 3u, 0u},
    {0xa02eu, 1u, 2u, 0u},
    {0xa02fu, 3u, 8u, 4u},
    {0xa032u, 2u, 7u, 4u},
    {0xa034u, 2u, 2u, 0u},
    {0xa036u, 1u, 5u, 2u},
    {0xa037u, 2u, 3u, 0u},
};

static const FixedSpanOpcode target_scripts_listed_more[] = {
    {0x9fe0u, 2u, 3u, 0u},
    {0x9fe2u, 2u, 4u, 2u},
    {0x9fe4u, 3u, 7u, 2u},
    {0x9fe7u, 2u, 4u, 2u},
    {0x9fe9u, 3u, 7u, 2u},
    {0x9fecu, 2u, 4u, 2u},
    {0x9feeu, 3u, 7u, 2u},
    {0x9ff1u, 2u, 4u, 2u},
    {0x9ff3u, 3u, 7u, 2u},
    {0x9ff6u, 2u, 4u, 2u},
    {0x9ff8u, 3u, 7u, 2u},
    {0x9ffbu, 3u, 6u, 2u},
    {0x9ffeu, 3u, 3u, 0u},
    {0xa001u, 3u, 7u, 2u},
    {0xa004u, 3u, 6u, 2u},
    {0xa007u, 3u, 3u, 0u},
    {0xa00au, 3u, 7u, 2u},
    {0xa00du, 3u, 7u, 2u},
    {0xa010u, 3u, 7u, 2u},
    {0xa013u, 3u, 6u, 2u},
    {0xa016u, 3u, 7u, 2u},
    {0xa019u, 3u, 3u, 0u},
    {0xa01cu, 3u, 7u, 2u},
    {0xa01fu, 3u, 7u, 2u},
    {0xa022u, 3u, 6u, 2u},
    {0xa025u, 1u, 2u, 0u},
    {0xa026u, 3u, 7u, 2u},
    {0xa029u, 1u, 2u, 0u},
    {0xa02au, 1u, 2u, 0u},
    {0xa02bu, 3u, 3u, 0u},
    {0xa02eu, 1u, 2u, 0u},
    {0xa02fu, 3u, 8u, 4u},
    {0xa032u, 2u, 7u, 4u},
    {0xa034u, 2u, 3u, 0u},
    {0x9fdbu, 2u, 3u, 0u},
    {0x9fddu, 3u, 6u, 2u},
};

static const FixedSpanOpcode target_scripts_slot_first[] = {
    {0x8fabu, 3u, 3u, 0u},
    {0x8faeu, 3u, 5u, 1u},
};

static const FixedSpanOpcode target_scripts_slot_next[] = {
    {0x8fb1u, 2u, 2u, 0u},
    {0x8fb3u, 2u, 3u, 0u},
    {0x8fb5u, 1u, 2u, 0u},
    {0x8fb6u, 1u, 2u, 0u},
    {0x8fb7u, 3u, 3u, 0u},
    {0x8fbau, 1u, 2u, 0u},
    {0x8fbbu, 2u, 3u, 0u},
    {0x8fbdu, 3u, 3u, 0u},
    {0x8fc0u, 2u, 3u, 0u},
    {0x8faeu, 3u, 5u, 1u},
};

static const FixedSpanOpcode target_scripts_slot_found[] = {
    {0x8fb1u, 2u, 3u, 0u},
    {0x8fc4u, 1u, 6u, 2u},
};

static const FixedSpanOpcode target_scripts_slot_exhausted[] = {
    {0x8fb1u, 2u, 2u, 0u},
    {0x8fb3u, 2u, 3u, 0u},
    {0x8fb5u, 1u, 2u, 0u},
    {0x8fb6u, 1u, 2u, 0u},
    {0x8fb7u, 3u, 3u, 0u},
    {0x8fbau, 1u, 2u, 0u},
    {0x8fbbu, 2u, 3u, 0u},
    {0x8fbdu, 3u, 3u, 0u},
    {0x8fc0u, 2u, 2u, 0u},
};

typedef struct TargetScriptsClock {
    FixedSpanClock span;
    ActorBridgeFrame frame;
    RecompReturn unwound;
    unsigned searched;
    bool finding_slot;
} TargetScriptsClock;

static bool TargetScriptsWindow(const CpuState *cpu, uint32_t entry) {
    const bool listed = entry != 0x819d75u;
    const unsigned budget = listed ? 16384u : 2048u;
    if (!cpu->ram || cpu->D || cpu->_flag_D || !cpu->m_flag ||
        !TargetWindowReady(cpu, entry, budget))
        return false;
    if (listed ?
        !Lufia2DecompFrameRangeQuiet(0x819fabu, 0x81a03au) ||
        !Lufia2DecompFrameRangeQuiet(0x818fabu, 0x818fc5u) :
        !Lufia2DecompFrameRangeQuiet(0x819d75u, 0x819dc9u))
        return false;
    return TargetWindowAligned(cpu, budget);
}

static void TargetScriptsPlan(TargetScriptsClock *clock,
    const FixedSpanOpcode *timing, unsigned count) {
    assert(!clock->span.remaining);
    clock->span.timing = timing;
    clock->span.count = count;
    clock->span.index = 0u;
}

#define TARGET_SCRIPTS_PLAN(clock, name) \
    TargetScriptsPlan(clock, name, sizeof name / sizeof name[0])

static uint8_t TargetScriptsRead(void *context, uint32_t address) {
    TargetScriptsClock *clock = context;
    const uint8_t value = FixedSpanRead(&clock->span, address);
    if (clock->finding_slot && clock->span.index == clock->span.count &&
        (clock->span.timing == target_scripts_slot_first ||
         clock->span.timing == target_scripts_slot_next)) {
        if (!value)
            TARGET_SCRIPTS_PLAN(clock, target_scripts_slot_found);
        else if (++clock->searched < 30u)
            TARGET_SCRIPTS_PLAN(clock, target_scripts_slot_next);
        else
            TARGET_SCRIPTS_PLAN(clock, target_scripts_slot_exhausted);
    }
    return value;
}

static void TargetScriptsWrite(void *context, uint32_t address, uint8_t value) {
    TargetScriptsClock *clock = context;
    FixedSpanWrite(&clock->span, address, value);
}

static uint8_t TargetScriptsHandoff(TargetScriptsClock *clock,
    Lufia2CpuState *state, uint32_t pc) {
    Lufia2BridgeStoreCpuState(clock->span.cpu, state);
    clock->unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->span.cpu, pc, pc, clock->frame.entry_s, clock->frame.hrv) + 1);
    return 0u;
}

static uint8_t TargetScriptsFindSlot(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    TargetScriptsClock *clock = context;
    assert(target == 0x818fabu && site == 0x819fddu && frame_size == 2u);
    (void)target; (void)site; (void)frame_size;
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->span.index == clock->span.count);
    clock->finding_slot = true;
    clock->searched = 0u;
    TARGET_SCRIPTS_PLAN(clock, target_scripts_slot_first);
    const Lufia2Memory memory = {TargetScriptsRead, TargetScriptsWrite, clock, NULL, NULL};
    const Lufia2ExecutionResult result = Lufia2BattleEffectFindScriptSlot(&memory, state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED) {
        BeginFixedSpanOpcode(&clock->span);
        return TargetScriptsHandoff(clock, state, result.pc);
    }
    assert(result.pc == 0x818fc4u);
    const uint16_t low = TargetScriptsRead(clock, ++state->stack);
    const uint16_t high = TargetScriptsRead(clock, ++state->stack);
    assert((high << 8 | low) == 0x9fdfu);
    (void)low; (void)high;
    BeginFixedSpanOpcode(&clock->span);
    clock->finding_slot = false;
    if (!TargetScriptsWindow(clock->span.cpu, 0x819fe0u))
        return TargetScriptsHandoff(clock, state, 0x819fe0u);
    const uint16_t remaining = (uint16_t)(clock->span.cpu->ram[2] |
        (uint16_t)clock->span.cpu->ram[3] << 8);
    if (remaining == 1u)
        TARGET_SCRIPTS_PLAN(clock, target_scripts_listed_last);
    else
        TARGET_SCRIPTS_PLAN(clock, target_scripts_listed_more);
    return 1u;
}

RecompReturn Lufia2TimedTargetScripts(CpuState *cpu, bool listed) {
    const uint32_t entry = listed ? 0x819fabu : 0x819d75u;
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (!TargetScriptsWindow(cpu, entry) || cpu->Y < 0x3000u ||
        (cpu->Y & 0xffu) > (listed ? 0xe6u : 0xdau) ||
        (listed && cpu->ram[0x4f0au] > 8u))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    TargetScriptsClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x810000u;
    clock.frame = frame;
    if (listed) {
        if (cpu->ram[0x4f0au])
            TARGET_SCRIPTS_PLAN(&clock, target_scripts_listed_start);
        else
            TARGET_SCRIPTS_PLAN(&clock, target_scripts_listed_empty);
    } else {
        const uint8_t target = cpu->ram[cpu->Y + 0x25u];
        if (target & 0x80u)
            TARGET_SCRIPTS_PLAN(&clock, target_scripts_display_enemy);
        else if (target == 4u)
            TARGET_SCRIPTS_PLAN(&clock, target_scripts_display_special);
        else
            TARGET_SCRIPTS_PLAN(&clock, target_scripts_display_other);
    }
    const Lufia2Memory memory = {TargetScriptsRead, TargetScriptsWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = listed ?
        Lufia2BattleEffectSpawnListedTargetScripts(&memory, &state, TargetScriptsFindSlot, &clock) :
        Lufia2BattleEffectSetSpecialTargetDisplayOffsets(&memory, &state);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.unwound - 1);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

#undef TARGET_SCRIPTS_PLAN
#endif

#if defined(LUFIA2_BATTLE_TARGET_RECORD_RESET_API)
static const FixedSpanOpcode target_record_clear_start[] = {
    {0xc586u, 1u, 3u, 1u},
    {0xc587u, 1u, 4u, 2u},
    {0xc588u, 1u, 3u, 1u},
    {0xc589u, 2u, 2u, 0u},
    {0xc58bu, 1u, 3u, 1u},
    {0xc58cu, 1u, 4u, 1u},
    {0xc58du, 3u, 3u, 0u},
    {0xc590u, 3u, 5u, 2u},
    {0xc593u, 2u, 2u, 0u},
    {0xc595u, 3u, 4u, 1u},
    {0xc598u, 3u, 3u, 0u},
    {0xc59bu, 3u, 4u, 1u},
};

static const FixedSpanOpcode target_record_clear_repeat[] = {
    {0xc59eu, 1u, 2u, 0u},
    {0xc59fu, 2u, 3u, 0u},
    {0xc59bu, 3u, 4u, 1u},
};

static const FixedSpanOpcode target_record_clear_finish[] = {
    {0xc59eu, 1u, 2u, 0u},
    {0xc59fu, 2u, 2u, 0u},
    {0xc5a1u, 2u, 2u, 0u},
    {0xc5a3u, 1u, 3u, 1u},
    {0xc5a4u, 1u, 4u, 1u},
    {0xc5a5u, 2u, 2u, 0u},
    {0xc5a7u, 3u, 4u, 1u},
    {0xc5aau, 3u, 4u, 1u},
    {0xc5adu, 3u, 4u, 1u},
    {0xc5b0u, 3u, 4u, 1u},
    {0xc5b3u, 3u, 4u, 1u},
    {0xc5b6u, 3u, 4u, 1u},
    {0xc5b9u, 3u, 4u, 1u},
    {0xc5bcu, 3u, 4u, 1u},
    {0xc5bfu, 3u, 4u, 1u},
    {0xc5c2u, 3u, 4u, 1u},
    {0xc5c5u, 3u, 4u, 1u},
    {0xc5c8u, 3u, 4u, 1u},
    {0xc5cbu, 1u, 4u, 1u},
    {0xc5ccu, 1u, 5u, 2u},
    {0xc5cdu, 1u, 4u, 1u},
};

typedef struct TargetRecordClearClock {
    FixedSpanClock span;
    unsigned remaining;
} TargetRecordClearClock;

static bool TargetRecordClearWindow(const CpuState *cpu) {
    const unsigned budget = 16384u;
    if (!TargetWindowReady(cpu, 0x81c586u, budget) ||
        !Lufia2DecompFrameRangeQuiet(0x81c586u, 0x81c5cfu))
        return false;
    return TargetWindowAligned(cpu, budget);
}

static uint8_t TargetRecordClearRead(void *context, uint32_t address) {
    return FixedSpanRead(&((TargetRecordClearClock *)context)->span, address);
}

static void TargetRecordClearWrite(void *context, uint32_t address, uint8_t value) {
    TargetRecordClearClock *clock = context;
    FixedSpanWrite(&clock->span, address, value);
    if (clock->remaining && clock->span.index == clock->span.count) {
        if (--clock->remaining) {
            clock->span.timing = target_record_clear_repeat;
            clock->span.count = sizeof target_record_clear_repeat /
                sizeof target_record_clear_repeat[0];
        } else {
            clock->span.timing = target_record_clear_finish;
            clock->span.count = sizeof target_record_clear_finish /
                sizeof target_record_clear_finish[0];
        }
        clock->span.index = 0u;
    }
}

RecompReturn Lufia2TimedClearTargetRecords(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (!TargetRecordClearWindow(cpu))
        return Lufia2BridgeFallback(cpu, &frame, 0x81c586u);
    TargetRecordClearClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x810000u;
    clock.span.timing = target_record_clear_start;
    clock.span.count = sizeof target_record_clear_start / sizeof target_record_clear_start[0];
    clock.remaining = 132u;
    const Lufia2Memory memory = {TargetRecordClearRead, TargetRecordClearWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleClearTargetRecords(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81c5ceu);
    assert(!clock.remaining && !clock.span.remaining && clock.span.index == clock.span.count);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
#endif
