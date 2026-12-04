#include "menu_inventory_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "lufia2/decomp.h"
#include "lufia2/menu_equipment_commands.h"
#include "lufia2/menu_inventory_groups.h"
#include "lufia2/special_menu.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_SAVE_ACTION_STEPS)
#include "lufia2/save_action_steps.h"

bool Lufia2SaveActionHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x82e9e2u || pc == 0x82ea40u || pc == 0x82ea57u || pc == 0x82ea74u) &&
        hook == Lufia2SaveActionStepHook;
}

void Lufia2SaveActionStepHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2SaveActionHookOwned(entry, Lufia2SaveActionStepHook) || cpu != &g_cpu ||
        cpu->PB != 0x82u || cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !((cpu->DB & 0x7fu) < 0x40u || cpu->DB == 0x7eu) ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    const bool menu = entry == 0x82e9e2u;
    const unsigned reserve = menu ? 256u : entry == 0x82ea40u ? 192u
        : entry == 0x82ea57u ? 224u : 160u;
    const uint32_t end = menu ? 0x82ea29u : entry == 0x82ea40u ? 0x82ea99u
        : entry == 0x82ea57u ? 0x82ea7eu : 0x82ea7du;
    if (cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2SaveActionHookOwned))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[LUFIA2_SAVE_ACTION_MAX_OPCODES];
    unsigned count = 0u;
    uint32_t stop;
    if (menu || entry == 0x82ea40u) {
        const uint8_t input = (uint8_t)cpu->A;
        const bool confirm = input == 8u || input == 2u;
        const unsigned comparisons = input == 8u ? 1u : input == 2u ? 2u : 3u;
        for (unsigned i = 0u; i < comparisons; ++i) {
            timing[count++] = (FixedSpanOpcode){(uint16_t)(entry + 4u * i), 2u, 2u, 0u};
            const bool taken = i + 1u == comparisons && (confirm || input == 1u);
            timing[count++] = (FixedSpanOpcode){(uint16_t)(entry + 4u * i + 2u),
                2u, taken ? 3u : 2u, 0u};
        }
        if (confirm) {
            timing[count++] = (FixedSpanOpcode){menu ? 0xe9f6u : 0xea97u, 2u, 2u, 0u};
            stop = menu ? 0x82e9f8u : 0x82ea99u;
        } else if (!menu && input == 1u) {
            stop = 0x82ea54u;
        } else {
            const bool back = menu && input == 1u && (cpu->ram[0x14acu] & 4u);
            if (menu && input == 1u) {
                timing[count++] = (FixedSpanOpcode){0xea22u, 3u, 4u, 1u};
                timing[count++] = (FixedSpanOpcode){0xea25u, 2u, 2u, 0u};
                timing[count++] = (FixedSpanOpcode){0xea27u, 2u, back ? 2u : 3u, 0u};
            }
            if (back) {
                stop = 0x82ea29u;
            } else {
                timing[count++] = (FixedSpanOpcode){menu ? 0xe9eeu : 0xea4cu, 2u, 2u, 0u};
                timing[count++] = (FixedSpanOpcode){menu ? 0xe9f0u : 0xea4eu, 2u, 3u, 0u};
                stop = menu ? 0x82e9dfu : 0x82ea3du;
            }
        }
    } else if (entry == 0x82ea57u) {
        const bool back = (cpu->ram[0x14acu] & 8u) != 0u;
        const bool change = back && cpu->ram[0x14edu] != 0u;
        static const FixedSpanOpcode plan[] = {
            {0xea57u, 3u, 4u, 1u}, {0xea5au, 2u, 2u, 0u},
            {0xea5cu, 2u, 2u, 0u}, {0xea5eu, 3u, 3u, 0u},
            {0xea61u, 3u, 4u, 1u}, {0xea64u, 2u, 2u, 0u},
            {0xea66u, 3u, 6u, 1u}
        };
        count = change ? 7u : back ? 6u : 3u;
        for (unsigned i = 0u; i < count; ++i)
            timing[i] = plan[i];
        if (!change)
            timing[count - 1u].cycles = 3u;
        stop = change ? 0x82ea69u : 0x82ea7eu;
    } else {
        const FixedSpanOpcode plan[] = {
            {0xea74u, 2u, 2u, 0u}, {0xea76u, 3u, 4u, 1u},
            {0xea79u, 3u, 4u, 1u}, {0xea7cu, 1u, 2u, 0u}
        };
        count = 4u;
        for (unsigned i = 0u; i < count; ++i)
            timing[i] = plan[i];
        stop = 0x82ea7du;
    }
    if (Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2SaveActionStepHook) < count)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned bytes = menu ? 16u : entry == 0x82ea40u ? 16u
        : entry == 0x82ea57u ? 18u : 9u;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, bytes, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x820000u, .timing = timing,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2SaveActionStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == stop);
    assert(clock.index == clock.count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_CLEAR)
