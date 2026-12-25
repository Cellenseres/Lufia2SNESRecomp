#include "battle_action_hooks.h"
#include "rom_code_guard.h"

#if defined(LUFIA2_HAVE_NATIVE_ACTION_RECORD_COPY_SPANS) || \
    defined(LUFIA2_HAVE_NATIVE_ACTION_COPY_SPANS) || \
    defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_STEPS) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_ACTION_PARAMETER_STEPS) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS_ROLL_STEPS)
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#endif

#if defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_STEPS)
#include "action_clear_clock.h"
#include "lufia2/battle.h"
#endif

#if defined(LUFIA2_HAVE_NATIVE_ACTION_RECORD_COPY_SPANS) || \
    defined(LUFIA2_HAVE_NATIVE_ACTION_COPY_SPANS) || \
    defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_SPANS)
#include "lufia2/battle_action_work_steps.h"
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ACTION_PARAMETER_STEPS) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS_ROLL_STEPS)
#include <string.h>
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ACTION_PARAMETER_STEPS)
#include "snes/snes.h"

extern Snes *g_snes;
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ACTION_PARAMETER_STEPS) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS_ROLL_STEPS)
static bool BattleActionAddressIsRam(uint32_t address) {
    const unsigned bank = address >> 16;
    return bank == 0x7eu || bank == 0x7fu ||
        ((bank & 0x7fu) < 0x40u && (address & 0xffffu) < 0x2000u);
}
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

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ACTION_PARAMETER_STEPS)
#include "lufia2/battle_action_parameter_steps.h"

bool Lufia2BattleActionParameterHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleActionParameterHook &&
        (pc == 0x85d33du || pc == 0x85d3edu || pc == 0x85d3fdu || pc == 0x85d400u ||
         pc == 0x85d432u || pc == 0x85d63au);
}

_Static_assert(LUFIA2_BATTLE_ACTION_PARAMETER_MAX_OPCODES <= 32u, "Action parameter progress mask");

static const FixedSpanOpcode action_attribute_advance[] = {
    {0xd3edu, 1u, 2u, 0u},
    {0xd3eeu, 1u, 2u, 0u},
    {0xd3efu, 1u, 2u, 0u},
    {0xd3f0u, 1u, 2u, 0u},
    {0xd3f1u, 1u, 2u, 0u},
    {0xd3f2u, 1u, 2u, 0u},
    {0xd3f3u, 1u, 2u, 0u},
    {0xd3f4u, 1u, 2u, 0u},
    {0xd3f5u, 3u, 3u, 0u},
    {0xd3f8u, 2u, 2u, 0u},
    {0xd3fau, 3u, 3u, 0u},

};

static const FixedSpanOpcode action_attribute_last[] = {
    {0xd3edu, 1u, 2u, 0u},
    {0xd3eeu, 1u, 2u, 0u},
    {0xd3efu, 1u, 2u, 0u},
    {0xd3f0u, 1u, 2u, 0u},
    {0xd3f1u, 1u, 2u, 0u},
    {0xd3f2u, 1u, 2u, 0u},
    {0xd3f3u, 1u, 2u, 0u},
    {0xd3f4u, 1u, 2u, 0u},
    {0xd3f5u, 3u, 3u, 0u},
    {0xd3f8u, 2u, 3u, 0u},
};

static const FixedSpanOpcode action_status_restore[] = {
    {0xd3fdu, 1u, 5u, 2u},
    {0xd3feu, 2u, 3u, 0u},
    {0xd400u, 2u, 2u, 0u},
    {0xd402u, 2u, 3u, 1u},
    {0xd404u, 3u, 3u, 0u},
    {0xd407u, 2u, 2u, 0u},
};

static const FixedSpanOpcode action_status_remove[] = {
    {0xd400u, 2u, 2u, 0u},
    {0xd402u, 2u, 3u, 1u},
    {0xd404u, 3u, 3u, 0u},
    {0xd407u, 2u, 2u, 0u},
};

static const FixedSpanOpcode action_status_add[] = {
    {0xd432u, 2u, 2u, 0u},
    {0xd434u, 2u, 3u, 1u},
    {0xd436u, 3u, 3u, 0u},
    {0xd439u, 2u, 2u, 0u},
};

static const FixedSpanOpcode action_attribute_apply[] = {
    {0xd63au, 2u, 7u, 5u},
    {0xd63cu, 1u, 2u, 0u},
    {0xd63du, 3u, 6u, 2u},
    {0xd640u, 3u, 7u, 2u},
    {0xd643u, 1u, 2u, 0u},
    {0xd644u, 1u, 2u, 0u},
    {0xd645u, 1u, 2u, 0u},
    {0xd646u, 1u, 2u, 0u},
    {0xd647u, 1u, 2u, 0u},
    {0xd648u, 1u, 2u, 0u},
    {0xd649u, 1u, 2u, 0u},
    {0xd64au, 1u, 2u, 0u},
    {0xd64bu, 3u, 3u, 0u},
    {0xd64eu, 2u, 3u, 0u},
};

static void ProbeActionAttribute(CpuState *cpu) {
    const uint32_t entry = 0x85d33du;
    const uint32_t fence = 0x85d344u;
    const unsigned rom_offset = 0x2d33du;
    const uint8_t expected[] = {0xb7u, 0xb8u, 0xd0u, 0x03u, 0x4cu, 0xedu, 0xd3u};
    const Cart *cart = g_snes->cart;
    if (cart->romSize < rom_offset + sizeof expected ||
        Lufia2CodeDiffers(cart, rom_offset, expected, sizeof expected) != 0 ||
        !Lufia2DecompFrameRangeAllows(entry, fence, Lufia2BattleActionParameterHookOwned) ||
        Lufia2DecompFrameOwnedSpanBudget(entry, fence, Lufia2BattleActionParameterHook) < 3u)
        return;

    const uint32_t pointer = cpu->ram[0xb8u] | (uint32_t)cpu->ram[0xb9u] << 8 |
        (uint32_t)cpu->ram[0xbau] << 16;
    const uint32_t low = (pointer + cpu->Y) & 0xffffffu;
    const uint32_t high = (low + 1u) & 0xffffffu;
    if (!BattleActionAddressIsRam(low) || !BattleActionAddressIsRam(high))
        return;

    FixedSpanOpcode timing[] = {
        {0xd33du, 2u, 7u, 5u}, {0xd33fu, 2u, 2u, 0u}, {0xd341u, 3u, 3u, 0u}
    };
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x850000u, .timing = timing, .count = 3u};
    for (uint32_t address = 0xb8u; address <= 0xbau; ++address)
        (void)FixedSpanRead(&clock, address);
    uint16_t value = FixedSpanRead(&clock, low);
    value |= (uint16_t)FixedSpanRead(&clock, high) << 8;

    if (value) {
        timing[1].cycles = 3u;
        clock.count = 2u;
    }
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    cpu->A = value;
    cpu->_flag_N = (value & 0x8000u) != 0u;
    cpu->_flag_Z = value == 0u;
    cpu_mirrors_to_p(cpu);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(value ? 0x85d344u : 0x85d3edu);
}

