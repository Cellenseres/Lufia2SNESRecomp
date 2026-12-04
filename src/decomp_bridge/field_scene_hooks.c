#include "field_scene_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "lufia2/actor.h"
#include "lufia2/field.h"
#include "lufia2/world_scene_returns.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_FIELD_FRAME_DECISION)
enum { FIELD_FRAME_MAX_OPCODES = 24u, FIELD_FRAME_CLOCK_RESERVE = 672u };

bool Lufia2DecompFieldFrameHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x838007u && hook == Lufia2FieldFramePrepareHook;
}

static unsigned PlanFieldFrameClocks(const uint8_t *ram, FixedSpanOpcode *plan) {
    unsigned count = 0u;
#define FRAME_OPCODE(pc, fetched, cycles, data) \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    const bool second_pad = ram[0x057cu] != 0u;
    FRAME_OPCODE(0x8007u, 2u, 2u, 0u);
    FRAME_OPCODE(0x8009u, 3u, 4u, 1u);
    FRAME_OPCODE(0x800cu, 3u, 4u, 1u);
    FRAME_OPCODE(0x800fu, 2u, second_pad ? 2u : 3u, 0u);
    if (second_pad) {
        const bool wait = (ram[0x49u] & 0x10u) != 0u;
        FRAME_OPCODE(0x8011u, 2u, 2u, 0u);
        FRAME_OPCODE(0x8013u, 2u, 3u, 1u);
        FRAME_OPCODE(0x8015u, 2u, wait ? 3u : 2u, 0u);
        if (wait)
            return count;
    }
    const bool blocked = (ram[0x0622u] & 0x80u) != 0u;
    FRAME_OPCODE(0x8017u, 3u, 4u, 1u);
    FRAME_OPCODE(0x801au, 2u, 2u, 0u);
    FRAME_OPCODE(0x801cu, 2u, blocked ? 3u : 2u, 0u);
    if (!blocked) {
        const bool requested = ram[0x05b7u] != 0u;
        FRAME_OPCODE(0x801eu, 3u, 4u, 1u);
        FRAME_OPCODE(0x8021u, 2u, requested ? 3u : 2u, 0u);
        if (!requested) {
            const bool reload = (ram[0x05b5u] & 0x80u) != 0u;
            FRAME_OPCODE(0x8023u, 2u, 2u, 0u);
            FRAME_OPCODE(0x8025u, 3u, 6u, 2u);
            FRAME_OPCODE(0x8028u, 2u, reload ? 2u : 3u, 0u);
            if (reload) {
                const bool transition = (ram[0x05b3u] & 8u) != 0u;
                FRAME_OPCODE(0x802au, 3u, 4u, 1u);
                FRAME_OPCODE(0x802du, 2u, 2u, 0u);
                FRAME_OPCODE(0x802fu, 2u, transition ? 2u : 3u, 0u);
                if (transition)
                    return count;
                const bool map = (ram[0x05b5u] & 8u) != 0u;
                FRAME_OPCODE(0x8036u, 2u, 2u, 0u);
                FRAME_OPCODE(0x8038u, 3u, 6u, 2u);
                FRAME_OPCODE(0x803bu, 2u, map ? 2u : 3u, 0u);
                if (map)
                    return count;
            }
        }
    }
    const bool scene = (ram[0x05b5u] & 0x20u) != 0u;
    FRAME_OPCODE(0x8062u, 2u, 2u, 0u);
    FRAME_OPCODE(0x8064u, 3u, 6u, 2u);
    FRAME_OPCODE(0x8067u, 2u, scene ? 2u : 3u, 0u);
#undef FRAME_OPCODE
    return count;
}

static bool FieldFrameClockSupported(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x838007u || cpu != &g_cpu || !cpu->ram || cpu->emulation ||
        cpu->D || cpu->_flag_D || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        cpu->m_flag != 1u || cpu->x_flag > 1u || cpu->S != 0x1fffu ||
        cpu->host_return_valid || g_interp_bridge_pc_hook ||
        !g_snes || !g_snes->dma || !g_snes->apu || !g_snes->cart ||
        !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize <= 0x18070u || g_snes->vPos >= 262u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - FIELD_FRAME_CLOCK_RESERVE ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu,
            false, 1363u, FIELD_FRAME_CLOCK_RESERVE) ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit)
        return false;
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    if ((end_line - g_snes->vPos) * 1364u - g_snes->hPos < FIELD_FRAME_CLOCK_RESERVE)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

void Lufia2FieldFramePrepareHook(CpuState *cpu, uint32_t entry) {
    if (!FieldFrameClockSupported(cpu, entry))
        return;
    FixedSpanOpcode timing[FIELD_FRAME_MAX_OPCODES];
    const unsigned count = PlanFieldFrameClocks(cpu->ram, timing);
    if (Lufia2DecompFrameSpanBudget(entry, 0x838070u, Lufia2FieldFramePrepareHook) < count)
        return;
    const uint64_t start = cpu->master_cycles;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u, .timing = timing, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldPrepareFrame(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= FIELD_FRAME_CLOCK_RESERVE);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_PHASES)
enum { FIELD_REGION_MAX_OPCODES = 19u };

bool Lufia2DecompFieldRegionHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x83823bu || pc == 0x83826bu || pc == 0x838285u) &&
        hook == Lufia2FieldRegionPhaseHook;
}

unsigned Lufia2PlanFieldRegionClocks(const CpuState *cpu, uint32_t entry,
    FixedSpanOpcode *plan) {
    unsigned count = 0u;
#define REGION_OPCODE(pc, fetched, cycles, data) \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x838285u) {
        const uint8_t value = (uint8_t)cpu->A;
        REGION_OPCODE(0x8285u, 2u, 2u, 0u);
        REGION_OPCODE(0x8287u, 2u, value == 0x0bu ? 2u : 3u, 0u);
        if (value == 0x0bu)
            return count;
        REGION_OPCODE(0x828eu, 2u, 2u, 0u);
        REGION_OPCODE(0x8290u, 2u, value == 0x0cu ? 2u : 3u, 0u);
        if (value == 0x0cu)
            return count;
        REGION_OPCODE(0x8297u, 2u, 2u, 0u);
        REGION_OPCODE(0x8299u, 2u, value == 0x0du ? 2u : 3u, 0u);
        return count;
    }
    const uint8_t actor = cpu->ram[0x0622u], control = cpu->ram[0x1d0a1u];
    if (entry == 0x83826bu) {
        REGION_OPCODE(0x826bu, 3u, 4u, 1u);
        REGION_OPCODE(0x826eu, 2u, 2u, 0u);
        REGION_OPCODE(0x8270u, 2u, actor & 1u ? 3u : 2u, 0u);
        if (actor & 1u)
            return count;
        REGION_OPCODE(0x8272u, 4u, 5u, 1u);
        REGION_OPCODE(0x8276u, 2u, 2u, 0u);
        REGION_OPCODE(0x8278u, 2u, control & 4u ? 3u : 2u, 0u);
        return count;
    }
    const bool enabled = (cpu->ram[0x05b5u] & 0x10u) != 0u;
    REGION_OPCODE(0x823bu, 3u, 4u, 1u);
    REGION_OPCODE(0x823eu, 2u, 2u, 0u);
    REGION_OPCODE(0x8240u, 2u, enabled ? 2u : 3u, 0u);
    if (!enabled)
        return count;
    REGION_OPCODE(0x8242u, 3u, 4u, 1u);
    REGION_OPCODE(0x8245u, 2u, 2u, 0u);
    REGION_OPCODE(0x8247u, 2u, actor & 0x80u ? 3u : 2u, 0u);
    if (actor & 0x80u)
        return count;
    REGION_OPCODE(0x8249u, 4u, 5u, 1u);
    REGION_OPCODE(0x824du, 2u, 2u, 0u);
    REGION_OPCODE(0x824fu, 2u, control & 8u ? 3u : 2u, 0u);
    if (control & 8u)
        return count;
    REGION_OPCODE(0x8251u, 2u, 2u, 0u);
    REGION_OPCODE(0x8253u, 3u, 6u, 2u);
    REGION_OPCODE(0x8256u, 3u, 4u, 1u);
    REGION_OPCODE(0x8259u, 2u, 3u, 1u);
    REGION_OPCODE(0x825bu, 3u, 4u, 1u);
    REGION_OPCODE(0x825eu, 2u, 3u, 1u);
    REGION_OPCODE(0x8260u, 1u, 3u, 1u);
    REGION_OPCODE(0x8261u, 2u, 2u, 0u);
    REGION_OPCODE(0x8263u, 1u, 3u, 1u);
    REGION_OPCODE(0x8264u, 1u, 4u, 1u);
#undef REGION_OPCODE
    return count;
}

static bool FieldRegionClockSupported(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x83823bu && entry != 0x83826bu && entry != 0x838285u)
        return false;
    const unsigned reserve = entry == 0x83823bu ? 576u : 256u;
    const uint8_t bank = entry == 0x83826bu ? 0x7eu : 0x83u;
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x83u || cpu->DB != bank || cpu->m_flag != 1u || cpu->x_flag ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u && cpu->host_return_valid != 3u) ||
        cpu->S < 0x1f20u || cpu->S > 0x1ffcu || g_interp_bridge_pc_hook ||
        !g_snes || !g_snes->dma || !g_snes->apu || !g_snes->cart ||
        !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize <= 0x1829eu || g_snes->vPos >= 262u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false, 1363u, reserve) ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit)
        return false;
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    if ((end_line - g_snes->vPos) * 1364u - g_snes->hPos < reserve)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

void Lufia2FieldRegionPhaseHook(CpuState *cpu, uint32_t entry) {
    if (!FieldRegionClockSupported(cpu, entry))
        return;
    FixedSpanOpcode timing[FIELD_REGION_MAX_OPCODES];
    const unsigned count = Lufia2PlanFieldRegionClocks(cpu, entry, timing);
    const uint32_t end = entry == 0x83823bu ? 0x838265u
        : entry == 0x83826bu ? 0x83827au : 0x83829eu;
    if (Lufia2DecompFrameSpanBudget(entry, end, Lufia2FieldRegionPhaseHook) < count)
        return;
    const uint64_t start = cpu->master_cycles;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u, .timing = timing, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = entry == 0x83823bu
        ? Lufia2FieldPrepareRegionProbe(&memory, &state)
        : entry == 0x83826bu ? Lufia2FieldSelectRegionScript(&memory, &state)
        : Lufia2FieldSelectRegionScene(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= (entry == 0x83823bu ? 576u : 256u));
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_TRIGGER_FRONTS)
enum { FIELD_TRIGGER_FRONT_MAX_OPCODES = 20u };

bool Lufia2DecompFieldTriggerFrontHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x8381c6u || pc == 0x8381cfu || pc == 0x8381dbu || pc == 0x8381fau) &&
        hook == Lufia2FieldTriggerFrontHook;
}

static unsigned FieldTriggerFrontReserve(uint32_t entry) {
    return entry == 0x8381dbu ? 416u : entry == 0x8381fau ? 576u : 192u;
}

static unsigned PlanFieldTriggerFrontClocks(const CpuState *cpu, uint32_t entry,
    FixedSpanOpcode *plan) {
    unsigned count = 0u;
#define FRONT_OPCODE(pc, fetched, cycles, data) \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x8381c6u) {
        FRONT_OPCODE(0x81c6u, 1u, 3u, 1u);
        FRONT_OPCODE(0x81c7u, 2u, 3u, 0u);
        FRONT_OPCODE(0x81c9u, 2u, 3u, 0u);
        return count;
    }
    if (entry == 0x8381cfu) {
        const bool contact = (cpu->ram[0x09a7u] & 1u) != 0u;
        FRONT_OPCODE(0x81cfu, 3u, 4u, 1u);
        FRONT_OPCODE(0x81d2u, 2u, 2u, 0u);
        FRONT_OPCODE(0x81d4u, 2u, contact ? 2u : 3u, 0u);
        if (contact)
            FRONT_OPCODE(0x81d6u, 2u, 3u, 0u);
        return count;
    }
    const uint8_t control = cpu->ram[0x1d0a1u];
    if (entry == 0x8381dbu) {
        FRONT_OPCODE(0x81dbu, 2u, 3u, 0u);
        FRONT_OPCODE(0x81ddu, 2u, cpu->_flag_Z ? 2u : 3u, 0u);
        if (!cpu->_flag_Z)
            return count;
        FRONT_OPCODE(0x81dfu, 4u, 5u, 1u);
        FRONT_OPCODE(0x81e3u, 2u, 2u, 0u);
        FRONT_OPCODE(0x81e5u, 2u, control & 0x3cu ? 3u : 2u, 0u);
        if (control & 0x3cu)
            return count;
        FRONT_OPCODE(0x81e7u, 1u, 3u, 1u);
        FRONT_OPCODE(0x81e8u, 3u, 4u, 1u);
        FRONT_OPCODE(0x81ebu, 2u, 3u, 1u);
        FRONT_OPCODE(0x81edu, 3u, 4u, 1u);
        FRONT_OPCODE(0x81f0u, 2u, 3u, 1u);
        FRONT_OPCODE(0x81f2u, 2u, 2u, 0u);
        FRONT_OPCODE(0x81f4u, 1u, 3u, 1u);
        FRONT_OPCODE(0x81f5u, 1u, 4u, 1u);
        return count;
    }
    const uint8_t actor = cpu->ram[0x0622u];
    FRONT_OPCODE(0x81fau, 3u, 4u, 1u);
    FRONT_OPCODE(0x81fdu, 2u, 2u, 0u);
    FRONT_OPCODE(0x81ffu, 2u, actor & 0x40u ? 2u : 3u, 0u);
    if (!(actor & 0x40u))
        return count;
    FRONT_OPCODE(0x8201u, 2u, 2u, 0u);
    FRONT_OPCODE(0x8203u, 2u, actor & 0x80u ? 3u : 2u, 0u);
    if (actor & 0x80u)
        return count;
    FRONT_OPCODE(0x8205u, 4u, 5u, 1u);
    FRONT_OPCODE(0x8209u, 2u, 2u, 0u);
    FRONT_OPCODE(0x820bu, 2u, control & 4u ? 3u : 2u, 0u);
    if (!(control & 4u)) {
        FRONT_OPCODE(0x820du, 2u, 2u, 0u);
        FRONT_OPCODE(0x820fu, 2u, control & 0x38u ? 3u : 2u, 0u);
        if (control & 0x38u)
            return count;
        const bool busy = (cpu->ram[0x09a8u] & 8u) != 0u;
        FRONT_OPCODE(0x8211u, 3u, 4u, 1u);
        FRONT_OPCODE(0x8214u, 2u, 2u, 0u);
        FRONT_OPCODE(0x8216u, 2u, busy ? 3u : 2u, 0u);
        if (busy)
            return count;
    }
    const bool blocked = (cpu->ram[0x05b5u] & 2u) != 0u;
    FRONT_OPCODE(0x8218u, 3u, 4u, 1u);
    FRONT_OPCODE(0x821bu, 2u, 2u, 0u);
    FRONT_OPCODE(0x821du, 2u, blocked ? 3u : 2u, 0u);
    if (blocked)
        return count;
    const bool pending = cpu->ram[0x1d0a3u] != 0u;
    FRONT_OPCODE(0x821fu, 4u, 5u, 1u);
    FRONT_OPCODE(0x8223u, 2u, pending ? 2u : 3u, 0u);
    if (pending) {
        FRONT_OPCODE(0x8225u, 2u, 2u, 0u);
        FRONT_OPCODE(0x8227u, 3u, 6u, 2u);
    }
#undef FRONT_OPCODE
    return count;
}

static bool FieldTriggerFrontClockSupported(const CpuState *cpu, uint32_t entry,
    bool *fetch_dispatch_opcode) {
    if (entry != 0x8381c6u && entry != 0x8381cfu &&
        entry != 0x8381dbu && entry != 0x8381fau)
        return false;
    const unsigned reserve = FieldTriggerFrontReserve(entry);
    const unsigned stack_limit = entry == 0x8381c6u ? 0x1ffdu : 0x1ffcu;
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        (entry != 0x8381c6u && cpu->x_flag != (entry == 0x8381dbu)) ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u && cpu->host_return_valid != 3u) ||
        cpu->S < 0x1f20u || cpu->S > stack_limit || g_interp_bridge_pc_hook ||
        !g_snes || !g_snes->dma || !g_snes->apu || !g_snes->cart ||
        !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize <= 0x1823bu || g_snes->vPos >= 262u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit, false, 1363u, reserve) ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit)
        return false;
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    const unsigned phase_room = (end_line - g_snes->vPos) * 1364u - g_snes->hPos;
    /* PHP, SEP and REP use at most 66 master clocks plus one refresh. */
    const unsigned phase_reserve = entry == 0x8381c6u ? 106u : reserve;
    if (phase_room < phase_reserve)
        return false;
    /* The scalar path fetches each opcode before its timed bus accesses. */
    *fetch_dispatch_opcode = phase_room < reserve;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

void Lufia2FieldTriggerFrontHook(CpuState *cpu, uint32_t entry) {
    bool fetch_dispatch_opcode;
    if (!FieldTriggerFrontClockSupported(cpu, entry, &fetch_dispatch_opcode))
        return;
    FixedSpanOpcode timing[FIELD_TRIGGER_FRONT_MAX_OPCODES];
    const unsigned count = PlanFieldTriggerFrontClocks(cpu, entry, timing);
    const uint32_t end = entry == 0x8381c6u ? 0x8381cbu : entry == 0x8381cfu
        ? 0x8381d8u : entry == 0x8381dbu ? 0x8381f6u : 0x83822au;
    if (Lufia2DecompFrameSpanBudget(entry, end, Lufia2FieldTriggerFrontHook) < count)
        return;
    const uint64_t start = cpu->master_cycles;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u, .timing = timing,
        .count = count, .fetch_dispatch_opcode = fetch_dispatch_opcode};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = entry == 0x8381c6u
        ? Lufia2FieldPrepareTriggerChecks(&memory, &state) : entry == 0x8381cfu
        ? Lufia2FieldSelectContact(&memory, &state) : entry == 0x8381dbu
        ? Lufia2FieldPrepareContactScan(&memory, &state)
        : Lufia2FieldPreparePendingEvent(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= FieldTriggerFrontReserve(entry));
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_ACTOR_REBUILD_STEPS)
#include "lufia2/field_actor_rebuild_steps.h"

_Static_assert(LUFIA2_FIELD_ACTOR_REBUILD_MAX_OPCODES <= 32u,
               "Field actor progress mask");

bool Lufia2FieldActorStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2FieldActorStepHook &&
           (pc == 0x83a776u || pc == 0x83a787u || pc == 0x83a792u || pc == 0x83a7c2u);
}

static unsigned PlanFieldActorStep(const CpuState *cpu, uint32_t entry,
                                   FixedSpanOpcode *plan, uint32_t *next) {
    const unsigned base = cpu->DB == 0x7fu ? 0x10000u : 0u;
    unsigned slot = cpu->X, count = 0u;
#define FIELD_ACTOR_OPCODE(pc, fetched, cycles, data)                                  \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x83a787u) {
        const bool object = cpu->ram[base + 0x5d2u + slot] == 0xfeu;
        FIELD_ACTOR_OPCODE(0xa787u, 3u, 4u, 1u);
        FIELD_ACTOR_OPCODE(0xa78au, 2u, 2u, 0u);
        FIELD_ACTOR_OPCODE(0xa78cu, 2u, object ? 3u : 2u, 0u);
        if (object)
            FIELD_ACTOR_OPCODE(0xa7b9u, 2u, 3u, 0u);
        *next = object ? 0x83a7bbu : 0x83a78eu;
        return count;
    }
    if (entry == 0x83a792u) {
        const bool window = (cpu->ram[base + 0x9a7u] & 1u) != 0u;
        FIELD_ACTOR_OPCODE(0xa792u, 3u, 4u, 1u);
        FIELD_ACTOR_OPCODE(0xa795u, 2u, 2u, 0u);
        FIELD_ACTOR_OPCODE(0xa797u, 2u, window ? 3u : 2u, 0u);
        if (!window) {
            slot = cpu->ram[0xa7u];
            const bool fixed = (cpu->ram[base + 0x622u + slot] & 0x20u) != 0u;
            FIELD_ACTOR_OPCODE(0xa799u, 2u, 3u, 1u);
            FIELD_ACTOR_OPCODE(0xa79bu, 3u, 4u, 1u);
            FIELD_ACTOR_OPCODE(0xa79eu, 2u, 2u, 0u);
            FIELD_ACTOR_OPCODE(0xa7a0u, 2u, fixed ? 3u : 2u, 0u);
            if (!fixed) {
                FIELD_ACTOR_OPCODE(0xa7a2u, 2u, 2u, 0u);
                FIELD_ACTOR_OPCODE(0xa7a4u, 4u, 5u, 1u);
            }
        }
        FIELD_ACTOR_OPCODE(0xa7a8u, 3u, 4u, 1u);
        FIELD_ACTOR_OPCODE(0xa7abu, 3u, 5u, 1u);
        *next = 0x83a7aeu;
        return count;
    }
    if (entry == 0x83a7c2u) {
        FIELD_ACTOR_OPCODE(0xa7c2u, 1u, 2u, 0u);
        FIELD_ACTOR_OPCODE(0xa7c3u, 2u, slot ? 3u : 2u, 0u);
        if (!slot--) {
            *next = 0x83a7c5u;
            return count;
        }
    }
    for (unsigned visited = 0u; visited < 2u; ++visited) {
        const unsigned sprite = cpu->ram[base + 0x5d2u + slot];
        FIELD_ACTOR_OPCODE(0xa776u, 3u, 4u, 1u);
        FIELD_ACTOR_OPCODE(0xa779u, 2u, 2u, 0u);
        FIELD_ACTOR_OPCODE(0xa77bu, 2u, sprite == 0xfeu ? 3u : 2u, 0u);
        if (sprite != 0xfeu) {
            FIELD_ACTOR_OPCODE(0xa77du, 2u, 2u, 0u);
            FIELD_ACTOR_OPCODE(0xa77fu, 2u, sprite == 0xffu ? 3u : 2u, 0u);
        }
        if (sprite != 0xffu) {
            FIELD_ACTOR_OPCODE(0xa781u, 2u, 3u, 1u);
            *next = 0x83a783u;
            return count;
        }
        FIELD_ACTOR_OPCODE(0xa7c2u, 1u, 2u, 0u);
        FIELD_ACTOR_OPCODE(0xa7c3u, 2u, slot ? 3u : 2u, 0u);
        if (!slot--) {
            *next = 0x83a7c5u;
            return count;
        }
    }
    *next = 0x83a776u;
#undef FIELD_ACTOR_OPCODE
    return count;
}

void Lufia2FieldActorStepHook(CpuState *cpu, uint32_t entry) {
    const unsigned reserve = 512u;
    if (!Lufia2FieldActorStepHookOwned(entry, Lufia2FieldActorStepHook) || cpu != &g_cpu ||
        !cpu->ram || cpu->PB != 0x83u || cpu->m_flag != 1u || cpu->x_flag != 1u ||
        cpu->D || cpu->_flag_D || cpu->X >= 40u ||
        !((cpu->DB & 0x7fu) < 0x40u || cpu->DB == 0x7eu || cpu->DB == 0x7fu) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, false))
        return;
    const unsigned base = cpu->DB == 0x7fu ? 0x10000u : 0u;
    if (entry == 0x83a792u && !(cpu->ram[base + 0x9a7u] & 1u) && cpu->ram[0xa7u] >= 40u)
        return;
    if (entry == 0x83a787u && cpu->ram[base + 0x5d2u + cpu->X] == 0xfeu &&
        !Lufia2DecompFrameRangeQuiet(0x83a7b9u, 0x83a7bbu))
        return;
    const bool loop = entry == 0x83a776u || entry == 0x83a7c2u;
    const uint32_t fence = entry == 0x83a776u   ? 0x83a783u
                           : entry == 0x83a787u ? 0x83a78eu
                           : entry == 0x83a792u ? 0x83a7aeu
                                                : 0x83a7c5u;
    if (!Lufia2DecompFrameRangeAllows(entry, fence, Lufia2FieldActorStepHookOwned) ||
        (loop && !Lufia2DecompFrameRangeAllows(0x83a7c2u, 0x83a7c5u,
                                               Lufia2FieldActorStepHookOwned)) ||
        (entry == 0x83a7c2u && cpu->X &&
         !Lufia2DecompFrameRangeAllows(0x83a776u, 0x83a783u, Lufia2FieldActorStepHookOwned)))
        return;
    FixedSpanOpcode timing[LUFIA2_FIELD_ACTOR_REBUILD_MAX_OPCODES];
    uint32_t next;
    const unsigned count = PlanFieldActorStep(cpu, entry, timing, &next);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, fence, Lufia2FieldActorStepHook) <
        count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared =
        Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, fence - entry, &fetch);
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
        Lufia2FieldRebuildActorStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_SCENE_CLAIM_STEPS)
#include "lufia2/actor_scene_claim_steps.h"

_Static_assert(LUFIA2_ACTOR_SCENE_CLAIM_MAX_OPCODES <= 32u,
               "Scene claim progress mask");

bool Lufia2DecompSceneClaimStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x83a6c7u || pc == 0x83a6d5u) && hook == Lufia2SceneClaimStepHook;
}

static unsigned PlanSceneClaimStep(uint32_t entry, unsigned slot, FixedSpanOpcode *plan,
                                   uint32_t *next) {
    unsigned count = 0u;
    if (entry == 0x83a6c7u) {
        static const FixedSpanOpcode setup[] = {{0xa6c7u, 2u, 2u, 0u},
                                                {0xa6c9u, 4u, 5u, 1u},
                                                {0xa6cdu, 4u, 5u, 1u},
                                                {0xa6d1u, 2u, 2u, 0u},
                                                {0xa6d3u, 2u, 2u, 0u}};
        memcpy(plan, setup, sizeof setup);
        count = sizeof setup / sizeof setup[0];
        slot = 7u;
    }
    for (unsigned i = 0u; i < 2u; ++i) {
        plan[count++] = (FixedSpanOpcode){0xa6d5u, 4u, 5u, 1u};
        plan[count++] = (FixedSpanOpcode){0xa6d9u, 1u, 2u, 0u};
        plan[count++] = (FixedSpanOpcode){0xa6dau, 2u, slot ? 3u : 2u, 0u};
        if (!slot--) {
            *next = 0x83a6dcu;
            return count;
        }
    }
    *next = 0x83a6d5u;
    return count;
}

void Lufia2SceneClaimStepHook(CpuState *cpu, uint32_t entry) {
    const unsigned reserve = 384u;
    if (!Lufia2DecompSceneClaimStepHookOwned(entry, Lufia2SceneClaimStepHook) || cpu != &g_cpu ||
        cpu->PB != 0x83u || !cpu->ram || cpu->D || cpu->_flag_D || cpu->m_flag != 1u ||
        cpu->x_flag != 1u || (entry == 0x83a6d5u && cpu->X > 7u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, false) ||
        !Lufia2DecompFrameRangeAllows(entry, 0x83a6dcu, Lufia2DecompSceneClaimStepHookOwned))
        return;
    FixedSpanOpcode timing[LUFIA2_ACTOR_SCENE_CLAIM_MAX_OPCODES];
    uint32_t next;
    const unsigned count = PlanSceneClaimStep(entry, cpu->X, timing, &next);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, 0x83a6dcu, Lufia2SceneClaimStepHook) <
        count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared =
        Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 0x83a6dcu - entry, &fetch);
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
        Lufia2ActorClearSceneClaimStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_SCENE_OBJECT_STEPS)
#include "lufia2/field_scene_steps.h"

bool Lufia2SceneObjectHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x83a7cau || pc == 0x83a804u) && hook == Lufia2SceneObjectStepHook;
}

void Lufia2SceneObjectStepHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2SceneObjectHookOwned(entry, Lufia2SceneObjectStepHook) || cpu != &g_cpu ||
        cpu->PB != 0x83u || cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->X >= 32u || !((cpu->DB & 0x7fu) < 0x40u || cpu->DB == 0x7eu) ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    const bool copy = entry == 0x83a804u;
    const unsigned reserve = copy ? 608u : 320u;
    const uint32_t end = copy ? 0x83a82cu : 0x83a801u;
    if (cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2SceneObjectHookOwned))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    const bool active = (cpu->ram[0x064au + cpu->X] & 0x80u) != 0u;
    const bool selected = active && cpu->ram[(copy ? 0x1e3a6u : 0x1e1aeu) + cpu->X] != 0xffu;
    static const FixedSpanOpcode prepare[] = {
        {0xa7cau, 2u, 2u, 0u}, {0xa7ccu, 3u, 6u, 1u},
        {0xa7cfu, 3u, 4u, 1u}, {0xa7d2u, 2u, 2u, 0u},
        {0xa7d4u, 2u, 2u, 0u}, {0xa7d6u, 4u, 5u, 1u},
        {0xa7dau, 2u, 2u, 0u}, {0xa7dcu, 2u, 2u, 0u},
        {0xa7deu, 1u, 4u, 2u}, {0xa7dfu, 1u, 2u, 0u},
        {0xa7e0u, 2u, 3u, 1u}
    };
    static const FixedSpanOpcode sprites[] = {
        {0xa804u, 3u, 4u, 1u}, {0xa807u, 2u, 2u, 0u},
        {0xa809u, 2u, 2u, 0u}, {0xa80bu, 1u, 2u, 0u},
        {0xa80cu, 4u, 5u, 1u}, {0xa810u, 2u, 2u, 0u},
        {0xa812u, 2u, 2u, 0u}, {0xa814u, 1u, 4u, 2u},
        {0xa815u, 1u, 2u, 0u}, {0xa816u, 4u, 5u, 1u},
        {0xa81au, 1u, 3u, 0u}, {0xa81bu, 4u, 5u, 1u},
        {0xa81fu, 1u, 5u, 2u}, {0xa820u, 4u, 5u, 1u},
        {0xa824u, 1u, 3u, 0u}, {0xa825u, 4u, 5u, 1u}
    };
    unsigned count = copy ? selected ? 16u : active ? 7u : 3u
                          : selected ? 11u : active ? 8u : 5u;
    FixedSpanOpcode timing[LUFIA2_SCENE_OBJECT_MAX_OPCODES];
    const FixedSpanOpcode *plan = copy ? sprites : prepare;
    for (unsigned i = 0u; i < count; ++i)
        timing[i] = plan[i];
    if (!active || !selected)
        timing[count - 1u].cycles = 3u;
    if (copy || !selected) {
        timing[count++] = (FixedSpanOpcode){copy ? 0xa829u : 0xa7feu, 1u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){copy ? 0xa82au : 0xa7ffu, 2u,
            cpu->X ? 3u : 2u, 0u};
    }
    if (Lufia2DecompFrameSpanBudget(entry, end, Lufia2SceneObjectStepHook) < count)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, copy ? 32u : 24u, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u, .timing = timing,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2FieldSceneObjectStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(result.pc == (!copy && selected ? 0x83a7e2u : cpu->X ? entry : end));
    assert(clock.index == clock.count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_SCENE_SLOT_RESET_STEPS)
#include "lufia2/actor_scene_reset_steps.h"

enum { SCENE_RESET_SLOT_COUNT = 40u };

bool Lufia2DecompSceneSlotResetHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x83a692u || pc == 0x83a6a6u) && hook == Lufia2SceneSlotResetHook;
}

static bool SceneSlotResetTimingSupported(const CpuState *cpu, uint32_t entry, unsigned reserve) {
    if (!Lufia2BridgeOpcodeWindowTimingSupported(cpu, entry, reserve, 0x1fffu, false) ||
        g_snes->dma->hdmaPendingInit)
        return false;
    if (g_snes->hdmaBeamOff || g_snes->vPos >= 225u)
        return true;
    const unsigned next_hblank = g_snes->hPos < 1024u ? 1024u : 1364u + 1024u;
    return reserve < next_hblank - g_snes->hPos;
}

void Lufia2SceneSlotResetHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2DecompSceneSlotResetHookOwned(entry, Lufia2SceneSlotResetHook) || cpu != &g_cpu ||
        cpu->PB != 0x83u || cpu->m_flag != 1u || cpu->x_flag != 1u || cpu->D ||
        cpu->_flag_D || cpu->X >= SCENE_RESET_SLOT_COUNT ||
        !((cpu->DB & 0x7fu) < 0x40u || cpu->DB == 0x7eu || cpu->DB == 0x7fu) ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    const bool first = entry == 0x83a692u;
    unsigned phases = first ? 2u : 1u;
    unsigned count = 0u, reserve = 0u;
    uint32_t end = 0u;
    for (; phases; --phases) {
        const bool both = first && phases == 2u;
        count = both ? LUFIA2_SCENE_RESET_STATUS_OPCODES + LUFIA2_SCENE_RESET_RUNTIME_OPCODES
            : first ? LUFIA2_SCENE_RESET_STATUS_OPCODES : LUFIA2_SCENE_RESET_RUNTIME_OPCODES;
        reserve = both ? 576u : first ? 296u : 328u;
        end = first && !both ? 0x83a6a6u : 0x83a6c1u;
        if (cpu->master_cycles > UINT64_MAX - reserve ||
            !SceneSlotResetTimingSupported(cpu, entry, reserve) ||
            !Lufia2DecompFrameRangeAllows(entry, end, Lufia2DecompSceneSlotResetHookOwned))
            continue;
        const unsigned budget = both
            ? Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2SceneSlotResetHook)
            : Lufia2DecompFrameSpanBudget(entry, end, Lufia2SceneSlotResetHook);
        if (budget >= count)
            break;
    }
    if (!phases)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    static const FixedSpanOpcode plan[] = {
        {0xa692u, 2u, 2u, 0u}, {0xa694u, 3u, 5u, 1u},
        {0xa697u, 3u, 5u, 1u}, {0xa69au, 3u, 5u, 1u},
        {0xa69du, 3u, 5u, 1u}, {0xa6a0u, 3u, 5u, 1u},
        {0xa6a3u, 3u, 5u, 1u}, {0xa6a6u, 2u, 2u, 0u},
        {0xa6a8u, 4u, 5u, 1u}, {0xa6acu, 1u, 2u, 0u},
        {0xa6adu, 4u, 5u, 1u}, {0xa6b1u, 4u, 5u, 1u},
        {0xa6b5u, 4u, 5u, 1u}, {0xa6b9u, 3u, 5u, 1u},
        {0xa6bcu, 2u, 2u, 0u}, {0xa6beu, 3u, 5u, 1u}
    };
    FixedSpanOpcode timing[LUFIA2_SCENE_RESET_STATUS_OPCODES + LUFIA2_SCENE_RESET_RUNTIME_OPCODES];
    const unsigned offset = first ? 0u : LUFIA2_SCENE_RESET_STATUS_OPCODES;
    for (unsigned i = 0u; i < count; ++i)
        timing[i] = plan[offset + i];
    if (first && cpu->X >= 6u)
        timing[3].cycles = 6u;
    Lufia2DecompRomOpcodeSpan status_fetch, runtime_fetch;
    const bool status_prepared = first &&
        Lufia2DecompPrepareRomOpcodeSpan(cpu, 0x83a692u, 20u, &status_fetch);
    const bool runtime_prepared = (!first || phases == 2u) &&
        Lufia2DecompPrepareRomOpcodeSpan(cpu, 0x83a6a6u, 27u, &runtime_fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u, .timing = timing,
        .count = count, .opcode_span = first ? (status_prepared ? &status_fetch : NULL)
            : (runtime_prepared ? &runtime_fetch : NULL)};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    Lufia2ExecutionResult result = Lufia2ActorResetSceneSlotStep(&memory, &state, entry);
    if (first && phases == 2u) {
        assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == 0x83a6a6u);
        assert(clock.index == LUFIA2_SCENE_RESET_STATUS_OPCODES && !clock.remaining);
        clock.opcode_span = runtime_prepared ? &runtime_fetch : NULL;
        result = Lufia2ActorResetSceneSlotStep(&memory, &state, result.pc);
    }
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == end);
    assert(clock.index == clock.count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif
