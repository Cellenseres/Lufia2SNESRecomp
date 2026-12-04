#include "battle_target_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_RECORD_STEPS) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_STEPS) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CURSOR) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_SELECTION) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_INPUT) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_MARKER_SPANS)
#include <string.h>
#include "battle_target_marker_clock.h"
#include "battle_target_name_clock.h"
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"

extern Snes *g_snes;
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_RECORD_STEPS)
#include "lufia2/battle_target_record_steps.h"

bool Lufia2BattleTargetRecordHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleTargetRecordHook &&
        (pc == 0x81d4e5u || pc == 0x81d4f2u || pc == 0x81d4fcu ||
         pc == 0x81d500u || pc == 0x81d521u || pc == 0x81d52bu || pc == 0x81d531u);
}

_Static_assert(LUFIA2_BATTLE_TARGET_RECORD_MAX_OPCODES <= 32u, "Target record progress mask");

static const FixedSpanOpcode target_record_start[] = {
    {0xd4e5u, 1u, 4u, 1u},
    {0xd4e6u, 1u, 4u, 2u},
    {0xd4e7u, 2u, 3u, 1u},
    {0xd4e9u, 1u, 3u, 1u},
    {0xd4eau, 2u, 3u, 0u},
    {0xd4ecu, 3u, 3u, 0u},
    {0xd4efu, 3u, 3u, 0u},
};

static const FixedSpanOpcode target_record_clear[] = {
    {0xd4f2u, 3u, 7u, 2u},
    {0xd4f5u, 1u, 2u, 0u},
    {0xd4f6u, 1u, 2u, 0u},
    {0xd4f7u, 1u, 2u, 0u},
    {0xd4f8u, 1u, 2u, 0u},
    {0xd4f9u, 1u, 2u, 0u},
    {0xd4fau, 2u, 3u, 0u},
};

static const FixedSpanOpcode target_record_party_start[] = {
    {0xd4fcu, 3u, 3u, 0u},
    {0xd4ffu, 1u, 2u, 0u},
};

static const FixedSpanOpcode target_record_party_present[] = {
    {0xd500u, 2u, 3u, 0u},
    {0xd502u, 4u, 6u, 2u},
    {0xd506u, 3u, 7u, 2u},
    {0xd509u, 3u, 5u, 2u},
    {0xd50cu, 2u, 3u, 0u},
    {0xd514u, 2u, 3u, 0u},
    {0xd516u, 1u, 2u, 0u},
    {0xd517u, 1u, 2u, 0u},
    {0xd518u, 1u, 2u, 0u},
    {0xd519u, 1u, 2u, 0u},
    {0xd51au, 1u, 2u, 0u},
    {0xd51bu, 1u, 2u, 0u},
    {0xd51cu, 3u, 3u, 0u},
    {0xd51fu, 2u, 3u, 0u},
};

static const FixedSpanOpcode target_record_party_absent[] = {
    {0xd500u, 2u, 3u, 0u},
    {0xd502u, 4u, 6u, 2u},
    {0xd506u, 3u, 7u, 2u},
    {0xd509u, 3u, 5u, 2u},
    {0xd50cu, 2u, 2u, 0u},
    {0xd50eu, 3u, 3u, 0u},
    {0xd511u, 3u, 7u, 2u},
    {0xd514u, 2u, 3u, 0u},
    {0xd516u, 1u, 2u, 0u},
    {0xd517u, 1u, 2u, 0u},
    {0xd518u, 1u, 2u, 0u},
    {0xd519u, 1u, 2u, 0u},
    {0xd51au, 1u, 2u, 0u},
    {0xd51bu, 1u, 2u, 0u},
    {0xd51cu, 3u, 3u, 0u},
    {0xd51fu, 2u, 3u, 0u},
};