void Lufia2BattleActionParameterHook(CpuState *cpu, uint32_t entry) {
    const bool wide = entry == 0x85d33du || entry == 0x85d3edu || entry == 0x85d3fdu || entry == 0x85d63au;
    const unsigned limit = entry == 0x85d3fdu ? 0x1ffdu : 0x1fffu;
    const unsigned reserve = 512u;
    if (!Lufia2BattleActionParameterHookOwned(entry, Lufia2BattleActionParameterHook) ||
        cpu != &g_cpu || !cpu->ram || cpu->PB != 0x85u || cpu->D || cpu->_flag_D ||
        cpu->x_flag || cpu->m_flag != !wide ||
        !(cpu->DB < 0x40u || (cpu->DB >= 0x7eu && cpu->DB < 0xc0u)) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve)
        return;
    if (entry == 0x85d3edu &&
        (cpu->Y < 0x30u || cpu->Y > 0x54u || (cpu->Y - 0x30u) % 6u))
        return;
    if (entry == 0x85d63au) {
        if (cpu->Y < 0x2cu || cpu->Y > 0x50u || (cpu->Y - 0x2cu) % 6u || cpu->X < 0x200u)
            return;
        const uint32_t pointer = cpu->ram[0xb8u] | (uint32_t)cpu->ram[0xb9u] << 8 |
            (uint32_t)cpu->ram[0xbau] << 16;
        const uint32_t field = (pointer + cpu->Y) & 0xffffffu;
        const uint32_t actor = (((uint32_t)cpu->DB << 16) + cpu->X + 0x37u) & 0xffffffu;
        if (!BattleActionAddressIsRam(field) ||
            !BattleActionAddressIsRam((field + 1u) & 0xffffffu) ||
            !BattleActionAddressIsRam(actor) ||
            !BattleActionAddressIsRam((actor + 1u) & 0xffffffu))
            return;
    }
    // These CPU/WRAM spans cannot enable HDMA while its beam processing is off.
    if (!Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, limit, true, true))
        return;
    if (entry == 0x85d33du) {
        ProbeActionAttribute(cpu);
        return;
    }
    const FixedSpanOpcode *timing;
    unsigned count;
    uint32_t next, fence;
#define ACTION_PLAN(rows, target, end) do { \
    timing = rows; count = sizeof rows / sizeof rows[0]; next = target; fence = end; \
} while (0)
    if (entry == 0x85d3edu) {
        if (cpu->Y == 0x54u) {
            ACTION_PLAN(action_attribute_last, 0x85d3fdu, 0x85d3fdu);
        } else {
            ACTION_PLAN(action_attribute_advance, 0x85d33du, 0x85d3fdu);
        }
    } else if (entry == 0x85d3fdu) {
        ACTION_PLAN(action_status_restore, 0x85d409u, 0x85d409u);
    } else if (entry == 0x85d400u) {
        ACTION_PLAN(action_status_remove, 0x85d409u, 0x85d409u);
    } else if (entry == 0x85d432u) {
        ACTION_PLAN(action_status_add, 0x85d43bu, 0x85d43bu);
    } else {
        ACTION_PLAN(action_attribute_apply,
            cpu->Y == 0x50u ? 0x85d650u : 0x85d63au, 0x85d650u);
    }
#undef ACTION_PLAN
    if (!Lufia2DecompFrameRangeAllows(entry, fence, Lufia2BattleActionParameterHookOwned) ||
        Lufia2DecompFrameOwnedSpanBudget(entry, fence, Lufia2BattleActionParameterHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return;
    FixedSpanOpcode plan[LUFIA2_BATTLE_ACTION_PARAMETER_MAX_OPCODES];
    memcpy(plan, timing, count * sizeof plan[0]);
    if (entry == 0x85d63au && cpu->Y == 0x50u)
        plan[count - 1u].cycles = 2u;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned fetched = fence - entry < 32u ? fence - entry : 32u;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, fetched, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x850000u, .timing = plan,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattleActionParameterStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS_ROLL_STEPS)
#include "lufia2/battle_status_roll_steps.h"

bool Lufia2BattleStatusRollHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x85d40du || pc == 0x85d43fu) && hook == Lufia2BattleStatusRollHook;
}

_Static_assert(LUFIA2_BATTLE_STATUS_ROLL_MAX_OPCODES <= 32u,
               "Status roll progress mask");

static const FixedSpanOpcode status_roll_chance[] = {
    {0xd40du, 1u, 2u, 0u}, {0xd40eu, 2u, 6u, 4u}, {0xd410u, 1u, 2u, 0u},
    {0xd411u, 1u, 2u, 0u}, {0xd412u, 1u, 2u, 0u}, {0xd413u, 1u, 2u, 0u},
    {0xd414u, 2u, 5u, 2u}, {0xd416u, 2u, 3u, 0u},
};
static const FixedSpanOpcode status_roll_remove[] = {
    {0xd418u, 2u, 3u, 1u}, {0xd41au, 2u, 2u, 0u}, {0xd41cu, 3u, 5u, 1u},
    {0xd41fu, 3u, 4u, 1u}, {0xd422u, 3u, 5u, 1u}, {0xd425u, 3u, 6u, 1u},
};
static const FixedSpanOpcode status_roll_add[] = {
    {0xd44au, 2u, 3u, 1u}, {0xd44cu, 3u, 5u, 1u}, {0xd44fu, 2u, 2u, 0u},
    {0xd451u, 3u, 4u, 1u}, {0xd454u, 3u, 5u, 1u}, {0xd457u, 3u, 6u, 1u},
};

void Lufia2BattleStatusRollHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2BattleStatusRollHookOwned(entry, Lufia2BattleStatusRollHook) ||
        cpu != &g_cpu || cpu->PB != 0x85u || cpu->D || cpu->_flag_D ||
        cpu->m_flag != 1u || cpu->x_flag || !cpu->ram ||
        !(cpu->DB < 0x40u || (cpu->DB >= 0x7eu && cpu->DB < 0xc0u)) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    const uint32_t pointer = cpu->ram[0xb8u] | (uint32_t)cpu->ram[0xb9u] << 8 |
                             (uint32_t)cpu->ram[0xbau] << 16;
    if (!BattleActionAddressIsRam((pointer + cpu->Y) & 0xffffffu))
        return;
    const bool adding = entry == 0x85d43fu;
    const bool finished = (cpu->ram[0x54u] & 0x80u) != 0u;
    if (finished && (cpu->X < 0x200u ||
                     !BattleActionAddressIsRam(
                         (((uint32_t)cpu->DB << 16) + cpu->X + 0xfu) & 0xffffffu) ||
                     !BattleActionAddressIsRam(((uint32_t)cpu->DB << 16) |
                                             (adding ? 0xa35u : 0xa36u))))
        return;
    const uint32_t fence = adding ? (finished ? 0x85d45au : 0x85d44au)
                                  : (finished ? 0x85d428u : 0x85d418u);
    bool next_limit = false;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ACTION_PARAMETER_STEPS)
    const uint32_t loop_head = adding ? 0x85d439u : 0x85d407u;
    next_limit = !finished && Lufia2DecompFrameRangeQuiet(loop_head, loop_head + 2u) &&
        Lufia2DecompFrameSpanBudget(entry, fence, Lufia2BattleStatusRollHook) >= 9u;
#endif
    const unsigned count = finished ? 14u : next_limit ? 9u : 8u;
    const unsigned reserve = finished ? 448u : 256u;
    // Every data access is WRAM; this span cannot enable HDMA.
    if (cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ffdu,
                                                     false, true) ||
        !Lufia2DecompFrameRangeAllows(entry, fence, Lufia2BattleStatusRollHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, fence, Lufia2BattleStatusRollHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[LUFIA2_BATTLE_STATUS_ROLL_MAX_OPCODES];
    memcpy(timing, status_roll_chance, sizeof status_roll_chance);
    if (adding)
        for (unsigned i = 0u; i < 8u; ++i)
            timing[i].pc += 0x32u;
    if (next_limit)
        timing[8] = (FixedSpanOpcode){adding ? 0xd439u : 0xd407u, 2u, 2u, 0u};
    if (finished) {
        timing[7].cycles = 2u;
        memcpy(timing + 8u, adding ? status_roll_add : status_roll_remove,
               sizeof status_roll_remove);
    }
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared =
        Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, (unsigned)(fence - entry), &fetch);
    FixedSpanClock clock = {.cpu = cpu,
                            .bank = 0x850000u,
                            .timing = timing,
                            .count = count,
                            .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    Lufia2ExecutionResult result;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ACTION_PARAMETER_STEPS)
    if (next_limit)
        result = Lufia2BattleStatusRollContinueStep(&memory, &state, entry);
    else
#endif
        result = Lufia2BattleStatusRollStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
           result.pc == (finished ? fence
                         : adding ? (next_limit ? 0x85d43bu : 0x85d439u)
                                  : (next_limit ? 0x85d409u : 0x85d407u)));
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
