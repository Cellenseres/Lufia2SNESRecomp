#include "battle_action_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_ACTION_RECORD_COPY_SPANS) || \
    defined(LUFIA2_HAVE_NATIVE_ACTION_COPY_SPANS) || \
    defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_STEPS)
#include "action_clear_clock.h"
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "lufia2/battle.h"
#include "lufia2/battle_action_work_steps.h"
#endif

#if defined(LUFIA2_HAVE_NATIVE_ACTION_RECORD_COPY_SPANS)
enum { ACTION_RECORD_COPY_BYTES = 12u, ACTION_RECORD_COPY_OPCODES = 6u,
    ACTION_RECORD_COPY_MAX_OPCODES =
        ACTION_RECORD_COPY_OPCODES * LUFIA2_BATTLE_ACTION_RECORD_COPY_MAX_BYTES };
_Static_assert(ACTION_RECORD_COPY_MAX_OPCODES <= 32u, "Action record progress mask");

bool Lufia2BattleActionRecordCopyHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x85cdbbu || pc == 0x85cde5u) && hook == Lufia2BattleActionRecordCopyHook;
}

void Lufia2BattleActionRecordCopyHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2BattleActionRecordCopyHookOwned(entry, Lufia2BattleActionRecordCopyHook) ||
        cpu != &g_cpu || cpu->PB != 0x85u || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->Y >= ACTION_RECORD_COPY_BYTES ||
        !cpu->ram || cpu->S < 0x1f00u || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 13u, Lufia2BattleActionRecordCopyHookOwned))
        return;
    unsigned bytes = Lufia2DecompFrameSpanBudget(entry, entry + 13u,
        Lufia2BattleActionRecordCopyHook) / ACTION_RECORD_COPY_OPCODES;
    if (bytes > LUFIA2_BATTLE_ACTION_RECORD_COPY_MAX_BYTES)
        bytes = LUFIA2_BATTLE_ACTION_RECORD_COPY_MAX_BYTES;
    if (bytes > ACTION_RECORD_COPY_BYTES - cpu->Y)
        bytes = ACTION_RECORD_COPY_BYTES - cpu->Y;
    const unsigned pointer_offset = entry == 0x85cdbbu ? 0xb5u : 0xb8u;
    const uint32_t pointer = cpu->ram[pointer_offset] |
        ((uint32_t)cpu->ram[pointer_offset + 1u] << 8u) |
        ((uint32_t)cpu->ram[pointer_offset + 2u] << 16u);
    const uint32_t destination = pointer + cpu->Y;
    if (destination < 0x7e0000u || destination >= 0x800000u)
        return;
    if (bytes > 0x800000u - destination)
        bytes = 0x800000u - destination;
    const uint32_t pointer_address = 0x7e0000u | pointer_offset;
    // Recheck a changed pointer before it can select a device address.
    if (destination <= pointer_address + 2u && destination + bytes > pointer_address)
        bytes = bytes ? 1u : 0u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (!bytes || (deadline && deadline <= cpu->master_cycles))
        return;
    uint64_t room = 1363u;
    if (deadline && room > deadline - cpu->master_cycles)
        room = deadline - cpu->master_cycles;
    const unsigned iteration = 13u * cpu_region_speed(entry) + 58u;
    const unsigned timed_bytes = room > 40u ? (unsigned)((room - 40u) / iteration) : 0u;
    if (bytes > timed_bytes)
        bytes = timed_bytes;
    const unsigned reserve = bytes * iteration + 40u;
    if (!bytes || cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve,
            0x1fffu, false, true))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[ACTION_RECORD_COPY_MAX_OPCODES];
    for (unsigned index = 0u; index < bytes; ++index) {
        FixedSpanOpcode *step = timing + ACTION_RECORD_COPY_OPCODES * index;
        step[0] = (FixedSpanOpcode){(uint16_t)entry, 4u, 5u, 1u};
        step[1] = (FixedSpanOpcode){(uint16_t)(entry + 4u), 2u, 6u, 4u};
        step[2] = (FixedSpanOpcode){(uint16_t)(entry + 6u), 1u, 2u, 0u};
        step[3] = (FixedSpanOpcode){(uint16_t)(entry + 7u), 1u, 2u, 0u};
        step[4] = (FixedSpanOpcode){(uint16_t)(entry + 8u), 3u, 3u, 0u};
        step[5] = (FixedSpanOpcode){(uint16_t)(entry + 11u), 2u,
            cpu->Y + index + 1u == ACTION_RECORD_COPY_BYTES ? 2u : 3u, 0u};
    }
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 13u, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x850000u, .timing = timing,
        .count = ACTION_RECORD_COPY_OPCODES * bytes, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result =
        Lufia2BattleCopyActionRecordSpan(&memory, &state, entry, bytes);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        (result.pc == entry || result.pc == entry + 13u));
    assert(clock.index == clock.count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_ACTION_COPY_SPANS)
enum {
    ACTION_COPY_LAST_BYTE = 0x87u,
    ACTION_COPY_MAX_OPCODES = 4u * LUFIA2_BATTLE_ACTION_COPY_SPAN_MAX_BYTES
};
_Static_assert(ACTION_COPY_MAX_OPCODES <= 32u, "Action copy progress mask");

bool Lufia2BattleActionWorkCopyHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x85cd8fu || pc == 0x85cd9eu) && hook == Lufia2BattleActionWorkCopyHook;
}

void Lufia2BattleActionWorkCopyHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2BattleActionWorkCopyHookOwned(entry, Lufia2BattleActionWorkCopyHook) || cpu != &g_cpu ||
        cpu->PB != 0x85u || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->X > ACTION_COPY_LAST_BYTE || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 11u, Lufia2BattleActionWorkCopyHookOwned))
        return;
    const unsigned opcodes =
        Lufia2DecompFrameSpanBudget(entry, entry + 11u, Lufia2BattleActionWorkCopyHook);
    unsigned bytes = opcodes / 4u;
    if (bytes > LUFIA2_BATTLE_ACTION_COPY_SPAN_MAX_BYTES)
        bytes = LUFIA2_BATTLE_ACTION_COPY_SPAN_MAX_BYTES;
    if (bytes > cpu->X + 1u)
        bytes = cpu->X + 1u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (!bytes || deadline <= cpu->master_cycles)
        return;
    uint64_t room = deadline - cpu->master_cycles;
    if (room > 1363u)
        room = 1363u;
    const unsigned iteration = 11u * cpu_region_speed(entry) + 28u;
    const unsigned timed_bytes = room > 40u ? (unsigned)((room - 40u) / iteration) : 0u;
    if (bytes > timed_bytes)
        bytes = timed_bytes;
    const unsigned reserve = bytes * iteration + 40u;
    if (!bytes || cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, true))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[ACTION_COPY_MAX_OPCODES];
    const uint16_t pc = (uint16_t)entry;
    for (unsigned index = 0u; index < bytes; ++index) {
        timing[4u * index] = (FixedSpanOpcode){pc, 4u, 5u, 1u};
        timing[4u * index + 1u] = (FixedSpanOpcode){(uint16_t)(pc + 4u), 4u, 5u, 1u};
        timing[4u * index + 2u] = (FixedSpanOpcode){(uint16_t)(pc + 8u), 1u, 2u, 0u};
        timing[4u * index + 3u] =
            (FixedSpanOpcode){(uint16_t)(pc + 9u), 2u, cpu->X == index ? 2u : 3u, 0u};
    }
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 11u, &fetch);
    FixedSpanClock clock = {
        .cpu = cpu, .bank = 0x850000u, .timing = timing, .count = 4u * bytes,
        .opcode_span = prepared ? &fetch : NULL
    };
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleCopyActionWorkSpan(&memory, &state, entry, bytes);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_STEPS)
bool Lufia2DecompActionClearStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    /* The hook table shares the high and low LoROM aliases. */
    return (pc == 0x85ccd7u || pc == 0x85ccecu ||
        pc == 0x05ccd7u || pc == 0x05ccecu) && hook == Lufia2BattleActionClearHook;
}

void Lufia2BattleActionClearHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2DecompActionClearStepHookOwned(entry, Lufia2BattleActionClearHook) ||
        cpu->PB != 0x85u || cpu->m_flag || cpu->x_flag || cpu->_flag_D ||
        cpu->X > 0x82u || (cpu->X & 1u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        Lufia2DecompFrameSpanBudget(entry, entry + 8u, Lufia2BattleActionClearHook) < 4u)
        return;
    unsigned words = 1u;
#if defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_SPANS)
    words = Lufia2DecompFrameSpanBudget(entry, entry + 8u, Lufia2BattleActionClearHook) / 4u;
    if (words > LUFIA2_BATTLE_ACTION_CLEAR_MAX_WORDS)
        words = LUFIA2_BATTLE_ACTION_CLEAR_MAX_WORDS;
    if (words > cpu->X / 2u + 1u)
        words = cpu->X / 2u + 1u;
#endif
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline <= cpu->master_cycles)
        return;
    uint64_t room = deadline - cpu->master_cycles;
    if (room > 1363u)
        room = 1363u;
    const unsigned iteration = 8u * cpu_region_speed(entry) + 34u;
    const unsigned timed_words = room > 40u ? (unsigned)((room - 40u) / iteration) : 0u;
    if (words > timed_words)
        words = timed_words;
    const unsigned budget = words * iteration + 40u;
    if (!words)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles) ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, budget, 0x1fffu, true, true))
        return;
    const uint16_t pc = (uint16_t)entry;
#if defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_SPANS)
    FixedSpanOpcode timing[4u * LUFIA2_BATTLE_ACTION_CLEAR_MAX_WORDS];
    _Static_assert(4u * LUFIA2_BATTLE_ACTION_CLEAR_MAX_WORDS <= 32u,
        "Action clear progress mask");
#else
    FixedSpanOpcode timing[4u];
#endif
    for (unsigned index = 0u; index < words; ++index) {
        FixedSpanOpcode *step = timing + 4u * index;
        step[0] = (FixedSpanOpcode){pc, 4u, 6u, 2u};
        step[1] = (FixedSpanOpcode){(uint16_t)(pc + 4u), 1u, 2u, 0u};
        step[2] = (FixedSpanOpcode){(uint16_t)(pc + 5u), 1u, 2u, 0u};
        step[3] = (FixedSpanOpcode){(uint16_t)(pc + 6u), 2u,
            cpu->X == 2u * index ? 2u : 3u, 0u};
    }
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 8u, &fetch);
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x850000u;
    clock.timing = timing;
    clock.count = 4u * words;
    clock.opcode_span = prepared ? &fetch : NULL;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
#if defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_SPANS)
    const Lufia2ExecutionResult result =
        Lufia2BattleClearActionWordSpan(&memory, &state, entry, words);
#else
    const Lufia2ExecutionResult result = Lufia2BattleClearActionWordStep(&memory, &state, entry);
#endif
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