#include "lufia2/special_menu.h"

static const FixedSpanOpcode menu_clear_map_header[] = {
    {0xa4ddu, 1u, 3u, 1u},
    {0xa4deu, 2u, 3u, 0u},
    {0xa4e0u, 1u, 3u, 1u},
    {0xa4e1u, 2u, 2u, 0u},
    {0xa4e3u, 1u, 3u, 1u},
    {0xa4e4u, 1u, 4u, 1u},
    {0xa4e5u, 2u, 3u, 0u},
    {0xa4e7u, 3u, 3u, 0u},
};

static const FixedSpanOpcode menu_clear_map_row[] = {
    {0xa4eau, 3u, 7u, 2u},
    {0xa4edu, 3u, 7u, 2u},
    {0xa4f0u, 3u, 7u, 2u},
    {0xa4f3u, 3u, 7u, 2u},
    {0xa4f6u, 1u, 2u, 0u},
    {0xa4f7u, 1u, 2u, 0u},
    {0xa4f8u, 2u, 3u, 0u},
};

static const FixedSpanOpcode menu_clear_map_row_last[] = {
    {0xa4eau, 3u, 7u, 2u},
    {0xa4edu, 3u, 7u, 2u},
    {0xa4f0u, 3u, 7u, 2u},
    {0xa4f3u, 3u, 7u, 2u},
    {0xa4f6u, 1u, 2u, 0u},
    {0xa4f7u, 1u, 2u, 0u},
    {0xa4f8u, 2u, 2u, 0u},
};

static const FixedSpanOpcode menu_clear_map_finish[] = {
    {0xa4fau, 1u, 4u, 1u},
    {0xa4fbu, 1u, 4u, 1u},
};

static const FixedSpanOpcode menu_clear_sprite_header[] = {
    {0xa4fdu, 1u, 3u, 1u},
    {0xa4feu, 2u, 3u, 0u},
    {0xa500u, 3u, 3u, 0u},
    {0xa503u, 3u, 3u, 0u},
};

static const FixedSpanOpcode menu_clear_sprite_row[] = {
    {0xa506u, 3u, 3u, 0u},
    {0xa509u, 3u, 7u, 2u},
    {0xa50cu, 1u, 2u, 0u},
    {0xa50du, 1u, 2u, 0u},
    {0xa50eu, 3u, 3u, 0u},
    {0xa511u, 3u, 7u, 2u},
    {0xa514u, 1u, 2u, 0u},
    {0xa515u, 1u, 2u, 0u},
    {0xa516u, 1u, 2u, 0u},
    {0xa517u, 2u, 3u, 0u},
};

static const FixedSpanOpcode menu_clear_sprite_row_last[] = {
    {0xa506u, 3u, 3u, 0u},
    {0xa509u, 3u, 7u, 2u},
    {0xa50cu, 1u, 2u, 0u},
    {0xa50du, 1u, 2u, 0u},
    {0xa50eu, 3u, 3u, 0u},
    {0xa511u, 3u, 7u, 2u},
    {0xa514u, 1u, 2u, 0u},
    {0xa515u, 1u, 2u, 0u},
    {0xa516u, 1u, 2u, 0u},
    {0xa517u, 2u, 2u, 0u},
};

static const FixedSpanOpcode menu_clear_sprite_high_header[] = {
    {0xa519u, 3u, 3u, 0u},
    {0xa51cu, 3u, 3u, 0u},
};

static const FixedSpanOpcode menu_clear_sprite_high_word[] = {
    {0xa51fu, 3u, 7u, 2u},
    {0xa522u, 1u, 2u, 0u},
    {0xa523u, 1u, 2u, 0u},
    {0xa524u, 1u, 2u, 0u},
    {0xa525u, 2u, 3u, 0u},
};

static const FixedSpanOpcode menu_clear_sprite_high_word_last[] = {
    {0xa51fu, 3u, 7u, 2u},
    {0xa522u, 1u, 2u, 0u},
    {0xa523u, 1u, 2u, 0u},
    {0xa524u, 1u, 2u, 0u},
    {0xa525u, 2u, 2u, 0u},
};

static const FixedSpanOpcode menu_clear_sprite_finish[] = {
    {0xa527u, 1u, 4u, 1u},
};

typedef struct MenuClearPhase {
    uint16_t end;
    uint8_t count, fetch_bytes, data_bytes, internal_cycles;
    const FixedSpanOpcode *timing, *last_timing;
} MenuClearPhase;

static const MenuClearPhase menu_clear_phases[] = {
    {0xa4eau, 8u, 13u, 4u, 7u,
     menu_clear_map_header, NULL},
    {0xa4fau, 7u, 16u, 8u, 11u,
     menu_clear_map_row, menu_clear_map_row_last},
    {0xa4fcu, 2u, 2u, 2u, 4u,
     menu_clear_map_finish, NULL},
    {0xa506u, 4u, 9u, 1u, 2u,
     menu_clear_sprite_header, NULL},
    {0xa519u, 10u, 19u, 4u, 10u,
     menu_clear_sprite_row, menu_clear_sprite_row_last},
    {0xa51fu, 2u, 6u, 0u, 0u,
     menu_clear_sprite_high_header, NULL},
    {0xa527u, 5u, 8u, 2u, 6u,
     menu_clear_sprite_high_word, menu_clear_sprite_high_word_last},
    {0xa528u, 1u, 1u, 1u, 2u,
     menu_clear_sprite_finish, NULL},
};

static unsigned MenuClearPhaseIndex(uint32_t entry) {
    switch (entry) {
    case 0x84a4ddu: return 0u;
    case 0x84a4eau: return 1u;
    case 0x84a4fau: return 2u;
    case 0x84a4fdu: return 3u;
    case 0x84a506u: return 4u;
    case 0x84a519u: return 5u;
    case 0x84a51fu: return 6u;
    case 0x84a527u: return 7u;
    default: return 8u;
    }
}

bool Lufia2MenuClearHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2MenuClearStepHook && MenuClearPhaseIndex(pc) < 8u;
}

static bool MenuClearContextSupported(const CpuState *cpu, unsigned phase) {
    if (phase >= 8u || cpu->D || cpu->_flag_D || cpu->S < 0x1f04u ||
        cpu->S > 0x1ffcu || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u))
        return false;
    if (phase == 0u || phase == 3u)
        return true;
    if (cpu->m_flag || cpu->x_flag)
        return false;
    if (phase == 1u)
        return cpu->DB == 0x7eu && cpu->X <= 0x07feu && !(cpu->X & 1u);
    if (phase == 2u)
        return cpu->DB == 0x7eu;
    if (cpu->DB != 0x7eu && (cpu->DB & 0x7fu) >= 0x40u)
        return false;
    if (phase == 4u)
        return cpu->X && cpu->X <= 128u && cpu->Y == (128u - cpu->X) * 4u;
    if (phase == 5u)
        return !cpu->X && cpu->Y == 512u;
    if (phase == 6u)
        return cpu->X && cpu->X <= 16u && cpu->Y == 512u + (16u - cpu->X) * 2u;
    return true;
}

void Lufia2MenuClearStepHook(CpuState *cpu, uint32_t entry) {
    const unsigned index = MenuClearPhaseIndex(entry);
    if (!MenuClearContextSupported(cpu, index))
        return;
    const MenuClearPhase *phase = menu_clear_phases + index;
    const bool last = phase->last_timing &&
        (index == 1u ? !cpu->X : cpu->X == 1u);
    unsigned budget = phase->fetch_bytes * cpu_region_speed(entry) +
        phase->data_bytes * 8u + phase->internal_cycles * 6u - (last ? 6u : 0u);
    uint64_t refresh, charged;
    snes_refresh_state_get(&refresh, &charged);
    if (refresh >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    if (!charged || refresh + budget >= 1364u)
        budget += 40u;
    if (cpu->master_cycles > UINT64_MAX - budget || !g_snes)
        return;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
        g_snes->hPos < 1024u ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, true,
            fence - budget - 1u, budget) ||
        !Lufia2DecompFrameRangeAllows(entry, 0x840000u | phase->end,
                                      Lufia2MenuClearHookOwned))
        return;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x840000u;
    clock.timing = last ? phase->last_timing : phase->timing;
    clock.count = phase->count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SpecialMenuClearStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_FADE_CONTINUATIONS)
static bool MenuFadeClockSupported(const CpuState *cpu, uint32_t entry) {
    if ((entry != 0x868b2bu && entry != 0x868b41u) || cpu->D ||
            cpu->_flag_D || !cpu->m_flag || cpu->x_flag ||
            (cpu->DB != 0x7eu && (cpu->DB & 0x7fu) >= 0x40u) ||
            !Lufia2DecompFrameReturnCpuReady())
        return false;
    const unsigned budget = 6u * cpu_region_speed(entry) + 70u;
    if (!g_snes || cpu->coprocessor_master_cycles != cpu->master_cycles ||
            cpu->master_cycles > UINT64_MAX - budget)
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    if (refresh_phase >= 1364u ||
            (refresh_clock && refresh_clock != cpu->master_cycles))
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (budget >= fence)
        return false;
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffbu, false,
        fence - budget - 1u, budget);
}

void Lufia2MenuFadeContinuationHook(CpuState *cpu, uint32_t entry) {
    if (!MenuFadeClockSupported(cpu, entry))
        return;
    FixedSpanOpcode timing[] = {
        {(uint16_t)entry, 3u, 4u, 1u},
        {(uint16_t)(entry + 3u), 2u, 2u, 0u},
        {(uint16_t)(entry + 5u), 1u, 4u, 1u},
    };
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x860000u;
    clock.timing = timing;
    clock.count = 3u;
    const Lufia2Memory memory = {FixedSpanRead, NULL, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2MenuContinueDisplayFade(&memory, &state, entry);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    if (result.pc == entry - 4u) {
        clock.count = 2u;
        timing[1].cycles = 3u;
    } else {
        assert(result.pc == entry + 6u);
    }
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

enum {
    INVENTORY_SEARCH_FIRST = 0x0a8du,
    INVENTORY_SEARCH_BYTES = 192u,
    INVENTORY_SEARCH_BUDGET = 13200u
};

typedef struct InventorySearchClock {
    CpuState *cpu;
    FixedSpanOpcode read_timing;
    FixedSpanClock read_clock;
    unsigned offset;
    unsigned opcodes;
    uint16_t word;
    bool high_byte;
} InventorySearchClock;

static void InventorySearchOpcode(InventorySearchClock *search,
                                  uint16_t pc, unsigned fetched, unsigned cycles) {
    const FixedSpanOpcode timing = {pc, (uint8_t)fetched, (uint8_t)cycles, 0u};
    FixedSpanClock clock = {0};
    clock.cpu = search->cpu;
    clock.bank = 0x820000u;
    clock.timing = &timing;
    clock.count = 1u;
    BeginFixedSpanOpcode(&clock);
    assert(!clock.progress_mask);
    ++search->opcodes;
}

static uint8_t InventorySearchRead(void *context, uint32_t address) {
    InventorySearchClock *search = context;
    assert(address == (((uint32_t)search->cpu->DB << 16) |
        (INVENTORY_SEARCH_FIRST + search->offset + (search->high_byte ? 1u : 0u))));
    if (!search->high_byte) {
        if (!search->offset)
            InventorySearchOpcode(search, 0xfb94u, 3u, 3u);
        search->read_timing = (FixedSpanOpcode){0xfb97u, 3u,
            (uint8_t)(5u + (search->offset >= 115u)), 2u};
        search->read_clock = (FixedSpanClock){0};
        search->read_clock.cpu = search->cpu;
        search->read_clock.bank = 0x820000u;
        search->read_clock.timing = &search->read_timing;
        search->read_clock.count = 1u;
    }
    const uint8_t value = FixedSpanRead(&search->read_clock, address);
    if (!search->high_byte) {
        search->word = value;
        search->high_byte = true;
        return value;
    }
    search->word |= (uint16_t)value << 8;
    search->high_byte = false;
    assert(!search->read_clock.progress_mask);
    ++search->opcodes;
    InventorySearchOpcode(search, 0xfb9au, 2u, search->word ? 2u : 3u);
    if (!search->word) {
        InventorySearchOpcode(search, 0xfba5u, 1u, 2u);
    } else {
        InventorySearchOpcode(search, 0xfb9cu, 1u, 2u);
        InventorySearchOpcode(search, 0xfb9du, 1u, 2u);
        InventorySearchOpcode(search, 0xfb9eu, 3u, 3u);
        InventorySearchOpcode(search, 0xfba1u, 2u,
            search->offset + 2u == INVENTORY_SEARCH_BYTES ? 2u : 3u);
        if (search->offset + 2u == INVENTORY_SEARCH_BYTES)
            InventorySearchOpcode(search, 0xfba3u, 1u, 2u);
    }
    search->offset += 2u;
    return value;
}

static bool InventorySearchClockSupported(const CpuState *cpu, uint32_t entry) {
    if (!Lufia2DecompFrameReturnCpuReady() ||
        entry != 0x82fb94u || cpu->m_flag || cpu->x_flag || cpu->D ||
        cpu->_flag_D || !(cpu->DB == 0x7eu || (cpu->DB & 0x7fu) < 0x40u) ||
        cpu->S < 0x1f10u || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - INVENTORY_SEARCH_BUDGET)
        return false;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, true,
                                             1363u, INVENTORY_SEARCH_BUDGET))
        return false;
    if (g_snes->vPos < 225u) {
        const unsigned until_vblank =
            (225u - g_snes->vPos) * 1364u - g_snes->hPos;
        if (!g_snes->hdmaBeamOff || until_vblank < INVENTORY_SEARCH_BUDGET)
            return false;
    } else if (g_snes->vPos > 249u) {
        return false;
    }
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    return refresh_phase < 1364u &&
        (!refresh_clock || refresh_clock == cpu->master_cycles);
}

void Lufia2InventorySearchHook(CpuState *cpu, uint32_t entry) {
    if (!InventorySearchClockSupported(cpu, entry))
        return;
    InventorySearchClock clock = {0};
    clock.cpu = cpu;
    const Lufia2Memory memory = {InventorySearchRead, NULL, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2InventoryFindEmptySlot(&memory, &state);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED);
    assert(result.pc == 0x82fba4u || result.pc == 0x82fba6u);
    assert(!clock.high_byte && clock.offset <= INVENTORY_SEARCH_BYTES);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.opcodes, 0u);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#if defined(LUFIA2_HAVE_NATIVE_EQUIPMENT_GROUP_STEPS)
static const FixedSpanOpcode equipment_inventory_read[] = {
    {0xbd70u, 1u, 4u, 2u},
    {0xbd71u, 2u, 4u, 2u},
    {0xbd73u, 3u, 5u, 2u},
    {0xbd76u, 2u, 2u, 0u},
};

static const FixedSpanOpcode equipment_inventory_select[] = {
    {0xbd78u, 3u, 8u, 4u},
    {0xbd7bu, 3u, 5u, 2u},
};

static const FixedSpanOpcode equipment_inventory_classify[] = {
    {0xbd82u, 3u, 3u, 0u},
    {0xbd85u, 2u, 2u, 0u},
};

static const FixedSpanOpcode equipment_inventory_advance[] = {
    {0xbd8eu, 1u, 5u, 2u},
    {0xbd8fu, 1u, 2u, 0u},
    {0xbd90u, 1u, 2u, 0u},
    {0xbd91u, 3u, 3u, 0u},
    {0xbd94u, 2u, 2u, 0u},
};

typedef struct EquipmentInventoryPhase {
    uint32_t entry;
    const FixedSpanOpcode *timing;
    unsigned count;
    uint16_t branch_target;
    Lufia2ExecutionResult (*run)(const Lufia2Memory *, Lufia2CpuState *);
} EquipmentInventoryPhase;

static const EquipmentInventoryPhase equipment_inventory_phases[] = {
    {0x82bd70u, equipment_inventory_read, 4u, 0xbd8eu,
        Lufia2MenuInspectEquipmentInventoryEntry},
    {0x82bd78u, equipment_inventory_select, 2u, 0u,
        Lufia2MenuSelectEquipmentInventoryRecord},
    {0x82bd82u, equipment_inventory_classify, 2u, 0xbd8eu,
        Lufia2MenuClassifyEquipmentInventoryRecord},
    {0x82bd8eu, equipment_inventory_advance, 5u, 0xbd70u,
        Lufia2MenuContinueEquipmentInventory},
};

enum { EQUIPMENT_INVENTORY_PAGE_REMAINING = 0x73u };

static bool EquipmentInventoryClockSupported(
    const CpuState *cpu, const EquipmentInventoryPhase *phase) {
    const bool read_entry = phase->entry == 0x82bd70u;
    const uint8_t bank = cpu->DB & 0x7fu;
    if (cpu->D || cpu->_flag_D || cpu->m_flag || cpu->x_flag ||
        cpu->S < 0x1f10u || (bank >= 0x40u && cpu->DB != 0x7eu) ||
        (read_entry && cpu->X >= 192u))
        return false;
    unsigned master = phase->branch_target ? 6u : 0u;
    for (unsigned index = 0u; index < phase->count; ++index) {
        const FixedSpanOpcode *timing = phase->timing + index;
        master += timing->fetched * cpu_region_speed(phase->entry) +
            timing->data_bytes * 8u +
            (timing->cycles - timing->fetched - timing->data_bytes) * 6u;
    }
    if (read_entry && cpu->X >= EQUIPMENT_INVENTORY_PAGE_REMAINING)
        master += 6u;
    const unsigned budget = master + 40u;
    if (!g_snes || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget)
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    if (refresh_phase >= 1364u || (refresh_clock && refresh_clock != cpu->master_cycles))
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u ? 1024u : 1364u;
    return Lufia2BridgeTimedStepWindowSupported(
        cpu, phase->entry, 0x1ffcu, true, fence - budget - 1u, budget);
}

void Lufia2EquipmentInventoryStepHook(CpuState *cpu, uint32_t entry) {
    const EquipmentInventoryPhase *phase = NULL;
    for (unsigned index = 0u; index < 4u; ++index)
        if (equipment_inventory_phases[index].entry == entry)
            phase = equipment_inventory_phases + index;
    if (!phase || !EquipmentInventoryClockSupported(cpu, phase))
        return;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = entry & 0xff0000u;
    clock.count = phase->count;
    FixedSpanOpcode timing[5];
    for (unsigned index = 0u; index < clock.count; ++index)
        timing[index] = phase->timing[index];
    if (entry == 0x82bd70u && cpu->X >= EQUIPMENT_INVENTORY_PAGE_REMAINING)
        ++timing[2].cycles;
    clock.timing = timing;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = phase->run(&memory, &state);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    if (phase->branch_target && (uint16_t)result.pc == phase->branch_target)
        ++timing[clock.count - 1u].cycles;
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_ITEM_RECORD_STEPS)
#include "lufia2/item_record_steps.h"

static const FixedSpanOpcode item_read_begin[] = {
    {0xf194u, 1u, 3u, 1u},
    {0xf195u, 2u, 3u, 0u},
    {0xf197u, 2u, 3u, 0u},
};

static const FixedSpanOpcode item_read_finish[] = {
    {0xf19du, 3u, 5u, 2u},
    {0xf1a0u, 1u, 3u, 1u},
    {0xf1a1u, 2u, 2u, 0u},
    {0xf1a3u, 1u, 3u, 1u},
    {0xf1a4u, 1u, 4u, 1u},
    {0xf1a5u, 3u, 5u, 1u},
    {0xf1a8u, 1u, 4u, 1u},
    {0xf1a9u, 1u, 4u, 1u},
};

static bool ItemReadClockSupported(const CpuState *cpu, uint32_t entry) {
    if ((entry != 0x81f194u && entry != 0x81f19du) || cpu->S < 0x1f10u)
        return false;
    const bool begin = entry == 0x81f194u;
    const uint8_t bank = cpu->DB & 0x7fu;
    if (cpu->D || cpu->_flag_D || cpu->x_flag ||
        cpu->m_flag != (begin ? 0u : 1u) ||
        (bank >= 0x40u && cpu->DB != 0x7eu))
        return false;
    if (!begin && (!cpu->ram ||
        !(cpu->ram[0x0a0au] & 0x80u)))
        return false;
    const unsigned fetch = cpu_region_speed(entry);
    const unsigned master = begin ? 5u * fetch + 26u
        : 13u * fetch + cpu_region_speed(0x968000u) + 110u;
    const unsigned budget = master + 40u;
    if (!g_snes || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget)
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    if (refresh_phase >= 1364u || (refresh_clock && refresh_clock != cpu->master_cycles))
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u ? 1024u : 1364u;
    return budget < fence && Lufia2BridgeTimedStepWindowSupported(
        cpu, entry, 0x1ffcu, true, fence - budget - 1u, budget);
}

void Lufia2ItemRecordStepHook(CpuState *cpu, uint32_t entry) {
    if (!ItemReadClockSupported(cpu, entry))
        return;
    const bool begin = entry == 0x81f194u;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = entry & 0xff0000u;
    clock.timing = begin ? item_read_begin : item_read_finish;
    clock.count = begin ? 3u : 8u;
    const Lufia2Memory memory = {
        FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = begin
        ? Lufia2ItemBeginRecordRead(&memory, &state)
        : Lufia2ItemFinishRecordRead(&memory, &state);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif
