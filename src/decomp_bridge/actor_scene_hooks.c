#include "actor_scene_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/actor.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"

extern Snes *g_snes;

enum { ACTOR_FINE_CLOCK_BUDGET = 600u };

bool Lufia2ActorFinePositionHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x83a746u && hook == Lufia2ActorFinePositionHook;
}

typedef struct ActorFineClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[22];
} ActorFineClock;

static uint8_t ActorFineRead(void *context, uint32_t address) {
    ActorFineClock *clock = context;
    const bool actor_slot = clock->span.index == 0u;
    const uint8_t value = FixedSpanRead(&clock->span, address);
    if (actor_slot) {
        assert(address == 0xa7u);
        clock->timing[2].cycles = (uint8_t)(4u + (value >= 0x46u));
        clock->timing[11].cycles = (uint8_t)(4u + (value >= 0x1eu));
    }
    return value;
}

static void ActorFineWrite(void *context, uint32_t address, uint8_t value) {
    ActorFineClock *clock = context;
    FixedSpanWrite(&clock->span, address, value);
}

static bool ActorFineClockSupported(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x83a746u || cpu->m_flag != 1u || cpu->x_flag != 1u ||
        cpu->DB != 0x83u || cpu->X > 0xffu || cpu->Y > 0xffu || cpu->D || cpu->_flag_D ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 3u) ||
        cpu->S < 0x1f10u || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - ACTOR_FINE_CLOCK_BUDGET)
        return false;
    if (!g_snes)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false,
            fence - ACTOR_FINE_CLOCK_BUDGET - 1u, ACTOR_FINE_CLOCK_BUDGET))
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    return refresh_phase < 1364u &&
        (!refresh_clock || refresh_clock == cpu->master_cycles) &&
        Lufia2DecompFrameRangeAllows(entry, 0x83a76cu, Lufia2ActorFinePositionHookOwned);
}

void Lufia2ActorFinePositionHook(CpuState *cpu, uint32_t entry) {
    if (!ActorFineClockSupported(cpu, entry))
        return;
    ActorFineClock clock = {0};
    static const FixedSpanOpcode timing[] = {
        {0xa746u, 2u, 3u, 1u}, {0xa748u, 1u, 2u, 0u},
        {0xa749u, 3u, 4u, 1u}, {0xa74cu, 2u, 3u, 0u},
        {0xa74eu, 1u, 2u, 0u}, {0xa74fu, 1u, 2u, 0u},
        {0xa750u, 1u, 2u, 0u}, {0xa751u, 1u, 2u, 0u},
        {0xa752u, 1u, 4u, 2u}, {0xa753u, 2u, 3u, 0u},
        {0xa755u, 1u, 2u, 0u}, {0xa756u, 3u, 4u, 1u},
        {0xa759u, 2u, 3u, 0u}, {0xa75bu, 1u, 2u, 0u},
        {0xa75cu, 1u, 2u, 0u}, {0xa75du, 1u, 2u, 0u},
        {0xa75eu, 1u, 2u, 0u}, {0xa75fu, 2u, 3u, 1u},
        {0xa761u, 4u, 6u, 2u}, {0xa765u, 1u, 5u, 2u},
        {0xa766u, 4u, 6u, 2u}, {0xa76au, 2u, 3u, 0u}
    };
    for (unsigned i = 0u; i < 22u; ++i)
        clock.timing[i] = timing[i];
    clock.span.cpu = cpu;
    clock.span.bank = 0x830000u;
    clock.span.timing = clock.timing;
    clock.span.count = 22u;
    const Lufia2Memory memory = {ActorFineRead, ActorFineWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ActorSyncFinePosition(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == 22u && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(22u, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(0x83a76cu);
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_MAP_CLOCK) || defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_TRAVERSAL)
#include "actor_record_offsets_clock.h"

static const FixedSpanOpcode actor_record_offset_timing[] = {
    {0xab4fu, 2u, 3u, 1u}, {0xab51u, 2u, 3u, 1u},
    {0xab53u, 1u, 2u, 0u}, {0xab54u, 2u, 3u, 1u},
    {0xab56u, 2u, 3u, 1u}, {0xab58u, 2u, 3u, 1u},
    {0xab5au, 2u, 3u, 1u}, {0xab5cu, 2u, 3u, 1u},
    {0xab5eu, 2u, 3u, 1u}
};

const struct FixedSpanOpcode *Lufia2ActorRecordOffsetTiming(void) {
    return actor_record_offset_timing;
}

enum { ACTOR_RECORD_OFFSETS_CLOCK_RESERVE = 320u };

bool Lufia2DecompActorRecordOffsetsHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x83ab4fu && hook == Lufia2ActorRecordOffsetsHook;
}

bool Lufia2ActorRecordOffsetsHooksAllow(void) {
    return Lufia2DecompFrameRangeAllows(0x83ab4fu, 0x83ab61u,
        Lufia2DecompActorRecordOffsetsHookOwned);
}

/* Paired calls and the original RTL keep their existing retirement owners. */
void Lufia2ActorRecordOffsetsHook(CpuState *cpu, uint32_t entry) {
    if (cpu != &g_cpu || entry != 0x83ab4fu || cpu->m_flag != 1u ||
        cpu->D || cpu->_flag_D || cpu->S < 0x1f04u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        Lufia2DecompFramePairedCallReady(cpu, entry) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - ACTOR_RECORD_OFFSETS_CLOCK_RESERVE ||
        !g_snes || !g_snes->cart)
        return;
    const Cart *cart = g_snes->cart;
    if (cart->type != CART_LOROM || !cart->rom || cart->romSize < 0x1ab61u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (g_snes->vPos >= 262u ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false,
            fence - ACTOR_RECORD_OFFSETS_CLOCK_RESERVE - 1u,
            ACTOR_RECORD_OFFSETS_CLOCK_RESERVE))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles ||
        !Lufia2DecompFrameRangeAllows(entry, 0x83ab60u,
            Lufia2DecompActorRecordOffsetsHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, 0x83ab60u,
            Lufia2ActorRecordOffsetsHook) < 9u)
        return;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u,
        .timing = actor_record_offset_timing, .count = 9u};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2ActorSetRecordOffsets(&memory, &state);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x83ab60u);
    (void)result;
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == 9u && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(9u, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(0x83ab60u);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SCENE_PRESENTATION_STEPS)
#include "lufia2/actor_scene_presentation_steps.h"