static const FixedSpanOpcode target_record_enemy_start[] = {
    {0xd521u, 2u, 2u, 0u},
    {0xd523u, 3u, 4u, 1u},
    {0xd526u, 1u, 2u, 0u},
    {0xd527u, 3u, 3u, 0u},
    {0xd52au, 1u, 2u, 0u},
    {0xd52bu, 1u, 3u, 1u},
    {0xd52cu, 1u, 4u, 2u},
    {0xd52du, 1u, 4u, 2u},
};

static const FixedSpanOpcode target_record_enemy_save[] = {
    {0xd52bu, 1u, 3u, 1u},
    {0xd52cu, 1u, 4u, 2u},
    {0xd52du, 1u, 4u, 2u},
};

static const FixedSpanOpcode target_record_enemy_finish[] = {
    {0xd531u, 1u, 5u, 2u},
    {0xd532u, 1u, 5u, 2u},
    {0xd533u, 2u, 2u, 0u},
    {0xd535u, 3u, 6u, 1u},
    {0xd538u, 2u, 3u, 1u},
    {0xd53au, 3u, 6u, 1u},
    {0xd53du, 2u, 3u, 1u},
    {0xd53fu, 3u, 6u, 1u},
    {0xd542u, 1u, 4u, 1u},
    {0xd543u, 1u, 2u, 0u},
    {0xd544u, 1u, 2u, 0u},
    {0xd545u, 1u, 2u, 0u},
    {0xd546u, 1u, 2u, 0u},
    {0xd547u, 1u, 2u, 0u},
    {0xd548u, 1u, 2u, 0u},
    {0xd549u, 2u, 2u, 0u},
    {0xd54bu, 2u, 2u, 0u},
};

static uint16_t TargetRecordRamWord(const CpuState *cpu, unsigned address) {
    const unsigned offset = (cpu->DB == 0x7fu ? 0x10000u : 0u) + address;
    return cpu->ram[offset] | (uint16_t)cpu->ram[offset + 1u] << 8;
}

static unsigned PlanTargetRecordStep(const CpuState *cpu, uint32_t entry,
    FixedSpanOpcode *plan, uint32_t *next) {
    unsigned count = 0u;
#define TARGET_OPCODES(rows) do { \
    memcpy(plan + count, rows, sizeof rows); \
    count += sizeof rows / sizeof rows[0]; \
} while (0)
    if (entry == 0x81d4e5u || entry == 0x81d4f2u) {
        unsigned left = cpu->A;
        if (entry == 0x81d4e5u) {
            TARGET_OPCODES(target_record_start);
            left = 12u;
        }
        for (unsigned record = 0u; record < 2u; ++record) {
            TARGET_OPCODES(target_record_clear);
            if (!--left) {
                plan[count - 1u].cycles = 2u;
                *next = 0x81d4fcu;
                return count;
            }
        }
        *next = 0x81d4f2u;
        return count;
    }
    if (entry == 0x81d4fcu || entry == 0x81d500u) {
        unsigned index = cpu->X;
        if (entry == 0x81d4fcu) {
            TARGET_OPCODES(target_record_party_start);
            index = 0u;
        }
        if (TargetRecordRamWord(cpu, 0xa64u + index)) {
            TARGET_OPCODES(target_record_party_present);
        } else {
            TARGET_OPCODES(target_record_party_absent);
        }
        if (index == 6u)
            plan[count - 1u].cycles = 2u;
        *next = index == 6u ? 0x81d521u : 0x81d500u;
        return count;
    }
    if (entry == 0x81d521u) {
        TARGET_OPCODES(target_record_enemy_start);
    } else if (entry == 0x81d52bu) {
        TARGET_OPCODES(target_record_enemy_save);
    } else {
        TARGET_OPCODES(target_record_enemy_finish);
        if (cpu->ram[cpu->S + 5u] == 5u) {
            *next = 0x81d54du;
            return count;
        }
        plan[count - 1u].cycles = 3u;
        TARGET_OPCODES(target_record_enemy_save);
    }
    *next = 0x81d52eu;
#undef TARGET_OPCODES
    return count;
}

void Lufia2BattleTargetRecordHook(CpuState *cpu, uint32_t entry) {
    const bool wide = entry == 0x81d4f2u || entry == 0x81d4fcu;
    const unsigned limit = entry == 0x81d531u ? 0x1ffau
                         : entry == 0x81d4e5u ? 0x1ffeu : 0x1fffu;
    const unsigned reserve = 768u;
    if (!Lufia2BattleTargetRecordHookOwned(entry, Lufia2BattleTargetRecordHook) ||
        cpu != &g_cpu || !cpu->ram || cpu->PB != 0x81u || cpu->D || cpu->_flag_D ||
        cpu->x_flag || cpu->m_flag > 1u ||
        (entry != 0x81d500u && cpu->m_flag != !wide) ||
        !(cpu->DB == 0x7eu || cpu->DB == 0x7fu || (cpu->DB & 0x7fu) < 0x40u) ||
        cpu->S < 0x1f00u || cpu->S > limit ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, limit, true, false))
        return;
    if (entry == 0x81d4f2u && (!cpu->A || cpu->A > 12u || cpu->X % 4u ||
            cpu->X / 4u + cpu->A != 12u))
        return;
    if (entry == 0x81d500u && (cpu->X > 6u || cpu->X % 2u || cpu->Y != cpu->X * 2u))
        return;
    if (entry == 0x81d531u) {
        const unsigned saved_y = cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8;
        const unsigned saved_x = cpu->ram[cpu->S + 3u] | (unsigned)cpu->ram[cpu->S + 4u] << 8;
        const unsigned saved_a = cpu->ram[cpu->S + 5u];
        if (saved_a >= 6u || saved_y != saved_a || saved_x != saved_a * 4u)
            return;
        if (saved_a != 5u &&
            !Lufia2DecompFrameRangeAllows(0x81d52bu, 0x81d52eu, Lufia2BattleTargetRecordHookOwned))
            return;
    }
    const uint32_t fence = entry <= 0x81d4f2u ? 0x81d4fcu
                         : entry <= 0x81d500u ? 0x81d521u
                         : entry <= 0x81d52bu ? 0x81d52eu : 0x81d54du;
    if (!Lufia2DecompFrameRangeAllows(entry, fence, Lufia2BattleTargetRecordHookOwned))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return;
    FixedSpanOpcode timing[LUFIA2_BATTLE_TARGET_RECORD_MAX_OPCODES];
    uint32_t next;
    const unsigned count = PlanTargetRecordStep(cpu, entry, timing, &next);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, fence, Lufia2BattleTargetRecordHook) < count)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned fetched = fence - entry < 32u ? fence - entry : 32u;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, fetched, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattleTargetRecordStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_STEPS)
bool Lufia2DecompTargetNameHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x81d58du || pc == 0x81d7c5u || pc == 0x81d8ccu ||
        pc == 0x01d58du || pc == 0x01d7c5u || pc == 0x01d8ccu) &&
        hook == Lufia2BattleTargetNameHook;
}

_Static_assert(LUFIA2_TARGET_NAME_MAX_OPCODES == 3u * 8u,
    "Review the complete target-name span budget");

#include "lufia2/battle_target_name_steps.h"

static unsigned BattleTargetNameSpanSize(const CpuState *cpu, uint32_t entry) {
    if ((entry != 0x81d58du && entry != 0x81d7c5u && entry != 0x81d8ccu) ||
        cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        cpu->m_flag != 1u || cpu->x_flag || cpu->Y > 127u ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->master_cycles != cpu->coprocessor_master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false, 1363u, 1u) ||
        g_snes->vPos >= 262u ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 6u, Lufia2DecompTargetNameHookOwned))
        return 0u;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return 0u;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
        g_snes->hPos < 1024u ? 1024u : 1364u;
    const unsigned iteration = 6u * cpu_region_speed(entry) + 32u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    unsigned bytes = cpu->Y < 8u ? cpu->Y + 1u : 8u;
    while (bytes) {
        const unsigned budget = bytes * iteration + 40u -
            (bytes == cpu->Y + 1u ? 6u : 0u);
        if (budget <= UINT64_MAX - cpu->master_cycles &&
            deadline - cpu->master_cycles >= budget &&
            (budget < fence - g_snes->hPos ||
             Lufia2BridgeOpcodeWindowSupported(cpu, entry, budget, 0x1fffu, false, false)))
            return bytes;
        --bytes;
    }
    return 0u;
}

void Lufia2BattleTargetNameHook(CpuState *cpu, uint32_t entry) {
    const unsigned bytes = BattleTargetNameSpanSize(cpu, entry);
    if (!bytes)
        return;
    FixedSpanOpcode timing[LUFIA2_TARGET_NAME_MAX_OPCODES];
    for (unsigned index = 0u; index < bytes; ++index) {
        const uint16_t pc = (uint16_t)entry;
        timing[3u * index] = (FixedSpanOpcode){pc, 3u, 6u, 1u};
        timing[3u * index + 1u] = (FixedSpanOpcode){(uint16_t)(pc + 3u), 1u, 2u, 0u};
        timing[3u * index + 2u] = (FixedSpanOpcode){(uint16_t)(pc + 4u), 2u,
            (uint8_t)(cpu->Y == index ? 2u : 3u), 0u};
    }
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
    clock.timing = timing;
    clock.count = 3u * bytes;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleClearTargetNameSpan(&memory, &state, entry, bytes);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CURSOR) || defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_SELECTION)
#include "lufia2/battle_target_name_steps.h"

static uint32_t TargetCursorPhaseEnd(uint32_t pc) {
    switch (pc) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_SELECTION)
    case 0x81d593u: return 0x81d5b4u;
    case 0x81d5b2u: return 0x81d60eu;
    case 0x81d623u: return 0x81d635u;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CURSOR)
    case 0x81d5b7u: return 0x81d5e3u;
    case 0x81d5e7u: return 0x81d603u;
    case 0x81d603u: return 0x81d60eu;
#endif
    default: return 0u;
    }
}

bool Lufia2BattleTargetCursorHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return TargetCursorPhaseEnd(pc) && hook == Lufia2BattleTargetCursorHook;
}

void Lufia2BattleTargetCursorHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = TargetCursorPhaseEnd(entry);
    const unsigned reserve = entry == 0x81d5b7u ? 768u : (entry == 0x81d5e7u || entry == 0x81d593u) ? 512u : 256u;
    if (!end || cpu != &g_cpu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        cpu->D || cpu->_flag_D || cpu->m_flag != 1u || cpu->x_flag ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ffcu, false, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleTargetCursorHookOwned))
        return;
    if (entry == 0x81d5b7u &&
        ((cpu->A & 0xff00u) || cpu->ram[0x26u] > 5u || g_snes->cart->romSize <= 0x29ed3u))
        return;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return;
    const unsigned budget = Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2BattleTargetCursorHook);
    FixedSpanOpcode timing[24];
    unsigned count = 0u;
#define CURSOR_OPCODE(pc, fetched, cycles, data) \
    (timing[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x81d5b7u) {
        const bool clamped = cpu->ram[0x4abeu] >= 152u;
        CURSOR_OPCODE(0xd5b7u, 1u, 4u, 2u);
        CURSOR_OPCODE(0xd5b8u, 2u, 3u, 1u);
        CURSOR_OPCODE(0xd5bau, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5bbu, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5bcu, 2u, 3u, 0u);
        CURSOR_OPCODE(0xd5beu, 4u, 6u, 2u);
        CURSOR_OPCODE(0xd5c2u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5c3u, 3u, 5u, 2u);
        CURSOR_OPCODE(0xd5c6u, 3u, 3u, 0u);
        CURSOR_OPCODE(0xd5c9u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5cau, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5cbu, 3u, 3u, 0u);
        CURSOR_OPCODE(0xd5ceu, 2u, clamped ? 2u : 3u, 0u);
        if (clamped)
            CURSOR_OPCODE(0xd5d0u, 3u, 3u, 0u);
        CURSOR_OPCODE(0xd5d3u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5d4u, 3u, 3u, 0u);
        CURSOR_OPCODE(0xd5d7u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5d8u, 2u, 3u, 0u);
        CURSOR_OPCODE(0xd5dau, 2u, 2u, 0u);
        CURSOR_OPCODE(0xd5dcu, 2u, 3u, 1u);
        CURSOR_OPCODE(0xd5deu, 2u, 2u, 0u);
        CURSOR_OPCODE(0xd5e0u, 3u, 4u, 1u);
    } else if (entry == 0x81d5e7u) {
        const bool clamped = cpu->ram[0x4abeu] >= 152u;
        CURSOR_OPCODE(0xd5e7u, 3u, 4u, 1u);
        CURSOR_OPCODE(0xd5eau, 2u, 2u, 0u);
        CURSOR_OPCODE(0xd5ecu, 2u, clamped ? 2u : 3u, 0u);
        if (clamped)
            CURSOR_OPCODE(0xd5eeu, 2u, 2u, 0u);
        CURSOR_OPCODE(0xd5f0u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5f1u, 3u, 4u, 1u);
        CURSOR_OPCODE(0xd5f4u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5f5u, 3u, 4u, 1u);
        CURSOR_OPCODE(0xd5f8u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5f9u, 2u, 2u, 0u);
        CURSOR_OPCODE(0xd5fbu, 3u, 4u, 1u);
        CURSOR_OPCODE(0xd5feu, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5ffu, 3u, 4u, 1u);
        CURSOR_OPCODE(0xd602u, 1u, 5u, 2u);
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_SELECTION)
    } else if (entry == 0x81d593u) {
        const bool enemy = cpu->ram[0x27u] != 0u;
        CURSOR_OPCODE(0xd593u, 3u, 3u, 0u);
        CURSOR_OPCODE(0xd596u, 3u, 4u, 1u);
        CURSOR_OPCODE(0xd599u, 2u, 3u, 1u);
        CURSOR_OPCODE(0xd59bu, 2u, 3u, 0u);
        CURSOR_OPCODE(0xd59du, 3u, 3u, 0u);
        CURSOR_OPCODE(0xd5a0u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5a1u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5a2u, 1u, 2u, 0u);
        CURSOR_OPCODE(0xd5a3u, 2u, 3u, 0u);
        CURSOR_OPCODE(0xd5a5u, 2u, 3u, 1u);
        CURSOR_OPCODE(0xd5a7u, 2u, enemy ? 3u : 2u, 0u);
        if (!enemy) {
            CURSOR_OPCODE(0xd5a9u, 3u, 4u, 1u);
            CURSOR_OPCODE(0xd5acu, 3u, 4u, 1u);
        }
    } else if (entry == 0x81d623u) {
        CURSOR_OPCODE(0xd623u, 2u, 3u, 1u);
        CURSOR_OPCODE(0xd625u, 2u, 2u, 0u);
        CURSOR_OPCODE(0xd627u, 2u, 3u, 1u);
        CURSOR_OPCODE(0xd629u, 3u, 4u, 1u);
        CURSOR_OPCODE(0xd62cu, 3u, 4u, 1u);
        CURSOR_OPCODE(0xd62fu, 2u, 2u, 0u);
        CURSOR_OPCODE(0xd631u, 4u, 5u, 1u);
#endif
    } else {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_SELECTION)
        if (entry == 0x81d5b2u)
            CURSOR_OPCODE(0xd5b2u, 2u, 3u, 0u);
#endif
        const bool hidden = cpu->ram[0x28u] != 0u;
        CURSOR_OPCODE(0xd603u, 2u, 3u, 1u);
        CURSOR_OPCODE(0xd605u, 2u, hidden ? 3u : 2u, 0u);
        if (!hidden) {
            CURSOR_OPCODE(0xd607u, 3u, 3u, 0u);
            CURSOR_OPCODE(0xd60au, 2u, 2u, 0u);
            CURSOR_OPCODE(0xd60cu, 2u, 3u, 1u);
        }
    }
#undef CURSOR_OPCODE
    if (budget < count)
        return;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleTargetCursorStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_INPUT)
#include "lufia2/battle_target_name_steps.h"

static uint32_t TargetInputPhaseEnd(uint32_t entry) {
    switch (entry) {
    case 0x81d638u: return 0x81d640u;
    case 0x81d648u: return 0x81d64au;
    case 0x81d64eu: return 0x81d685u;
    default: return 0u;
    }
}

bool Lufia2BattleTargetInputHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return TargetInputPhaseEnd(pc) && hook == Lufia2BattleTargetInputHook;
}

static unsigned TargetInputPlan(const CpuState *cpu, uint32_t entry,
    FixedSpanOpcode *timing) {
    unsigned count = 0u;
#define INPUT_OPCODE(pc, fetched, cycles, data) \
    (timing[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x81d638u) {
        INPUT_OPCODE(0xd638u, 2u, 2u, 0u);
        INPUT_OPCODE(0xd63au, 4u, 5u, 1u);
        INPUT_OPCODE(0xd63eu, 2u, 3u, 0u);
        return count;
    }
    if (entry == 0x81d648u) {
        INPUT_OPCODE(0xd648u, 2u, 3u, 0u);
        return count;
    }
    const uint8_t pad = cpu->ram[0xddu];
    INPUT_OPCODE(0xd64eu, 2u, 3u, 1u);
    INPUT_OPCODE(0xd650u, 2u, 2u, 0u);
    INPUT_OPCODE(0xd652u, 2u, pad & 0xa0u ? 2u : 3u, 0u);
    if (pad & 0xa0u) {
        INPUT_OPCODE(0xd654u, 3u, 3u, 0u);
        return count;
    }
    INPUT_OPCODE(0xd657u, 2u, 2u, 0u);
    INPUT_OPCODE(0xd659u, 2u, pad & 0x30u ? 2u : 3u, 0u);
    if (pad & 0x30u) {
        const bool all = (cpu->ram[0x24u] & 3u) == 1u;
        INPUT_OPCODE(0xd65bu, 2u, 3u, 1u);
        INPUT_OPCODE(0xd65du, 2u, 2u, 0u);
        INPUT_OPCODE(0xd65fu, 2u, 2u, 0u);
        INPUT_OPCODE(0xd661u, 2u, all ? 2u : 3u, 0u);
        if (all) {
            INPUT_OPCODE(0xd663u, 3u, 3u, 0u);
            return count;
        }
    }
    const uint8_t high = cpu->ram[0xdeu];
    INPUT_OPCODE(0xd666u, 2u, 3u, 1u);
    INPUT_OPCODE(0xd668u, 2u, high & 0x80u ? 2u : 3u, 0u);
    if (high & 0x80u) {
        INPUT_OPCODE(0xd66au, 3u, 3u, 0u);
        return count;
    }
    const uint8_t direction = g_snes->cart->rom[0xbb5aau + (high & 15u)];
    INPUT_OPCODE(0xd66du, 2u, 3u, 0u);
    INPUT_OPCODE(0xd66fu, 3u, 3u, 0u);
    INPUT_OPCODE(0xd672u, 1u, 2u, 0u);
    INPUT_OPCODE(0xd673u, 2u, 3u, 0u);
    INPUT_OPCODE(0xd675u, 4u, 5u, 1u);
    INPUT_OPCODE(0xd679u, 2u, direction ? 3u : 2u, 0u);
    if (!direction) {
        INPUT_OPCODE(0xd67bu, 3u, 3u, 0u);
        return count;
    }
    INPUT_OPCODE(0xd67eu, 2u, 2u, 0u);
    INPUT_OPCODE(0xd680u, 2u, direction & 1u ? 3u : 2u, 0u);
    if (!(direction & 1u))
        INPUT_OPCODE(0xd682u, 3u, 3u, 0u);
#undef INPUT_OPCODE
    return count;
}

void Lufia2BattleTargetInputHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = TargetInputPhaseEnd(entry);
    const bool wide = entry == 0x81d648u;
    const unsigned reserve = entry == 0x81d64eu ? 768u : 256u;
    if (!end || cpu != &g_cpu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        cpu->D || cpu->_flag_D || cpu->m_flag != !wide || cpu->x_flag ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ffcu, wide, false) ||
        g_snes->cart->romSize <= 0xbb5b9u ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleTargetInputHookOwned))
        return;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[24];
    const unsigned count = TargetInputPlan(cpu, entry, timing);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2BattleTargetInputHook) < count)
        return;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleTargetInputStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_MARKER_SPANS)
#include "lufia2/battle_target_marker_steps.h"

static const FixedSpanOpcode target_marker_unavailable[2][8] = {
    {
        {0xd60eu, 3u, 4u, 1u},
        {0xd611u, 2u, 3u, 0u},
        {0xd61bu, 1u, 2u, 0u},
        {0xd61cu, 1u, 2u, 0u},
        {0xd61du, 1u, 2u, 0u},
        {0xd61eu, 1u, 2u, 0u},
        {0xd61fu, 2u, 5u, 2u},
        {0xd621u, 2u, 3u, 0u}
    },
    {
        {0xd60eu, 3u, 4u, 1u},
        {0xd611u, 2u, 3u, 0u},
        {0xd61bu, 1u, 2u, 0u},
        {0xd61cu, 1u, 2u, 0u},
        {0xd61du, 1u, 2u, 0u},
        {0xd61eu, 1u, 2u, 0u},
        {0xd61fu, 2u, 5u, 2u},
        {0xd621u, 2u, 2u, 0u}
    },
};

static const FixedSpanOpcode target_marker_unselected[2][10] = {
    {
        {0xd60eu, 3u, 4u, 1u},
        {0xd611u, 2u, 2u, 0u},
        {0xd613u, 3u, 4u, 1u},
        {0xd616u, 2u, 3u, 0u},
        {0xd61bu, 1u, 2u, 0u},
        {0xd61cu, 1u, 2u, 0u},
        {0xd61du, 1u, 2u, 0u},
        {0xd61eu, 1u, 2u, 0u},
        {0xd61fu, 2u, 5u, 2u},
        {0xd621u, 2u, 3u, 0u}
    },
    {
        {0xd60eu, 3u, 4u, 1u},
        {0xd611u, 2u, 2u, 0u},
        {0xd613u, 3u, 4u, 1u},
        {0xd616u, 2u, 3u, 0u},
        {0xd61bu, 1u, 2u, 0u},
        {0xd61cu, 1u, 2u, 0u},
        {0xd61du, 1u, 2u, 0u},
        {0xd61eu, 1u, 2u, 0u},
        {0xd61fu, 2u, 5u, 2u},
        {0xd621u, 2u, 2u, 0u}
    },
};

static const FixedSpanOpcode target_marker_selected[4] = {
    {0xd60eu, 3u, 4u, 1u}, {0xd611u, 2u, 2u, 0u}, {0xd613u, 3u, 4u, 1u}, {0xd616u, 2u, 2u, 0u}
};

typedef struct TargetMarkerClock {
    FixedSpanClock span;
    unsigned cursor, counter, records_left, opcodes, progress_mask;
    bool selected;
} TargetMarkerClock;

static void SetTargetMarkerRecordClock(TargetMarkerClock *clock) {
    CpuState *cpu = clock->span.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x810000u;
    clock->selected = false;
    if (cpu->ram[0x1bb2u + clock->cursor]) {
        clock->span.timing = target_marker_unavailable[clock->counter == 1u];
        clock->span.count = 8u;
    } else if (!cpu->ram[0x1bb3u + clock->cursor]) {
        clock->span.timing = target_marker_unselected[clock->counter == 1u];
        clock->span.count = 10u;
    } else {
        clock->span.timing = target_marker_selected;
        clock->span.count = 4u;
        clock->selected = true;
    }
}

static void PrepareTargetMarkerRecord(TargetMarkerClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count)
        return;
    clock->progress_mask |= clock->span.progress_mask << clock->opcodes;
    clock->opcodes += clock->span.count;
    if (!clock->selected && --clock->counter && --clock->records_left) {
        clock->cursor += 4u;
        SetTargetMarkerRecordClock(clock);
    }
}

static uint8_t TargetMarkerRead(void *context, uint32_t address) {
    TargetMarkerClock *clock = context;
    PrepareTargetMarkerRecord(clock);
    return FixedSpanRead(&clock->span, address);
}

static void TargetMarkerWrite(void *context, uint32_t address, uint8_t value) {
    TargetMarkerClock *clock = context;
    PrepareTargetMarkerRecord(clock);
    FixedSpanWrite(&clock->span, address, value);
}

bool Lufia2DecompTargetMarkerHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x81d60eu && hook == Lufia2BattleTargetMarkerHook;
}

static unsigned TargetMarkerSpanSize(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x81d60eu || cpu->DB != 0x7eu || cpu->D ||
        cpu->m_flag != 1u || cpu->x_flag || !cpu->ram ||
        cpu->Y >= 48u || (cpu->Y & 3u) ||
        cpu->ram[0x25u] != 12u - cpu->Y / 4u ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false,
            1363u, 1u) || g_snes->vPos >= 262u ||
        g_snes->dma->hdmaPendingInit ||
        !Lufia2DecompFrameRangeAllows(entry, 0x81d623u, Lufia2DecompTargetMarkerHookOwned))
        return 0u;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return 0u;
    unsigned records = cpu->ram[0x25u];
    if (records > LUFIA2_TARGET_MARKER_MAX_RECORDS)
        records = LUFIA2_TARGET_MARKER_MAX_RECORDS;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    while (records) {
        const unsigned room = 29u * records * 8u + 80u;
        const bool within_line = g_snes->hPos < fence && room < fence - g_snes->hPos;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_MARKER_WINDOW)
        const bool window = within_line ||
            Lufia2BridgeOpcodeWindowSupported(cpu, entry, room, 0x1fffu, false, false);
#else
        const bool window = within_line;
#endif
        if (window && cpu->master_cycles <= UINT64_MAX - room &&
            deadline - cpu->master_cycles >= room)
            return records;
        --records;
    }
    return 0u;
}

void Lufia2BattleTargetMarkerHook(CpuState *cpu, uint32_t entry) {
    const unsigned records = TargetMarkerSpanSize(cpu, entry);
    if (!records)
        return;
    TargetMarkerClock clock = {0};
    clock.span.cpu = cpu;
    clock.cursor = cpu->Y;
    clock.counter = cpu->ram[0x25u];
    clock.records_left = records;
    SetTargetMarkerRecordClock(&clock);
    const Lufia2Memory memory = {
        TargetMarkerRead, TargetMarkerWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleVisitTargetMarkerSpan(&memory, &state, entry, records);
    PrepareTargetMarkerRecord(&clock);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.opcodes, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