_Static_assert(LUFIA2_ACTOR_SCENE_PRESENTATION_MAX_OPCODES <= 32u,
               "Scene presentation progress mask");

bool Lufia2ActorScenePresentationHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2ActorScenePresentationHook &&
           (pc == 0x83a87cu || pc == 0x83a89au || pc == 0x83a8deu || pc == 0x83a90au ||
            pc == 0x83a96fu);
}

static unsigned PlanScenePresentationStep(const CpuState *cpu, uint32_t entry,
                                          FixedSpanOpcode *plan, uint32_t *next) {
    unsigned count = 0u, slot = cpu->ram[0xa7u];
#define SCENE_PRESENTATION_OPCODE(pc, fetched, cycles, data)                           \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x83a87cu) {
        SCENE_PRESENTATION_OPCODE(0xa87cu, 2u, 3u, 1u);
        SCENE_PRESENTATION_OPCODE(0xa87eu, 2u, 2u, 0u);
        SCENE_PRESENTATION_OPCODE(0xa880u, 2u, slot >= 5u ? 3u : 2u, 0u);
        if (slot < 5u) {
            SCENE_PRESENTATION_OPCODE(0xa882u, 1u, 2u, 0u);
            SCENE_PRESENTATION_OPCODE(0xa883u, 4u, 5u, 1u);
            SCENE_PRESENTATION_OPCODE(0xa887u, 1u, 2u, 0u);
            SCENE_PRESENTATION_OPCODE(0xa888u, 2u, 3u, 0u);
        } else {
            const bool random = !(cpu->ram[0x9a7u] & 1u);
            SCENE_PRESENTATION_OPCODE(0xa88au, 3u, 4u, 1u);
            SCENE_PRESENTATION_OPCODE(0xa88du, 2u, 2u, 0u);
            SCENE_PRESENTATION_OPCODE(0xa88fu, 2u, random ? 3u : 2u, 0u);
            if (random) {
                SCENE_PRESENTATION_OPCODE(0xa894u, 2u, 2u, 0u);
                *next = 0x83a896u;
                return count;
            }
            SCENE_PRESENTATION_OPCODE(0xa891u, 1u, 2u, 0u);
            SCENE_PRESENTATION_OPCODE(0xa892u, 2u, 3u, 0u);
        }
    }
    if (entry == 0x83a87cu || entry == 0x83a89au) {
        SCENE_PRESENTATION_OPCODE(0xa89au, 1u, 2u, 0u);
        SCENE_PRESENTATION_OPCODE(0xa89bu, 4u, 5u, 1u);
        *next = 0x83a89fu;
        return count;
    }
    if (entry == 0x83a8deu) {
        const unsigned record = cpu->ram[0x5fau + slot];
        SCENE_PRESENTATION_OPCODE(0xa8deu, 2u, 3u, 1u);
        SCENE_PRESENTATION_OPCODE(0xa8e0u, 1u, 2u, 0u);
        SCENE_PRESENTATION_OPCODE(0xa8e1u, 3u, slot >= 6u ? 5u : 4u, 1u);
        SCENE_PRESENTATION_OPCODE(0xa8e4u, 2u, 2u, 0u);
        SCENE_PRESENTATION_OPCODE(0xa8e6u, 2u, record >= 0x70u ? 3u : 2u, 0u);
        if (record >= 0x70u) {
            *next = 0x83a92cu;
            return count;
        }
        SCENE_PRESENTATION_OPCODE(0xa8e8u, 2u, 2u, 0u);
        SCENE_PRESENTATION_OPCODE(0xa8eau, 2u, record < 0x10u ? 3u : 2u, 0u);
        if (record < 0x10u) {
            *next = 0x83a96bu;
            return count;
        }
        SCENE_PRESENTATION_OPCODE(0xa8ecu, 2u, 2u, 0u);
        SCENE_PRESENTATION_OPCODE(0xa8eeu, 2u, record >= 0x50u ? 3u : 2u, 0u);
        if (record < 0x50u) {
            const unsigned index = record - 0x10u;
            const bool matches = cpu->ram[0x85eu + index] == cpu->ram[0x5acu];
            SCENE_PRESENTATION_OPCODE(0xa8f0u, 1u, 2u, 0u);
            SCENE_PRESENTATION_OPCODE(0xa8f1u, 2u, 2u, 0u);
            SCENE_PRESENTATION_OPCODE(0xa8f3u, 1u, 2u, 0u);
            SCENE_PRESENTATION_OPCODE(0xa8f4u, 3u, 4u, 1u);
            SCENE_PRESENTATION_OPCODE(0xa8f7u, 3u, 4u, 1u);
            SCENE_PRESENTATION_OPCODE(0xa8fau, 2u, matches ? 2u : 3u, 0u);
            if (!matches) {
                *next = 0x83a96bu;
                return count;
            }
            SCENE_PRESENTATION_OPCODE(0xa8fcu, 3u, 4u, 1u);
            SCENE_PRESENTATION_OPCODE(0xa8ffu, 2u, 3u, 0u);
        } else {
            SCENE_PRESENTATION_OPCODE(0xa901u, 1u, 2u, 0u);
            SCENE_PRESENTATION_OPCODE(0xa902u, 2u, 2u, 0u);
        }
        SCENE_PRESENTATION_OPCODE(0xa904u, 2u, 3u, 0u);
        *next = 0x83a906u;
        return count;
    }
    if (entry == 0x83a90au) {
        SCENE_PRESENTATION_OPCODE(0xa90au, 2u, 4u, 2u);
        for (unsigned field = 0u; field < 4u; ++field) {
            SCENE_PRESENTATION_OPCODE(0xa90cu + field * 8u, 4u, 5u, 1u);
            SCENE_PRESENTATION_OPCODE(0xa910u + field * 8u, 4u, 5u, 1u);
        }
        *next = 0x83a92cu;
        return count;
    }
    SCENE_PRESENTATION_OPCODE(0xa96fu, 2u, 3u, 0u);
    SCENE_PRESENTATION_OPCODE(0xa971u, 2u, 3u, 1u);
    SCENE_PRESENTATION_OPCODE(0xa973u, 1u, 2u, 0u);
    SCENE_PRESENTATION_OPCODE(0xa974u, 2u, slot ? 2u : 3u, 0u);
    if (slot)
        SCENE_PRESENTATION_OPCODE(0xa976u, 3u, 4u, 0u);
    *next = slot ? 0x83a83bu : 0x83a979u;
#undef SCENE_PRESENTATION_OPCODE
    return count;
}

void Lufia2ActorScenePresentationHook(CpuState *cpu, uint32_t entry) {
    const unsigned reserve = 512u;
    const bool copying = entry == 0x83a90au;
    const bool restoring = entry == 0x83a96fu;
    if (!Lufia2ActorScenePresentationHookOwned(entry, Lufia2ActorScenePresentationHook) ||
        cpu != &g_cpu || !cpu->ram || cpu->PB != 0x83u || cpu->m_flag != 1u ||
        cpu->x_flag > 1u || (!restoring && cpu->x_flag != !copying) || cpu->D ||
        cpu->_flag_D || (cpu->DB & 0x7fu) >= 0x40u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, false))
        return;
    const unsigned slot = copying ? cpu->ram[0xa7u] | (unsigned)cpu->ram[0xa8u] << 8
                          : entry == 0x83a89au ? cpu->X
                                               : cpu->ram[0xa7u];
    if (slot >= 40u)
        return;
    uint32_t fence = entry == 0x83a89au   ? 0x83a89fu
                     : entry == 0x83a8deu ? 0x83a906u
                     : copying            ? 0x83a92cu
                                          : 0x83a979u;
    bool store_delay = false;
    if (entry == 0x83a87cu) {
        store_delay = slot < 5u || (cpu->ram[0x9a7u] & 1u);
        fence = slot < 5u ? 0x83a88au : store_delay ? 0x83a894u : 0x83a896u;
    }
    if (!Lufia2DecompFrameRangeAllows(entry, fence, Lufia2ActorScenePresentationHookOwned) ||
        (store_delay && !Lufia2DecompFrameRangeAllows(0x83a89au, 0x83a89fu,
                                                      Lufia2ActorScenePresentationHookOwned)))
        return;
    FixedSpanOpcode timing[LUFIA2_ACTOR_SCENE_PRESENTATION_MAX_OPCODES];
    uint32_t next;
    const unsigned count = PlanScenePresentationStep(cpu, entry, timing, &next);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, fence,
                                         Lufia2ActorScenePresentationHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned fetched = fence - entry < 32u ? fence - entry : 32u;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, fetched, &fetch);
    FixedSpanClock clock = {.cpu = cpu,
                            .bank = 0x830000u,
                            .timing = timing,
                            .count = count,
                            .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result =
        Lufia2ActorScenePresentationStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SCENE_VALUE_STEPS)
#include "lufia2/actor_scene_value_steps.h"

_Static_assert(LUFIA2_ACTOR_SCENE_VALUE_MAX_OPCODES <= 32u,
               "Scene value progress mask");

bool Lufia2ActorSceneValueHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x83a92cu || pc == 0x83a961u) && hook == Lufia2ActorSceneValueHook;
}

static unsigned PlanSceneValueStep(const CpuState *cpu, uint32_t entry,
                                   FixedSpanOpcode *plan, uint32_t *next) {
    unsigned count = 0u;
#define SCENE_VALUE_OPCODE(pc, fetched, cycles, data)                                  \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x83a92cu) {
        const bool window = (cpu->ram[0x9a7u] & 1u) != 0u;
        const unsigned sprite = cpu->ram[0x5d2u + cpu->X];
        const unsigned attribute = cpu->ram[0x1212u];
        SCENE_VALUE_OPCODE(0xa92cu, 3u, 4u, 1u);
        SCENE_VALUE_OPCODE(0xa92fu, 2u, 2u, 0u);
        SCENE_VALUE_OPCODE(0xa931u, 2u, window ? 2u : 3u, 0u);
        if (window) {
            SCENE_VALUE_OPCODE(0xa933u, 3u, 4u, 1u);
            SCENE_VALUE_OPCODE(0xa936u, 2u, 2u, 0u);
            SCENE_VALUE_OPCODE(0xa938u, 2u, sprite == 0xfdu ? 3u : 2u, 0u);
            if (sprite == 0xfdu) {
                *next = 0x83a96bu;
                return count;
            }
            SCENE_VALUE_OPCODE(0xa93au, 2u, 2u, 0u);
            SCENE_VALUE_OPCODE(0xa93cu, 2u, sprite >= 0x80u ? 3u : 2u, 0u);
            if (sprite < 0x80u) {
                SCENE_VALUE_OPCODE(0xa93eu, 2u, 2u, 0u);
                SCENE_VALUE_OPCODE(0xa940u, 2u, sprite < 0x0au ? 3u : 2u, 0u);
                if (sprite >= 0x0au) {
                    SCENE_VALUE_OPCODE(0xa942u, 2u, 2u, 0u);
                    SCENE_VALUE_OPCODE(0xa944u, 2u, 3u, 0u);
                    goto store;
                }
            }
        }
        SCENE_VALUE_OPCODE(0xa946u, 4u, 5u, 1u);
        SCENE_VALUE_OPCODE(0xa94au, 2u, attribute ? 3u : 2u, 0u);
        if (attribute)
            goto store;
        SCENE_VALUE_OPCODE(0xa94cu, 1u, 2u, 0u);
        SCENE_VALUE_OPCODE(0xa94du, 3u, 4u, 1u);
        SCENE_VALUE_OPCODE(0xa950u, 1u, 2u, 0u);
        SCENE_VALUE_OPCODE(0xa951u, 2u, 2u, 0u);
        SCENE_VALUE_OPCODE(0xa953u, 2u, sprite < 0x80u ? 3u : 2u, 0u);
        if (sprite < 0x80u) {
            *next = 0x83a95eu;
            return count;
        }
        SCENE_VALUE_OPCODE(0xa955u, 1u, 2u, 0u);
        SCENE_VALUE_OPCODE(0xa956u, 4u, 5u, 1u);
        SCENE_VALUE_OPCODE(0xa95au, 2u, cpu->x_flag ? 3u : 4u, cpu->x_flag ? 1u : 2u);
        SCENE_VALUE_OPCODE(0xa95cu, 2u, 3u, 0u);
    } else {
        SCENE_VALUE_OPCODE(0xa961u, 2u, cpu->_flag_C ? 2u : 3u, 0u);
        if (cpu->_flag_C) {
            SCENE_VALUE_OPCODE(0xa963u, 2u, 2u, 0u);
            SCENE_VALUE_OPCODE(0xa965u, 2u, 3u, 0u);
        } else {
            SCENE_VALUE_OPCODE(0xa967u, 1u, 2u, 0u);
        }
    }
store:
    SCENE_VALUE_OPCODE(0xa968u, 3u, cpu->x_flag ? 5u : 6u, 1u);
    *next = 0x83a96bu;
#undef SCENE_VALUE_OPCODE
    return count;
}

void Lufia2ActorSceneValueHook(CpuState *cpu, uint32_t entry) {
    const unsigned reserve = 640u;
    if (!Lufia2ActorSceneValueHookOwned(entry, Lufia2ActorSceneValueHook) || cpu != &g_cpu ||
        !cpu->ram || cpu->PB != 0x83u || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        cpu->D || cpu->_flag_D || cpu->X >= 40u || (cpu->DB & 0x7fu) >= 0x40u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, false))
        return;
    uint32_t fence = 0x83a96bu;
    bool store = false;
    if (entry == 0x83a92cu) {
        const bool window = (cpu->ram[0x9a7u] & 1u) != 0u;
        const unsigned sprite = cpu->ram[0x5d2u + cpu->X];
        const unsigned attribute = cpu->ram[0x1212u];
        const bool omit = window && sprite == 0xfdu;
        const bool forced = window && sprite >= 0x0au && sprite < 0x80u;
        const bool table = !omit && !forced && !attribute && sprite >= 0x80u;
        if (table) {
            const unsigned slot =
                cpu->ram[0xa7u] | (cpu->x_flag ? 0u : (unsigned)cpu->ram[0xa8u] << 8);
            if (slot >= 40u || g_snes->cart->romSize <= 0x27f6b5u + sprite - 0x80u)
                return;
        }
        store = !omit && (forced || attribute || table);
        fence = omit        ? 0x83a93au
                : forced    ? 0x83a946u
                : attribute ? 0x83a94cu
                            : 0x83a95eu;
    }
    if (!Lufia2DecompFrameRangeAllows(entry, fence, Lufia2ActorSceneValueHookOwned) ||
        (store &&
         !Lufia2DecompFrameRangeAllows(0x83a968u, 0x83a96bu, Lufia2ActorSceneValueHookOwned)))
        return;
    FixedSpanOpcode timing[LUFIA2_ACTOR_SCENE_VALUE_MAX_OPCODES];
    uint32_t next;
    const unsigned count = PlanSceneValueStep(cpu, entry, timing, &next);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, fence, Lufia2ActorSceneValueHook) <
        count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned fetched = fence - entry < 32u ? fence - entry : 32u;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, fetched, &fetch);
    FixedSpanClock clock = {.cpu = cpu,
                            .bank = 0x830000u,
                            .timing = timing,
                            .count = count,
                            .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result =
        Lufia2ActorSceneValueStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_PHASES)
enum { ACTOR_SLOT_PHASE_CLOCK_RESERVE = 512u, ACTOR_SLOT_PHASE_MAX_OPCODES = 15u };
enum { ACTOR_SLOT_CHILD_RETURN_CLOCK_RESERVE = 192u };

bool Lufia2DecompActorSlotPhaseHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_BOUNDARIES)
        pc == 0x83bb93u || pc == 0x83bbdau ||
#endif
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_TRAVERSAL)
        pc == 0x83bba1u ||
#endif
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_CHILD_RETURN)
        pc == 0x83bbcfu ||
#endif
        pc == 0x83bba5u || pc == 0x83bbd1u) &&
        hook == Lufia2ActorSlotPhaseHook;
}

static unsigned PlanActorSlotPhaseClocksForSlot(const CpuState *cpu, uint32_t entry,
    unsigned slot, FixedSpanOpcode *plan, uint32_t *landing) {
    unsigned count = 0u;
#define SLOT_OPCODE(pc, fetched, cycles, data) \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_BOUNDARIES)
    if (entry == 0x83bb93u || entry == 0x83bbdau) {
        const bool begin = entry == 0x83bb93u;
        const bool signaled = cpu->ram[0x1d0feu] != 0u;
        const unsigned first = begin ? 0xbb93u : 0xbbdau;
        SLOT_OPCODE(first, 4u, 5u, 1u);
        SLOT_OPCODE(first + 4u, 2u, signaled ? 2u : 3u, 0u);
        if (signaled) {
            SLOT_OPCODE(first + 6u, 2u, 2u, 0u);
            SLOT_OPCODE(first + 8u, 4u, 5u, 1u);
        }
        if (begin) {
            SLOT_OPCODE(0xbb9fu, 2u, 3u, 1u);
            *landing = 0x83bba1u;
        } else {
            const bool inactive = cpu->ram[0x09a1u] == 0xffu;
            SLOT_OPCODE(0xbbe6u, 3u, 4u, 1u);
            SLOT_OPCODE(0xbbe9u, 2u, 2u, 0u);
            SLOT_OPCODE(0xbbebu, 2u, inactive ? 3u : 2u, 0u);
            if (!inactive) {
                SLOT_OPCODE(0xbbedu, 2u, 2u, 0u);
                SLOT_OPCODE(0xbbefu, 3u, 6u, 2u);
            }
            *landing = 0x83bbf2u;
        }
        return count;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_CHILD_RETURN)
    if (entry == 0x83bbcfu) {
        SLOT_OPCODE(0xbbcfu, 2u, 3u, 0u);
        entry = 0x83bbd1u;
    }
#endif
    if (entry == 0x83bbd1u) {
        SLOT_OPCODE(0xbbd1u, 2u, 3u, 1u);
        SLOT_OPCODE(0xbbd3u, 1u, 2u, 0u);
        SLOT_OPCODE(0xbbd4u, 2u, 3u, 1u);
        SLOT_OPCODE(0xbbd6u, 2u, 2u, 0u);
        SLOT_OPCODE(0xbbd8u, 2u, slot == 39u ? 2u : 3u, 0u);
        *landing = slot == 39u ? 0x83bbdau : 0x83bba1u;
        return count;
    }
    const uint8_t state = cpu->ram[0x0622u + slot];
    SLOT_OPCODE(0xbba5u, 2u, cpu->x_flag ? 3u : 4u, cpu->x_flag ? 1u : 2u);
    SLOT_OPCODE(0xbba7u, 3u, 4u, 1u);
    SLOT_OPCODE(0xbbaau, 2u, 2u, 0u);
    SLOT_OPCODE(0xbbacu, 2u, state & 4u ? 3u : 2u, 0u);
    if (state & 4u) {
        *landing = 0x83bbd1u;
        return count;
    }
    SLOT_OPCODE(0xbbaeu, 2u, 2u, 0u);
    SLOT_OPCODE(0xbbb0u, 2u, state & 0x18u ? 3u : 2u, 0u);
    if (!(state & 0x18u)) {
        SLOT_OPCODE(0xbbb2u, 2u, 2u, 0u);
        SLOT_OPCODE(0xbbb4u, 2u, state & 1u ? 3u : 2u, 0u);
        if (state & 1u) {
            *landing = 0x83bbccu;
            return count;
        }
        SLOT_OPCODE(0xbbb6u, 1u, 2u, 0u);
        SLOT_OPCODE(0xbbb7u, 2u, slot ? 3u : 2u, 0u);
        if (!slot) {
            *landing = 0x83bbb9u;
            return count;
        }
    }
    const bool blocked = (cpu->ram[0x1d0a1u] & 0x2cu) != 0u;
    SLOT_OPCODE(0xbbbeu, 4u, 5u, 1u);
    SLOT_OPCODE(0xbbc2u, 2u, 2u, 0u);
    SLOT_OPCODE(0xbbc4u, 2u, blocked ? 2u : 3u, 0u);
    if (blocked) {
        SLOT_OPCODE(0xbbc6u, 1u, 2u, 0u);
        SLOT_OPCODE(0xbbc7u, 2u, slot ? 3u : 2u, 0u);
    }
#undef SLOT_OPCODE
    *landing = blocked && slot ? 0x83bbccu : 0x83bbc9u;
    return count;
}

static bool ActorSlotPhaseClockSupportedWindow(const CpuState *cpu, uint32_t entry,
    unsigned reserve) {
    const bool boundary =
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_BOUNDARIES)
        entry == 0x83bb93u || entry == 0x83bbdau;
#else
        false;
#endif
    if ((
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_BOUNDARIES)
        entry != 0x83bb93u && entry != 0x83bbdau &&
#endif
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_TRAVERSAL)
        entry != 0x83bba1u &&
#endif
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_CHILD_RETURN)
        entry != 0x83bbcfu &&
#endif
        entry != 0x83bba5u && entry != 0x83bbd1u) || cpu != &g_cpu ||
        !cpu->ram || cpu->emulation || cpu->_flag_D || cpu->D ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->m_flag != 1u ||
        cpu->x_flag > 1u || (entry == 0x83bba1u && cpu->x_flag != 1u) ||
        (!boundary && (cpu->ram[0xa7u] >= 40u ||
            (!cpu->x_flag && cpu->ram[0xa8u]))) || g_interp_bridge_pc_hook ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u && cpu->host_return_valid != 3u) ||
        !g_snes || !g_snes->dma || !Lufia2DecompFrameReturnCpuReady() || !g_snes->apu ||
        !g_snes->cart || !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize <= (boundary ? 0x1bbf2u : 0x1bbdau) || g_snes->vPos >= 262u ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu,
            false, 1363u, reserve) ||
        g_snes->dma->hdmaPendingInit)
        return false;
    if (!g_snes->hdmaBeamOff &&
        ((entry != 0x83bba1u && entry != 0x83bba5u && entry != 0x83bbcfu &&
          entry != 0x83bbd1u) ||
         Lufia2BridgeHdmaMayTransfer()))
        return false;
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    if ((end_line - g_snes->vPos) * 1364u - g_snes->hPos < reserve)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_TRAVERSAL)
enum { ACTOR_SLOT_TRAVERSAL_MAX_OPCODES = 39u * 20u + 11u + ACTOR_SLOT_PHASE_MAX_OPCODES };

typedef struct ActorSlotTraversalPlan {
    FixedSpanOpcode opcodes[ACTOR_SLOT_TRAVERSAL_MAX_OPCODES];
    unsigned count;
    unsigned slots;
    uint32_t landing;
} ActorSlotTraversalPlan;

static bool PlanActorSlotTraversal(const CpuState *cpu, unsigned budget,
    ActorSlotTraversalPlan *plan) {
    plan->count = 0u;
    plan->slots = 0u;
    plan->landing = 0x83bba1u;
    for (unsigned slot = cpu->ram[0xa7u]; slot < 40u; ++slot) {
        FixedSpanOpcode timing[11u + ACTOR_SLOT_PHASE_MAX_OPCODES + 5u];
        timing[0] = (FixedSpanOpcode){0xbba1u, 4u, 8u, 3u};
        memcpy(timing + 1u, actor_record_offset_timing, sizeof actor_record_offset_timing);
        timing[10] = (FixedSpanOpcode){0xab60u, 1u, 6u, 3u};
        unsigned count = 11u;
        uint32_t landing;
        count += PlanActorSlotPhaseClocksForSlot(cpu, 0x83bba5u, slot,
            timing + count, &landing);
        if (landing == 0x83bbd1u)
            count += PlanActorSlotPhaseClocksForSlot(cpu, landing, slot,
                timing + count, &landing);
        if (count > budget - plan->count ||
            count > ACTOR_SLOT_TRAVERSAL_MAX_OPCODES - plan->count)
            break;
        memcpy(plan->opcodes + plan->count, timing, count * sizeof *timing);
        plan->count += count;
        ++plan->slots;
        plan->landing = landing;
        if (landing != 0x83bba1u)
            break;
    }
    return plan->slots != 0u;
}

static unsigned ActorSlotTraversalReserve(const ActorSlotTraversalPlan *plan) {
    unsigned master = 0u;
    for (unsigned opcode = 0u; opcode < plan->count; ++opcode) {
        const FixedSpanOpcode *timing = plan->opcodes + opcode;
        const unsigned bus = timing->fetched + timing->data_bytes;
        master += 8u * bus + 6u * (timing->cycles - bus);
    }
    return master + 80u * (master / 1284u + 2u);
}

typedef struct ActorSlotTraversalClock {
    FixedSpanClock span;
    const ActorSlotTraversalPlan *plan;
    unsigned offset;
    unsigned last_progress;
} ActorSlotTraversalClock;

static void PrepareActorSlotTraversalClock(ActorSlotTraversalClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index < clock->span.count || !clock->span.count)
            return;
        for (unsigned opcode = 0u, mask = clock->span.progress_mask;
             mask; ++opcode, mask >>= 1u)
            if (mask & 1u)
                clock->last_progress = clock->offset + opcode + 1u;
        clock->offset += clock->span.count;
        const unsigned remaining = clock->plan->count - clock->offset;
        clock->span = (FixedSpanClock){.cpu = clock->span.cpu, .bank = 0x830000u,
            .timing = clock->plan->opcodes + clock->offset,
            .count = remaining < 32u ? remaining : 32u};
    }
}

static uint8_t ActorSlotTraversalRead(void *context, uint32_t address) {
    ActorSlotTraversalClock *clock = context;
    PrepareActorSlotTraversalClock(clock);
    return FixedSpanRead(&clock->span, address);
}

static void ActorSlotTraversalWrite(void *context, uint32_t address, uint8_t value) {
    ActorSlotTraversalClock *clock = context;
    PrepareActorSlotTraversalClock(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static bool PrepareActorSlotTraversal(const CpuState *cpu, ActorSlotTraversalPlan *plan,
    unsigned *reserve) {
    const uint32_t entry = 0x83bba1u;
    if (!ActorSlotPhaseClockSupportedWindow(cpu, entry, 0u) ||
        !Lufia2ActorRecordOffsetsHooksAllow())
        return false;
    const unsigned budget = Lufia2DecompFrameOwnedSpanBudget(
        entry, 0x83bbdau, Lufia2ActorSlotPhaseHook);
    if (!budget || !PlanActorSlotTraversal(cpu, budget, plan))
        return false;
    *reserve = ActorSlotTraversalReserve(plan);
    return ActorSlotPhaseClockSupportedWindow(cpu, entry, *reserve);
}

static void ActorBridgeActorSlotTraversal(CpuState *cpu) {
    ActorSlotTraversalPlan plan;
    unsigned reserve;
    if (!PrepareActorSlotTraversal(cpu, &plan, &reserve))
        return;
    const uint64_t start = cpu->master_cycles;
    ActorSlotTraversalClock clock = {.span = {.cpu = cpu, .bank = 0x830000u,
        .timing = plan.opcodes, .count = plan.count < 32u ? plan.count : 32u},
        .plan = &plan};
    const Lufia2Memory memory = {
        ActorSlotTraversalRead, ActorSlotTraversalWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2ActorResumeSlotTraversal(&memory, &state, plan.slots);
    PrepareActorSlotTraversalClock(&clock);
    assert(clock.offset == plan.count && !clock.span.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == plan.landing);
    Lufia2BridgeStoreCpuState(cpu, &state);
    /* The original AB4F dispatch leaves its JSL return mode active. */
    cpu->host_return_valid = 3u;
    assert(cpu->master_cycles - start <= reserve);
    Lufia2DecompFrameReturnCompleteSpan(plan.count, clock.last_progress);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif

void Lufia2ActorSlotPhaseHook(CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_BOUNDARIES) && \
    (defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
     (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG))
    if (entry == 0x83bb93u || entry == 0x83bbdau)
        return;
#endif
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_TRAVERSAL)
    if (entry == 0x83bba1u) {
        ActorBridgeActorSlotTraversal(cpu);
        return;
    }
#endif
    unsigned reserve = entry == 0x83bbcfu
        ? ACTOR_SLOT_CHILD_RETURN_CLOCK_RESERVE : ACTOR_SLOT_PHASE_CLOCK_RESERVE;
    bool fetch_dispatch_opcode = false;
    if (!ActorSlotPhaseClockSupportedWindow(cpu, entry, reserve)) {
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_BOUNDARIES)
        if (entry != 0x83bb93u)
            return;
        /* The entry takes at most 17 CPU cycles and one WRAM refresh. */
        reserve = 17u * 8u + 40u;
        if (!ActorSlotPhaseClockSupportedWindow(cpu, entry, reserve))
            return;
        fetch_dispatch_opcode = true;
#else
        return;
#endif
    }
    FixedSpanOpcode timing[ACTOR_SLOT_PHASE_MAX_OPCODES];
    uint32_t landing;
    const unsigned count = PlanActorSlotPhaseClocksForSlot(
        cpu, entry, cpu->ram[0xa7u], timing, &landing);
    const uint32_t end =
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_BOUNDARIES)
        entry == 0x83bb93u ? 0x83bba1u : entry == 0x83bbdau ? 0x83bbf2u :
#endif
        entry == 0x83bba5u ? 0x83bbd1u : 0x83bbdau;
    unsigned budget;
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_CHILD_RETURN)
    if (entry == 0x83bbcfu || entry == 0x83bba5u) {
        if (!Lufia2DecompFrameRangeAllows(entry, end, Lufia2DecompActorSlotPhaseHookOwned))
            return;
        budget = Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2ActorSlotPhaseHook);
    } else
#endif
    {
        budget = Lufia2DecompFrameSpanBudget(entry, end, Lufia2ActorSlotPhaseHook);
    }
    if (budget < count)
        return;
    const uint64_t start = cpu->master_cycles;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u, .timing = timing, .count = count,
        .fetch_dispatch_opcode = fetch_dispatch_opcode};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_CHILD_RETURN)
    const Lufia2ExecutionResult result = entry == 0x83bbcfu
        ? Lufia2ActorAdvanceSlotAfterChildren(&memory, &state)
        : entry == 0x83bba5u
#else
    const Lufia2ExecutionResult result = entry == 0x83bba5u
#endif
        ? Lufia2ActorSelectSlotUpdate(&memory, &state)
#if defined(LUFIA2_HAVE_NATIVE_ACTOR_SLOT_BOUNDARIES)
        : entry == 0x83bb93u ? Lufia2ActorBeginSlotUpdates(&memory, &state)
        : entry == 0x83bbdau ? Lufia2ActorFinishSlotUpdates(&memory, &state)
#endif
        : Lufia2ActorAdvanceSlot(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == landing);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif
