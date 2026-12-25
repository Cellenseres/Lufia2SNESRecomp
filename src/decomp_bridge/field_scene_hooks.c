#include "field_scene_hooks.h"
#include "code_fetch.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "actor_scene_hooks.h"
#include "bridge_call_frame.h"
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "paired_span_clock.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "lufia2/actor.h"
#include "lufia2/field.h"
#include "lufia2/world_scene_returns.h"

extern Snes *g_snes;
extern int g_interp_apu_driving;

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

#if defined(LUFIA2_HAVE_NATIVE_FIELD_MAP_CLOCK)
static const FixedSpanOpcode field_leader_probe_timing[] = {
    {0xc0efu, 3u, 4u, 1u}, {0xc0f2u, 2u, 3u, 1u},
    {0xc0f4u, 3u, 4u, 1u}, {0xc0f7u, 2u, 3u, 1u}
};

static const FixedSpanOpcode field_map_value_timing[] = {
    {0xfb71u, 3u, 6u, 2u},
    {0xf9d4u, 2u, 3u, 1u}, {0xf9d6u, 1u, 3u, 0u},
    {0xf9d7u, 2u, 3u, 1u}, {0xf9d9u, 3u, 6u, 2u},
    {0xf9f7u, 4u, 5u, 1u}, {0xf9fbu, 4u, 5u, 1u},
    {0xf9ffu, 4u, 5u, 1u}, {0xfa03u, 2u, 2u, 0u},
    {0xfa05u, 1u, 3u, 0u}, {0xfa06u, 2u, 3u, 0u},
    {0xfa08u, 1u, 2u, 0u}, {0xfa09u, 4u, 6u, 2u},
    {0xfa0du, 1u, 2u, 0u}, {0xfa0eu, 1u, 2u, 0u},
    {0xfa0fu, 2u, 3u, 0u}, {0xfa11u, 1u, 6u, 2u},
    {0xf9dcu, 2u, 3u, 0u}, {0xf9deu, 1u, 4u, 2u},
    {0xf9dfu, 4u, 6u, 2u}, {0xf9e3u, 1u, 2u, 0u},
    {0xf9e4u, 1u, 5u, 2u}, {0xf9e5u, 1u, 2u, 0u},
    {0xf9e6u, 4u, 6u, 2u}, {0xf9eau, 1u, 2u, 0u},
    {0xf9ebu, 2u, 3u, 0u}, {0xf9edu, 1u, 6u, 2u},
    {0xfb74u, 2u, 3u, 0u}, {0xfb76u, 4u, 6u, 2u},
    {0xfb7au, 3u, 3u, 0u}, {0xfb7du, 1u, 2u, 0u},
    {0xfb7eu, 4u, 6u, 2u}, {0xfb82u, 1u, 2u, 0u},
    {0xfb83u, 2u, 3u, 0u}, {0xfb85u, 1u, 2u, 0u},
    {0xfb86u, 4u, 5u, 1u}
};

_Static_assert(sizeof field_map_value_timing / sizeof *field_map_value_timing + 2u <=
    LUFIA2_FIELD_MAP_OPCODE_BUDGET, "include the original caller and return");

typedef struct FieldMapClock {
    PairedSpanClock paired;
    uint16_t product;
} FieldMapClock;

static uint8_t FieldMapRead(void *context, uint32_t address) {
    FieldMapClock *clock = context;
    PreparePairedSpan(&clock->paired);
    FixedSpanClock *span = &clock->paired.span;
    assert(span->index < span->count);
    if (span->timing[span->index].pc != 0xfa09u)
        return FixedSpanRead(span, address);
    bool progress = false;
    uint8_t value;
    /* The original word read has one paired hardware bus service. */
    if (span->remaining == 2u) {
        assert(address == 0x4216u);
        clock->product = Lufia2DecompFrameReturnReadWord(
            span->cpu, address, address + 1u, &progress);
        value = (uint8_t)clock->product;
    } else {
        assert(span->remaining == 1u && address == 0x4217u);
        value = (uint8_t)(clock->product >> 8);
    }
    span->data_master += cpu_region_speed(address);
    span->progress |= progress;
    if (!--span->remaining)
        FinishFixedSpanOpcode(span);
    return value;
}

static void FieldMapWrite(void *context, uint32_t address, uint8_t value) {
    FieldMapClock *clock = context;
    PairedSpanWrite(&clock->paired, address, value);
}

static bool FieldMapCallerSupported(uint32_t entry, uint32_t rpc) {
    return (entry == 0x83ab4fu && rpc == 0x83bba5u) ||
        (entry == 0x83c0efu && (rpc == 0x83822du || rpc == 0x838281u)) ||
        (entry == 0x83fb71u && rpc == 0x838285u) ||
        (entry == 0x83f9d4u && rpc == 0x83fb74u) ||
        (entry == 0x83f9f7u && rpc == 0x83f9dcu);
}

static unsigned FieldMapClockReserve(const FixedSpanOpcode *plan, unsigned count) {
    unsigned master = 44u;
    for (unsigned opcode = 0u; opcode < count; ++opcode) {
        const unsigned bus = plan[opcode].fetched + plan[opcode].data_bytes;
        master += 8u * bus + 6u * (plan[opcode].cycles - bus);
    }
    return master + 80u * (master / 1284u + 2u);
}

static bool FieldMapClockSupported(const CpuState *cpu, uint32_t entry, unsigned reserve) {
    const unsigned frame_size = (entry == 0x83fb71u || entry == 0x83ab4fu) ? 3u : 2u;
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->m_flag != 1u || cpu->x_flag > (entry == 0x83ab4fu ? 1u : 0u) ||
        cpu->host_return_valid != frame_size || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
        g_interp_apu_driving || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2DecompFramePairedCallReady(cpu, entry))
        return false;
    const uint32_t rpc = Lufia2DecompFramePairedReturnPc(cpu, entry);
    if (!FieldMapCallerSupported(entry, rpc) ||
        (cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8) !=
            (uint16_t)(rpc - 1u) ||
        (frame_size == 3u && cpu->ram[cpu->S + 3u] != (rpc >> 16)) ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false, 1363u, reserve) ||
        !g_snes->apu || g_snes->dma->hdmaPendingInit ||
        g_snes->vPos >= 262u || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize <= 0x1fb8au)
        return false;
    if (!g_snes->hdmaBeamOff &&
        (entry != 0x83ab4fu || Lufia2BridgeHdmaMayTransfer()))
        return false;
    if (entry == 0x83ab4fu) {
        if (cpu->ram[0xa7u] >= 40u ||
            !Lufia2ActorRecordOffsetsHooksAllow())
            return false;
    } else if (entry == 0x83c0efu) {
#if defined(LUFIA2_HAVE_NATIVE_PLAYER_CONTINUATIONS)
        if (!Lufia2DecompFrameRangeAllows(0x83c0efu, 0x83c0fau, Lufia2DecompPlayerStepHookOwned))
#else
        if (!Lufia2DecompFrameRangeQuiet(0x83c0efu, 0x83c0fau))
#endif
            return false;
    } else {
        if (!Lufia2DecompFrameRangeQuiet(0x83f9f7u, 0x83fa12u))
            return false;
        if (entry != 0x83f9f7u) {
            const unsigned layer = cpu->ram[0x5aau] | (unsigned)cpu->ram[0x5abu] << 8;
            if (layer > 6u || (layer & 1u) ||
                !Lufia2DecompFrameRangeQuiet(0x83f9d4u, 0x83f9eeu))
                return false;
            if (entry == 0x83fb71u) {
                const unsigned base = cpu->ram[0x1d008u + layer] |
                    (unsigned)cpu->ram[0x1d009u + layer] << 8;
                const uint16_t cell = (uint16_t)(base +
                    2u * (cpu->ram[0x8fu] + cpu->ram[0x91u] * cpu->ram[0x5b9u]));
                if (cell == 0xffffu || !Lufia2DecompFrameRangeQuiet(0x83fb71u, 0x83fb8bu))
                    return false;
            }
        }
    }
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    if ((end_line - g_snes->vPos) * 1364u - g_snes->hPos < reserve)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

RecompReturn Lufia2TimedFieldMap(CpuState *cpu, uint32_t entry) {
    const FixedSpanOpcode *plan = entry == 0x83ab4fu ? Lufia2ActorRecordOffsetTiming()
        : entry == 0x83c0efu ? field_leader_probe_timing
        : field_map_value_timing + (entry == 0x83f9d4u ? 1u : entry == 0x83f9f7u ? 5u : 0u);
    const unsigned count = entry == 0x83ab4fu ? 9u : entry == 0x83c0efu ? 4u : entry == 0x83f9d4u ? 25u
        : entry == 0x83f9f7u ? 11u : 36u;
    const unsigned reserve = FieldMapClockReserve(plan, count);
    if (!FieldMapClockSupported(cpu, entry, reserve)) {
        const uint32_t original = (uint32_t)cpu->PB << 16 | (entry & 0xffffu);
        return interp_tier_dispatch_tail(cpu, original, original, cpu->S, cpu->host_return_valid);
    }
    const uint64_t start = cpu->master_cycles;
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid,
        Lufia2DecompFramePairedReturnPc(cpu, entry)};
    FieldMapClock clock = {.paired = BeginPairedSpanClock(cpu, entry, plan, count)};
    const Lufia2Memory memory = {FieldMapRead, FieldMapWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    if (entry == 0x83ab4fu)
        (void)Lufia2ActorSetRecordOffsets(&memory, &state);
    else if (entry == 0x83c0efu)
        (void)Lufia2FieldProbeLeaderPosition(&memory, &state);
    else if (entry == 0x83fb71u)
        Lufia2ActorReadMapCellValue(&memory, &state);
    else if (entry == 0x83f9d4u)
        Lufia2ActorResolveMapCellOffset(&memory, &state);
    else
        (void)Lufia2MapCellOffset(&memory, &state);
    PreparePairedSpan(&clock.paired);
    assert(clock.paired.offset == count && !clock.paired.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    /* The inlined JSR children leave the paired ABI in two-byte return mode. */
    if (entry == 0x83fb71u)
        cpu->host_return_valid = 2u;
    const uint32_t source = entry == 0x83ab4fu ? 0x83ab60u : entry == 0x83c0efu ? 0x83c0f9u : entry == 0x83fb71u
        ? 0x83fb8au : entry == 0x83f9d4u ? 0x83f9edu : 0x83fa11u;
    bool progress = false;
    const RecompReturn returned = (entry == 0x83fb71u || entry == 0x83ab4fu)
        ? Lufia2BridgeReturnTimedLongCallWithProgress(cpu, &frame, source, &progress)
        : Lufia2BridgeReturnTimedMenuCallWithProgress(cpu, &frame, source, &progress);
    Lufia2DecompFramePairedAccountSpan(cpu, entry, 1u, progress);
    assert(cpu->master_cycles - start <= reserve);
    return returned;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_PLAYER_CONTROL_CLOCK)
#if defined(LUFIA2_HAVE_NATIVE_PLAYER_CONTINUATIONS)
static void ActorBridgePlayerContinuation(CpuState *cpu, uint32_t entry);
#endif
enum PlayerStepOpcode {
    PLAYER_CLOCK_C0EF, PLAYER_CLOCK_C0F2, PLAYER_CLOCK_C0F4, PLAYER_CLOCK_C0F7,
    PLAYER_CLOCK_C0F9, PLAYER_CLOCK_C0FA, PLAYER_CLOCK_C0FC, PLAYER_CLOCK_C0FF,
    PLAYER_CLOCK_C101, PLAYER_CLOCK_C103, PLAYER_CLOCK_C107, PLAYER_CLOCK_C1F2,
    PLAYER_CLOCK_C1F5, PLAYER_CLOCK_C1F8, PLAYER_CLOCK_C1FA, PLAYER_CLOCK_C1FC,
    PLAYER_CLOCK_C206, PLAYER_CLOCK_C208, PLAYER_CLOCK_C20C, PLAYER_CLOCK_C20D,
    PLAYER_CLOCK_C20F, PLAYER_CLOCK_C219, PLAYER_CLOCK_C21B, PLAYER_CLOCK_C21E,
    PLAYER_CLOCK_C221, PLAYER_CLOCK_C225, PLAYER_CLOCK_C228, PLAYER_CLOCK_C22C,
    PLAYER_CLOCK_C22E, PLAYER_CLOCK_C230, PLAYER_CLOCK_C232, PLAYER_CLOCK_C235,
    PLAYER_CLOCK_C237, PLAYER_CLOCK_C23B, PLAYER_CLOCK_C23E, PLAYER_CLOCK_C240,
    PLAYER_CLOCK_C243, PLAYER_CLOCK_C246, PLAYER_CLOCK_C247, PLAYER_CLOCK_C249,
    PLAYER_CLOCK_C24A, PLAYER_CLOCK_C24E, PLAYER_CLOCK_D350, PLAYER_CLOCK_D352,
    PLAYER_CLOCK_D354, PLAYER_CLOCK_D358, PLAYER_CLOCK_D35B, PLAYER_CLOCK_D35D,
    PLAYER_CLOCK_D360, PLAYER_CLOCK_D363, PLAYER_CLOCK_D365, PLAYER_CLOCK_D367,
    PLAYER_CLOCK_D368, PLAYER_CLOCK_D36A, PLAYER_CLOCK_D36C, PLAYER_CLOCK_D36E,
    PLAYER_CLOCK_D36F, PLAYER_CLOCK_D370, PLAYER_CLOCK_D373, PLAYER_CLOCK_D375,
    PLAYER_CLOCK_D377, PLAYER_CLOCK_D37A, PLAYER_CLOCK_D37C, PLAYER_CLOCK_D37F,
    PLAYER_CLOCK_D381, PLAYER_CLOCK_D382, PLAYER_CLOCK_D384, PLAYER_CLOCK_D385,
    PLAYER_CLOCK_D389, PLAYER_CLOCK_D39D, PLAYER_CLOCK_D39F, PLAYER_CLOCK_D3A1,
    PLAYER_CLOCK_D3A4, PLAYER_CLOCK_D3A6, PLAYER_CLOCK_D3A8, PLAYER_CLOCK_D3AB,
    PLAYER_CLOCK_D3AE, PLAYER_CLOCK_D3B7, PLAYER_CLOCK_D3B9, PLAYER_CLOCK_D3BC,
    PLAYER_CLOCK_D3BD, PLAYER_CLOCK_D3BF, PLAYER_CLOCK_D3C0, PLAYER_CLOCK_D3C4,
    PLAYER_CLOCK_D3C5, PLAYER_CLOCK_D3C7, PLAYER_CLOCK_D3CA, PLAYER_CLOCK_D3CB,
    PLAYER_CLOCK_D3CD, PLAYER_CLOCK_D3D1, PLAYER_CLOCK_D3D2, PLAYER_CLOCK_D3D3,
    PLAYER_CLOCK_D3D6, PLAYER_CLOCK_D3D7, PLAYER_CLOCK_D3D9, PLAYER_CLOCK_D3DC,
    PLAYER_CLOCK_D3DD, PLAYER_CLOCK_D3DF, PLAYER_CLOCK_D3E0, PLAYER_CLOCK_D3E4,
    PLAYER_CLOCK_D3E5, PLAYER_CLOCK_D3E7, PLAYER_CLOCK_D3EA, PLAYER_CLOCK_D3EB,
    PLAYER_CLOCK_D3ED, PLAYER_CLOCK_D3F1, PLAYER_CLOCK_D3F2, PLAYER_CLOCK_D3F3,
    PLAYER_CLOCK_D3F6, PLAYER_CLOCK_D3F7, PLAYER_CLOCK_D3F8, PLAYER_CLOCK_D3FA,
    PLAYER_CLOCK_D3FB, PLAYER_CLOCK_D3FD, PLAYER_CLOCK_D3FE, PLAYER_CLOCK_D3FF,
    PLAYER_CLOCK_D403, PLAYER_CLOCK_D405, PLAYER_CLOCK_D406, PLAYER_CLOCK_D409,
    PLAYER_CLOCK_D40D, PLAYER_CLOCK_D40F, PLAYER_CLOCK_D411, PLAYER_CLOCK_D415,
    PLAYER_CLOCK_F9AD, PLAYER_CLOCK_F9AF, PLAYER_CLOCK_F9B1, PLAYER_CLOCK_F9B3,
    PLAYER_CLOCK_F9B4, PLAYER_CLOCK_F9B6, PLAYER_CLOCK_F9BA, PLAYER_CLOCK_F9BE,
    PLAYER_CLOCK_F9C2, PLAYER_CLOCK_F9C4, PLAYER_CLOCK_F9C5, PLAYER_CLOCK_F9C7,
    PLAYER_CLOCK_F9C8, PLAYER_CLOCK_F9CC, PLAYER_CLOCK_F9CD, PLAYER_CLOCK_F9CF,
    PLAYER_CLOCK_FB12, PLAYER_CLOCK_FB13, PLAYER_CLOCK_FB15, PLAYER_CLOCK_FB16,
    PLAYER_CLOCK_FB17, PLAYER_CLOCK_FB22, PLAYER_CLOCK_FB24, PLAYER_CLOCK_FB25,
    PLAYER_CLOCK_FB27, PLAYER_CLOCK_FB28, PLAYER_CLOCK_FB2A, PLAYER_CLOCK_FB2B,
    PLAYER_CLOCK_FB2D, PLAYER_CLOCK_FBBD, PLAYER_CLOCK_FBBE, PLAYER_CLOCK_FBC0,
    PLAYER_CLOCK_FBC1, PLAYER_CLOCK_FBC2, PLAYER_CLOCK_FBC5, PLAYER_CLOCK_FBCE,
    PLAYER_CLOCK_FBD0, PLAYER_CLOCK_FBD3, PLAYER_CLOCK_FBD5, PLAYER_CLOCK_FBD7,
    PLAYER_CLOCK_FBDA, PLAYER_CLOCK_FBDC, PLAYER_CLOCK_FBDE, PLAYER_CLOCK_FBE1,
    PLAYER_CLOCK_FBE3, PLAYER_CLOCK_FBE5, PLAYER_CLOCK_FBE7, PLAYER_CLOCK_FBEA,
    PLAYER_CLOCK_FBEC, PLAYER_CLOCK_FBED, PLAYER_CLOCK_FBEF, PLAYER_CLOCK_FBF0,
    PLAYER_CLOCK_FBF1, PLAYER_CLOCK_FBF3, PLAYER_CLOCK_FBF4, PLAYER_CLOCK_FBF6,
    PLAYER_CLOCK_FBF9, PLAYER_CLOCK_FBFD, PLAYER_CLOCK_FC69, PLAYER_CLOCK_FC6C,
    PLAYER_CLOCK_FC6E, PLAYER_CLOCK_FC70, PLAYER_CLOCK_FC72, PLAYER_CLOCK_FC74,
    PLAYER_CLOCK_FC76, PLAYER_CLOCK_FC7A, PLAYER_CLOCK_FC7C, PLAYER_CLOCK_FC80,
    PLAYER_CLOCK_FC82, PLAYER_CLOCK_FC84, PLAYER_CLOCK_FC86, PLAYER_CLOCK_FC8A,
};

static const FixedSpanOpcode player_step_timing[] = {
    {0xc0efu, 3u, 4u, 1u}, {0xc0f2u, 2u, 3u, 1u},
    {0xc0f4u, 3u, 4u, 1u}, {0xc0f7u, 2u, 3u, 1u},
    {0xc0f9u, 1u, 6u, 2u}, {0xc0fau, 2u, 2u, 0u},
    {0xc0fcu, 3u, 6u, 2u}, {0xc0ffu, 2u, 2u, 0u},
    {0xc101u, 2u, 2u, 0u}, {0xc103u, 4u, 5u, 1u},
    {0xc107u, 1u, 6u, 2u}, {0xc1f2u, 3u, 6u, 2u},
    {0xc1f5u, 3u, 6u, 2u}, {0xc1f8u, 2u, 3u, 0u},
    {0xc1fau, 2u, 2u, 0u}, {0xc1fcu, 2u, 3u, 0u},
    {0xc206u, 2u, 3u, 1u}, {0xc208u, 4u, 5u, 1u},
    {0xc20cu, 1u, 2u, 0u}, {0xc20du, 2u, 2u, 0u},
    {0xc20fu, 4u, 8u, 3u}, {0xc219u, 2u, 3u, 0u},
    {0xc21bu, 3u, 6u, 2u}, {0xc21eu, 3u, 6u, 2u},
    {0xc221u, 4u, 8u, 3u}, {0xc225u, 3u, 6u, 2u},
    {0xc228u, 4u, 5u, 1u}, {0xc22cu, 2u, 3u, 0u},
    {0xc22eu, 2u, 2u, 0u}, {0xc230u, 2u, 2u, 0u},
    {0xc232u, 3u, 6u, 2u}, {0xc235u, 2u, 3u, 1u},
    {0xc237u, 4u, 8u, 3u}, {0xc23bu, 3u, 6u, 2u},
    {0xc23eu, 2u, 2u, 0u}, {0xc240u, 3u, 6u, 2u},
    {0xc243u, 2u, 3u, 0u}, {0xc246u, 1u, 2u, 0u},
    {0xc247u, 2u, 3u, 1u}, {0xc249u, 1u, 2u, 0u},
    {0xc24au, 4u, 5u, 1u}, {0xc24eu, 1u, 6u, 2u},
    {0xd350u, 2u, 3u, 1u}, {0xd352u, 2u, 3u, 1u},
    {0xd354u, 4u, 5u, 1u}, {0xd358u, 3u, 4u, 1u},
    {0xd35bu, 2u, 2u, 0u}, {0xd35du, 3u, 5u, 1u},
    {0xd360u, 3u, 4u, 1u}, {0xd363u, 2u, 2u, 0u},
    {0xd365u, 2u, 2u, 0u}, {0xd367u, 1u, 2u, 0u},
    {0xd368u, 2u, 3u, 1u}, {0xd36au, 2u, 2u, 0u},
    {0xd36cu, 2u, 2u, 0u}, {0xd36eu, 1u, 2u, 0u},
    {0xd36fu, 1u, 2u, 0u}, {0xd370u, 3u, 8u, 4u},
    {0xd373u, 2u, 2u, 0u}, {0xd375u, 2u, 3u, 1u},
    {0xd377u, 3u, 4u, 1u}, {0xd37au, 2u, 3u, 1u},
    {0xd37cu, 3u, 4u, 1u}, {0xd37fu, 2u, 3u, 1u},
    {0xd381u, 1u, 2u, 0u}, {0xd382u, 2u, 3u, 1u},
    {0xd384u, 1u, 2u, 0u}, {0xd385u, 4u, 5u, 1u},
    {0xd389u, 4u, 8u, 3u}, {0xd39du, 2u, 3u, 1u},
    {0xd39fu, 2u, 3u, 1u}, {0xd3a1u, 3u, 6u, 2u},
    {0xd3a4u, 2u, 3u, 1u}, {0xd3a6u, 2u, 2u, 0u},
    {0xd3a8u, 3u, 4u, 1u}, {0xd3abu, 3u, 5u, 1u},
    {0xd3aeu, 1u, 6u, 3u}, {0xd3b7u, 2u, 3u, 1u},
    {0xd3b9u, 3u, 4u, 1u}, {0xd3bcu, 1u, 2u, 0u},
    {0xd3bdu, 2u, 2u, 0u}, {0xd3bfu, 1u, 2u, 0u},
    {0xd3c0u, 4u, 5u, 1u}, {0xd3c4u, 1u, 6u, 2u},
    {0xd3c5u, 2u, 3u, 1u}, {0xd3c7u, 3u, 4u, 1u},
    {0xd3cau, 1u, 2u, 0u}, {0xd3cbu, 2u, 2u, 0u},
    {0xd3cdu, 4u, 5u, 1u}, {0xd3d1u, 1u, 2u, 0u},
    {0xd3d2u, 1u, 2u, 0u}, {0xd3d3u, 3u, 4u, 1u},
    {0xd3d6u, 1u, 6u, 2u}, {0xd3d7u, 2u, 3u, 1u},
    {0xd3d9u, 3u, 4u, 1u}, {0xd3dcu, 1u, 2u, 0u},
    {0xd3ddu, 2u, 2u, 0u}, {0xd3dfu, 1u, 2u, 0u},
    {0xd3e0u, 4u, 5u, 1u}, {0xd3e4u, 1u, 6u, 2u},
    {0xd3e5u, 2u, 3u, 1u}, {0xd3e7u, 3u, 4u, 1u},
    {0xd3eau, 1u, 2u, 0u}, {0xd3ebu, 2u, 2u, 0u},
    {0xd3edu, 4u, 5u, 1u}, {0xd3f1u, 1u, 2u, 0u},
    {0xd3f2u, 1u, 2u, 0u}, {0xd3f3u, 3u, 4u, 1u},
    {0xd3f6u, 1u, 6u, 2u}, {0xd3f7u, 1u, 3u, 0u},
    {0xd3f8u, 2u, 2u, 0u}, {0xd3fau, 1u, 3u, 0u},
    {0xd3fbu, 2u, 3u, 0u}, {0xd3fdu, 1u, 2u, 0u},
    {0xd3feu, 1u, 2u, 0u}, {0xd3ffu, 4u, 6u, 2u},
    {0xd403u, 2u, 3u, 1u}, {0xd405u, 1u, 2u, 0u},
    {0xd406u, 3u, 3u, 0u}, {0xd409u, 4u, 6u, 2u},
    {0xd40du, 2u, 3u, 0u}, {0xd40fu, 2u, 2u, 0u},
    {0xd411u, 4u, 5u, 1u}, {0xd415u, 1u, 6u, 2u},
    {0xf9adu, 2u, 3u, 1u}, {0xf9afu, 2u, 3u, 1u},
    {0xf9b1u, 2u, 3u, 1u}, {0xf9b3u, 1u, 3u, 0u},
    {0xf9b4u, 2u, 3u, 1u}, {0xf9b6u, 4u, 5u, 1u},
    {0xf9bau, 4u, 5u, 1u}, {0xf9beu, 4u, 5u, 1u},
    {0xf9c2u, 2u, 2u, 0u}, {0xf9c4u, 1u, 3u, 0u},
    {0xf9c5u, 2u, 3u, 0u}, {0xf9c7u, 1u, 2u, 0u},
    {0xf9c8u, 4u, 6u, 2u}, {0xf9ccu, 1u, 2u, 0u},
    {0xf9cdu, 2u, 3u, 0u}, {0xf9cfu, 1u, 6u, 2u},
    {0xfb12u, 1u, 3u, 0u}, {0xfb13u, 2u, 2u, 0u},
    {0xfb15u, 1u, 3u, 0u}, {0xfb16u, 1u, 2u, 0u},
    {0xfb17u, 3u, 6u, 2u}, {0xfb22u, 2u, 5u, 2u},
    {0xfb24u, 1u, 6u, 3u}, {0xfb25u, 2u, 5u, 2u},
    {0xfb27u, 1u, 6u, 3u}, {0xfb28u, 2u, 5u, 2u},
    {0xfb2au, 1u, 6u, 3u}, {0xfb2bu, 2u, 5u, 2u},
    {0xfb2du, 1u, 6u, 3u}, {0xfbbdu, 1u, 3u, 0u},
    {0xfbbeu, 2u, 2u, 0u}, {0xfbc0u, 1u, 3u, 0u},
    {0xfbc1u, 1u, 2u, 0u}, {0xfbc2u, 3u, 8u, 4u},
    {0xfbc5u, 1u, 6u, 2u}, {0xfbceu, 2u, 5u, 2u},
    {0xfbd0u, 3u, 6u, 2u}, {0xfbd3u, 2u, 2u, 0u},
    {0xfbd5u, 2u, 3u, 0u}, {0xfbd7u, 3u, 6u, 2u},
    {0xfbdau, 2u, 2u, 0u}, {0xfbdcu, 2u, 3u, 0u},
    {0xfbdeu, 3u, 6u, 2u}, {0xfbe1u, 2u, 2u, 0u},
    {0xfbe3u, 2u, 3u, 0u}, {0xfbe5u, 2u, 5u, 2u},
    {0xfbe7u, 3u, 6u, 2u}, {0xfbeau, 2u, 2u, 0u},
    {0xfbecu, 1u, 2u, 0u}, {0xfbedu, 2u, 2u, 0u},
    {0xfbefu, 1u, 2u, 0u}, {0xfbf0u, 1u, 6u, 2u},
    {0xfbf1u, 2u, 3u, 1u}, {0xfbf3u, 1u, 3u, 0u},
    {0xfbf4u, 2u, 3u, 1u}, {0xfbf6u, 3u, 6u, 2u},
    {0xfbf9u, 4u, 5u, 1u}, {0xfbfdu, 1u, 6u, 2u},
    {0xfc69u, 3u, 4u, 1u}, {0xfc6cu, 2u, 2u, 0u},
    {0xfc6eu, 2u, 2u, 0u}, {0xfc70u, 2u, 3u, 1u},
    {0xfc72u, 2u, 2u, 0u}, {0xfc74u, 2u, 2u, 0u},
    {0xfc76u, 4u, 5u, 1u}, {0xfc7au, 2u, 3u, 0u},
    {0xfc7cu, 4u, 5u, 1u}, {0xfc80u, 2u, 2u, 0u},
    {0xfc82u, 2u, 2u, 0u}, {0xfc84u, 2u, 2u, 0u},
    {0xfc86u, 4u, 5u, 1u}, {0xfc8au, 1u, 6u, 2u},
};
enum {
    PLAYER_STEP_MAX_OPCODES = 256u,
    PLAYER_STEP_DEBUG_INPUT = 0x057cu,
    PLAYER_STEP_INPUT = 0x47u,
    PLAYER_STEP_DIRECTION = 0x22u,
    PLAYER_STEP_PROBE_X = 0x8fu,
    PLAYER_STEP_PROBE_Y = 0x91u,
    PLAYER_STEP_SLOT = 0xa7u,
    PLAYER_STEP_RECORD_OFFSET = 0xabu,
    PLAYER_STEP_ACTOR_STATE = 0x0622u,
    PLAYER_STEP_TILE_X = 0x06bau,
    PLAYER_STEP_TILE_Y = 0x06e2u,
    PLAYER_STEP_MAP_WIDTH = 0x05b9u,
    PLAYER_STEP_MAP_ATTRIBUTES = 0x4000u,
    PLAYER_STEP_ACTION = 0x1e4deu,
    PLAYER_STEP_CONTROL_LATCH = 0x099cu,
    PLAYER_STEP_BOX_MIN_X = 0x1e5f6u,
    PLAYER_STEP_BOX_MIN_Y = 0x1e61eu,
    PLAYER_STEP_BOX_MAX_X = 0x1e646u,
    PLAYER_STEP_BOX_MAX_Y = 0x1e66eu,
    PLAYER_STEP_CODE_TABLE = 0x1c1b0u
};

typedef struct PlayerStepPlan {
    FixedSpanOpcode opcodes[PLAYER_STEP_MAX_OPCODES];
    unsigned count;
    uint32_t landing;
} PlayerStepPlan;

static bool AppendPlayerStepOps(PlayerStepPlan *plan, unsigned first, unsigned last) {
    const unsigned count = last - first + 1u;
    if (count > PLAYER_STEP_MAX_OPCODES - plan->count)
        return false;
    memcpy(plan->opcodes + plan->count, player_step_timing + first,
        count * sizeof *plan->opcodes);
    plan->count += count;
    return true;
}

static bool AppendPlayerStepBranch(PlayerStepPlan *plan, unsigned opcode, bool taken) {
    if (!AppendPlayerStepOps(plan, opcode, opcode))
        return false;
    plan->opcodes[plan->count - 1u].cycles = 2u + taken;
    return true;
}

#define PLAYER_OPS(first, last) \
    do { if (!AppendPlayerStepOps(plan, PLAYER_CLOCK_##first, PLAYER_CLOCK_##last)) return false; } while (0)
#define PLAYER_BRANCH(pc, taken) \
    do { if (!AppendPlayerStepBranch(plan, PLAYER_CLOCK_##pc, taken)) return false; } while (0)

static bool PlanPlayerStepMovement(PlayerStepPlan *plan, unsigned step) {
    PLAYER_OPS(FB12, FB17);
    if (step == 0u) PLAYER_OPS(FB22, FB24);
    else if (step == 2u) PLAYER_OPS(FB25, FB27);
    else if (step == 4u) PLAYER_OPS(FB28, FB2A);
    else PLAYER_OPS(FB2B, FB2D);
    return true;
}

static bool PlanPlayerStepSecondaryScript(PlayerStepPlan *plan) {
    PLAYER_OPS(D39D, D3A1);
    PLAYER_OPS(D3F7, D415);
    PLAYER_OPS(D3A4, D3AE);
    return true;
}

static bool PlanPlayerStepAction(PlayerStepPlan *plan, const uint8_t *ram,
    unsigned action, unsigned step) {
    PLAYER_OPS(D350, D363);
    const bool secondary = (ram[PLAYER_STEP_ACTOR_STATE] & 0x28u) != 0u;
    PLAYER_BRANCH(D365, secondary);
    if (secondary)
        return PlanPlayerStepSecondaryScript(plan);
    PLAYER_OPS(D367, D36A);
    PLAYER_BRANCH(D36C, action >= 4u);
    if (action >= 4u)
        return PlanPlayerStepSecondaryScript(plan);
    PLAYER_OPS(D36E, D370);
    const unsigned coordinate = ram[action < 2u ? PLAYER_STEP_TILE_Y : PLAYER_STEP_TILE_X];
    bool within_bounds = false;
    if (coordinate) {
        if (action == 0u || action == 2u) {
            const unsigned edge = ram[action == 0u ? PLAYER_STEP_BOX_MIN_Y : PLAYER_STEP_BOX_MIN_X];
            within_bounds = coordinate - 1u >= edge;
        } else {
            const uint8_t edge = (uint8_t)(ram[action == 1u ?
                PLAYER_STEP_BOX_MAX_Y : PLAYER_STEP_BOX_MAX_X] - 2u);
            within_bounds = edge >= coordinate;
        }
    }
    switch (action) {
    case 0u:
        PLAYER_OPS(D3B7, D3BC);
        PLAYER_BRANCH(D3BD, !coordinate);
        if (coordinate) PLAYER_OPS(D3BF, D3C0);
        PLAYER_OPS(D3C4, D3C4);
        break;
    case 1u:
        PLAYER_OPS(D3C5, D3CA);
        PLAYER_BRANCH(D3CB, !coordinate);
        if (coordinate) PLAYER_OPS(D3CD, D3D3);
        PLAYER_OPS(D3D6, D3D6);
        break;
    case 2u:
        PLAYER_OPS(D3D7, D3DC);
        PLAYER_BRANCH(D3DD, !coordinate);
        if (coordinate) PLAYER_OPS(D3DF, D3E0);
        PLAYER_OPS(D3E4, D3E4);
        break;
    default:
        PLAYER_OPS(D3E5, D3EA);
        PLAYER_BRANCH(D3EB, !coordinate);
        if (coordinate) PLAYER_OPS(D3ED, D3F3);
        PLAYER_OPS(D3F6, D3F6);
        break;
    }
    PLAYER_BRANCH(D373, !within_bounds);
    if (!within_bounds) {
        PLAYER_OPS(D3AE, D3AE);
        return true;
    }
    PLAYER_OPS(D375, D389);
    if (!PlanPlayerStepMovement(plan, step))
        return false;
    plan->landing = 0x83d38du;
    return true;
}

static bool PlanPlayerStep(const CpuState *cpu, const uint8_t *rom, size_t rom_size,
    PlayerStepPlan *plan) {
    plan->count = 0u;
    plan->landing = 0x83c245u;
    if (!cpu || !cpu->ram || !rom || rom_size <= PLAYER_STEP_CODE_TABLE + 3u)
        return false;
    const uint8_t *ram = cpu->ram;
    if (ram[PLAYER_STEP_SLOT] || ram[PLAYER_STEP_RECORD_OFFSET] ||
        ram[PLAYER_STEP_RECORD_OFFSET + 1u])
        return false;
    const unsigned direction = ram[PLAYER_STEP_DIRECTION];
    if (direction > 3u)
        return false;
    const unsigned step = rom[PLAYER_STEP_CODE_TABLE + direction];
    if (step > 6u || (step & 1u))
        return false;
    const unsigned width = ram[PLAYER_STEP_MAP_WIDTH];
    unsigned probe_x = ram[PLAYER_STEP_PROBE_X], probe_y = ram[PLAYER_STEP_PROBE_Y];
    if (step == 0u) probe_y = (probe_y + 1u) & 0xffu;
    else if (step == 6u) probe_x = (probe_x + 1u) & 0xffu;
    unsigned cell = probe_x + probe_y * width;
    const unsigned mask = (step == 0u || step == 4u) ? 0x10u : 0x20u;
    const bool blocked = (ram[PLAYER_STEP_MAP_ATTRIBUTES + cell] & mask) != 0u;
    PLAYER_OPS(C1F2, C1F2);
    PLAYER_OPS(C246, C24E);
    PLAYER_OPS(C1F5, C1F5);
    PLAYER_OPS(FBBD, FBC2);
    if (step == 0u) PLAYER_OPS(FBCE, FBD0);
    else if (step == 2u) PLAYER_OPS(FBD7, FBD7);
    else if (step == 4u) PLAYER_OPS(FBDE, FBDE);
    else PLAYER_OPS(FBE5, FBE7);
    PLAYER_OPS(FBF1, FBF6);
    PLAYER_OPS(F9B6, F9CF);
    PLAYER_OPS(FBF9, FBFD);
    if (step == 0u) PLAYER_OPS(FBD3, FBD5);
    else if (step == 2u) PLAYER_OPS(FBDA, FBDC);
    else if (step == 4u) PLAYER_OPS(FBE1, FBE3);
    else PLAYER_OPS(FBEA, FBEA);
    PLAYER_OPS(FBEC, FBEC);
    PLAYER_BRANCH(FBED, !blocked);
    if (blocked) PLAYER_OPS(FBEF, FBEF);
    PLAYER_OPS(FBF0, FBF0);
    PLAYER_OPS(FBC5, FBC5);
    PLAYER_OPS(C1F8, C1F8);
    PLAYER_BRANCH(C1FA, !blocked);
    if (blocked) {
        PLAYER_OPS(C1FC, C1FC);
        plan->landing = 0x83c1feu;
        return true;
    }
    unsigned x = ram[PLAYER_STEP_TILE_X], y = ram[PLAYER_STEP_TILE_Y];
    if (step == 0u) y = (y + 1u) & 0xffu;
    else if (step == 2u) x = (x - 1u) & 0xffu;
    else if (step == 4u) y = (y - 1u) & 0xffu;
    else x = (x + 1u) & 0xffu;
    cell = x + y * width;
    const bool turn = (ram[PLAYER_STEP_MAP_ATTRIBUTES + cell] & 1u) != 0u;
    PLAYER_OPS(C219, C21B);
    PLAYER_OPS(C0EF, C0F9);
    PLAYER_OPS(C21E, C21E);
    PLAYER_OPS(C246, C24E);
    PLAYER_OPS(C221, C221);
    if (!PlanPlayerStepMovement(plan, step))
        return false;
    PLAYER_OPS(C225, C225);
    PLAYER_OPS(F9AD, F9CF);
    PLAYER_OPS(C228, C22E);
    PLAYER_BRANCH(C230, turn);
    if (turn) {
        PLAYER_OPS(C206, C20F);
        if (!PlanPlayerStepAction(plan, ram, direction + 0x18u, step))
            return false;
        plan->landing = 0x83c213u;
        return true;
    }
    PLAYER_OPS(C232, C232);
    PLAYER_OPS(FC69, FC69);
    const bool debug = ram[PLAYER_STEP_DEBUG_INPUT] != 0u;
    const bool run_held = (ram[PLAYER_STEP_INPUT] & 0x80u) != 0u;
    PLAYER_BRANCH(FC6C, !debug);
    if (debug) {
        PLAYER_OPS(FC6E, FC70);
        PLAYER_BRANCH(FC72, !run_held);
        if (run_held) {
            PLAYER_OPS(FC74, FC7A);
        } else {
            PLAYER_OPS(FC7C, FC80);
            const bool keep_action = ram[PLAYER_STEP_ACTION] != 0x10u;
            PLAYER_BRANCH(FC82, keep_action);
            if (!keep_action)
                PLAYER_OPS(FC84, FC86);
        }
    }
    PLAYER_OPS(FC8A, FC8A);
    PLAYER_OPS(C235, C237);
    if (!PlanPlayerStepAction(plan, ram, direction, step))
        return false;
    if (plan->landing == 0x83d38du)
        return true;
    PLAYER_OPS(C23B, C23B);
    PLAYER_OPS(C0FA, C0FC);
    const bool acknowledge = (ram[PLAYER_STEP_CONTROL_LATCH] & 0x20u) != 0u;
    PLAYER_BRANCH(C0FF, !acknowledge);
    if (acknowledge)
        PLAYER_OPS(C101, C103);
    PLAYER_OPS(C107, C107);
    PLAYER_OPS(C23E, C243);
    return true;
}
#undef PLAYER_OPS
#undef PLAYER_BRANCH

typedef struct PlayerStepClock {
    FixedSpanClock span;
    const PlayerStepPlan *plan;
    unsigned offset;
    unsigned last_progress;
    uint16_t product;
} PlayerStepClock;

static void PreparePlayerStepClock(PlayerStepClock *clock) {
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

static uint8_t PlayerStepRead(void *context, uint32_t address) {
    PlayerStepClock *clock = context;
    PreparePlayerStepClock(clock);
    FixedSpanClock *span = &clock->span;
    assert(span->index < span->count);
    if (span->timing[span->index].pc != 0xf9c8u)
        return FixedSpanRead(span, address);
    bool progress = false;
    uint8_t value;
    /* The original multiplier result uses one paired hardware read. */
    if (span->remaining == 2u) {
        assert(address == 0x4216u);
        clock->product = Lufia2DecompFrameReturnReadWord(
            span->cpu, address, address + 1u, &progress);
        value = (uint8_t)clock->product;
    } else {
        assert(span->remaining == 1u && address == 0x4217u);
        value = (uint8_t)(clock->product >> 8);
    }
    span->data_master += cpu_region_speed(address);
    span->progress |= progress;
    if (!--span->remaining)
        FinishFixedSpanOpcode(span);
    return value;
}

static void PlayerStepWrite(void *context, uint32_t address, uint8_t value) {
    PlayerStepClock *clock = context;
    PreparePlayerStepClock(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static unsigned PlayerStepReserve(const PlayerStepPlan *plan) {
    unsigned master = 0u;
    for (unsigned opcode = 0u; opcode < plan->count; ++opcode) {
        const FixedSpanOpcode *timing = plan->opcodes + opcode;
        const unsigned bus = timing->fetched + timing->data_bytes;
        master += 8u * bus + 6u * (timing->cycles - bus);
    }
    return master + 80u * (master / 1284u + 2u);
}

void Lufia2PlayerStepHook(CpuState *cpu, uint32_t entry);

bool Lufia2DecompPlayerStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2PlayerStepHook)
        return false;
    switch (pc) {
    case 0x83c1f2u: return true;
#if defined(LUFIA2_HAVE_NATIVE_PLAYER_CONTINUATIONS)
    case 0x83c0efu: case 0x83c202u: case 0x83c206u:
    case 0x83c217u: case 0x83c243u: return true;
#endif
    default: return false;
    }
}

static bool PlayerStepWindowSupported(const CpuState *cpu, unsigned reserve) {
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->_flag_D || cpu->D ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->m_flag != 1u || cpu->x_flag != 0u ||
        cpu->host_return_valid != 2u || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x83c1f2u, 0x1ffcu, false, 1363u, reserve) ||
        !g_snes->apu || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize <= 0x88037u ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit || g_snes->vPos >= 262u)
        return false;
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    if ((end_line - g_snes->vPos) * 1364u - g_snes->hPos < reserve)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

static bool PreparePlayerStep(const CpuState *cpu, PlayerStepPlan *plan,
    unsigned *reserve) {
    if (!PlayerStepWindowSupported(cpu, 0u))
        return false;
    const unsigned budget = Lufia2DecompFrameOwnedSpanBudget(
        0x83c1f2u, 0x83c245u, Lufia2PlayerStepHook);
    static const uint32_t children[][2] = {
        {0x83c0efu, 0x83c108u}, {0x83c246u, 0x83c24fu},
        {0x83d350u, 0x83d416u}, {0x83f9adu, 0x83f9d0u},
        {0x83fb12u, 0x83fb2eu}, {0x83fbbdu, 0x83fbfeu},
        {0x83fc69u, 0x83fc8bu}
    };
    if (!budget || !Lufia2DecompFrameRangeAllows(
            0x83c1f2u, 0x83c245u, Lufia2DecompPlayerStepHookOwned))
        return false;
    for (unsigned child = 0u; child < sizeof children / sizeof *children; ++child)
        if (!Lufia2DecompFrameRangeAllows(children[child][0], children[child][1],
                Lufia2DecompPlayerStepHookOwned))
            return false;
    if (!PlanPlayerStep(cpu, g_snes->cart->rom, g_snes->cart->romSize, plan) ||
        plan->count > budget)
        return false;
    *reserve = PlayerStepReserve(plan);
    return PlayerStepWindowSupported(cpu, *reserve);
}

void Lufia2PlayerStepHook(CpuState *cpu, uint32_t entry) {
    if (entry != 0x83c1f2u) {
#if defined(LUFIA2_HAVE_NATIVE_PLAYER_CONTINUATIONS)
        ActorBridgePlayerContinuation(cpu, entry);
#endif
        return;
    }
    PlayerStepPlan plan;
    unsigned reserve;
    if (!PreparePlayerStep(cpu, &plan, &reserve))
        return;
    const uint64_t start = cpu->master_cycles;
    PlayerStepClock clock = {.span = {.cpu = cpu, .bank = 0x830000u,
        .timing = plan.opcodes, .count = plan.count < 32u ? plan.count : 32u},
        .plan = &plan};
    const Lufia2Memory memory = {PlayerStepRead, PlayerStepWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2PlayerSlotResumeStep(&memory, &state);
    PreparePlayerStepClock(&clock);
    assert(clock.offset == plan.count && !clock.span.remaining);
    assert(result.flow == (plan.landing == 0x83c245u ? LUFIA2_EXECUTION_RETURNED : LUFIA2_EXECUTION_BOUNDARY) && result.pc == plan.landing);
    Lufia2BridgeStoreCpuState(cpu, &state);
    cpu->host_return_valid = 2u;
    assert(cpu->master_cycles - start <= reserve);
    Lufia2DecompFrameReturnCompleteSpan(plan.count, clock.last_progress);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#if defined(LUFIA2_HAVE_NATIVE_PLAYER_CONTINUATIONS)
static void ActorBridgePlayerContinuation(CpuState *cpu, uint32_t entry) {
    uint32_t end;
    switch (entry) {
    case 0x83c0efu: end = 0x83c0f9u; break;
    case 0x83c202u: case 0x83c217u: case 0x83c243u: end = 0x83c245u; break;
    case 0x83c206u: end = 0x83c20fu; break;
    default: return;
    }
    if (cpu != &g_cpu || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        cpu->D || cpu->_flag_D || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - 256u ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, 256u, 0x1ffcu, false, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2DecompPlayerStepHookOwned))
        return;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return;
    const unsigned budget = Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2PlayerStepHook);
    FixedSpanOpcode timing[6];
    unsigned count = 0u;
    const bool probe = entry == 0x83c0efu;
    if (probe) {
        memcpy(timing, field_leader_probe_timing, sizeof field_leader_probe_timing);
        count = 4u;
    } else {
        bool turn = entry == 0x83c206u;
        if (entry == 0x83c202u) {
            timing[count++] = (FixedSpanOpcode){0xc202u, 2u, 3u, 0u};
            timing[count++] = (FixedSpanOpcode){0xc204u, 2u,
                (uint8_t)(cpu->_flag_C ? 3u : 2u), 0u};
            turn = !cpu->_flag_C;
        } else if (entry == 0x83c217u) {
            timing[count++] = (FixedSpanOpcode){0xc217u, 2u, 3u, 0u};
        }
        if (turn) {
            static const FixedSpanOpcode request[] = {
                {0xc206u, 2u, 3u, 1u}, {0xc208u, 4u, 5u, 1u},
                {0xc20cu, 1u, 2u, 0u}, {0xc20du, 2u, 2u, 0u}
            };
            memcpy(timing + count, request, sizeof request);
            count += 4u;
        } else {
            timing[count++] = (FixedSpanOpcode){0xc243u, 2u, 3u, 0u};
        }
    }
    if (budget < count)
        return;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u,
        .timing = timing, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = probe
        ? Lufia2FieldProbeLeaderPosition(&memory, &state)
        : Lufia2PlayerSlotContinueStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == (probe ? LUFIA2_EXECUTION_RETURNED : LUFIA2_EXECUTION_BOUNDARY));
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_ITEM_REGION_CLOCK)
enum { ITEM_REGION_RECORD_LIMIT = 8u };

typedef struct ItemRegionPlan {
    FixedSpanOpcode opcodes[LUFIA2_FIELD_ITEM_REGION_OPCODE_BUDGET - 2u];
    unsigned count;
    uint32_t landing;
} ItemRegionPlan;

static void AppendItemRegionOpcode(ItemRegionPlan *plan, unsigned pc,
    unsigned fetched, unsigned cycles, unsigned data) {
    assert(plan->count < sizeof plan->opcodes / sizeof *plan->opcodes);
    plan->opcodes[plan->count++] = (FixedSpanOpcode){pc, fetched, cycles, data};
}

static unsigned ItemRegionIndexedReadCycles(unsigned offset, unsigned field) {
    return 4u + (offset + field >= 0x100u);
}

static bool PlanItemRegionRectangle(ItemRegionPlan *plan, const uint8_t *record,
    unsigned x, unsigned y, unsigned record_offset, bool alternate) {
    const unsigned pc = alternate ? 0xb680u : 0xb65au;
    const unsigned offset = alternate ? 9u : 5u;
#define RECT_OPCODE(delta, fetched, cycles, data) \
    AppendItemRegionOpcode(plan, pc + delta, fetched, cycles, data)
    RECT_OPCODE(0u, 2u, 3u, 1u);
    RECT_OPCODE(2u, 3u, ItemRegionIndexedReadCycles(record_offset, offset), 1u);
    RECT_OPCODE(5u, 2u, x < record[offset] ? 3u : 2u, 0u);
    if (x < record[offset])
        return false;
    RECT_OPCODE(7u, 3u, ItemRegionIndexedReadCycles(record_offset, offset + 2u), 1u);
    RECT_OPCODE(10u, 2u, x >= record[offset + 2u] ? 3u : 2u, 0u);
    if (x >= record[offset + 2u])
        return false;
    RECT_OPCODE(12u, 2u, 3u, 1u);
    RECT_OPCODE(14u, 3u, ItemRegionIndexedReadCycles(record_offset, offset + 1u), 1u);
    RECT_OPCODE(17u, 2u, y < record[offset + 1u] ? 3u : 2u, 0u);
    if (y < record[offset + 1u])
        return false;
    RECT_OPCODE(19u, 3u, ItemRegionIndexedReadCycles(record_offset, offset + 3u), 1u);
    RECT_OPCODE(22u, 2u, y >= record[offset + 3u] ? 3u : 2u, 0u);
#undef RECT_OPCODE
    return y < record[offset + 3u];
}

static bool PlanItemRegion(const CpuState *cpu, ItemRegionPlan *plan) {
    const uint8_t *ram = cpu->ram;
    const unsigned x = ram[0x6bau], y = ram[0x6e2u];
    unsigned offset = ram[0xf002u] | (unsigned)ram[0xf003u] << 8;
    unsigned item = 0xffu;
    const uint8_t *selected = NULL;
    *plan = (ItemRegionPlan){0};
#define ITEM_OPCODE(pc, fetched, cycles, data) \
    AppendItemRegionOpcode(plan, pc, fetched, cycles, data)
    ITEM_OPCODE(0xb63bu, 1u, 3u, 1u);
    ITEM_OPCODE(0xb63cu, 3u, 4u, 1u);
    ITEM_OPCODE(0xb63fu, 2u, 3u, 1u);
    ITEM_OPCODE(0xb641u, 3u, 4u, 1u);
    ITEM_OPCODE(0xb644u, 2u, 3u, 1u);
    ITEM_OPCODE(0xb646u, 2u, 2u, 0u);
    ITEM_OPCODE(0xb648u, 1u, 3u, 1u);
    ITEM_OPCODE(0xb649u, 1u, 4u, 1u);
    ITEM_OPCODE(0xb64au, 2u, 3u, 0u);
    ITEM_OPCODE(0xb64cu, 3u, 5u, 2u);
    ITEM_OPCODE(0xb64fu, 2u, 2u, 0u);
    ITEM_OPCODE(0xb651u, 2u, 3u, 1u);
    for (unsigned inspected = 0u; inspected < ITEM_REGION_RECORD_LIMIT; ++inspected) {
        /* Keep previewed records within one WRAM bank. */
        if (offset > 0xff2u)
            return false;
        const uint8_t *record = ram + 0xf000u + offset;
        ITEM_OPCODE(0xb653u, 3u, ItemRegionIndexedReadCycles(offset, 0u), 1u);
        ITEM_OPCODE(0xb656u, 2u, 2u, 0u);
        ITEM_OPCODE(0xb658u, 2u, record[0] == 0xffu ? 3u : 2u, 0u);
        if (record[0] == 0xffu)
            break;
        bool alternate = false;
        bool found = PlanItemRegionRectangle(plan, record, x, y, offset, false);
        if (!found) {
            ITEM_OPCODE(0xb679u, 3u, ItemRegionIndexedReadCycles(offset, 9u), 1u);
            ITEM_OPCODE(0xb67cu, 2u, 2u, 0u);
            ITEM_OPCODE(0xb67eu, 2u, record[9] == 0xffu ? 3u : 2u, 0u);
            if (record[9] != 0xffu) {
                alternate = true;
                found = PlanItemRegionRectangle(plan, record, x, y, offset, true);
            }
        }
        if (found) {
            const unsigned pc = alternate ? 0xb698u : 0xb672u;
            ITEM_OPCODE(pc, 3u, ItemRegionIndexedReadCycles(offset, 13u), 1u);
            ITEM_OPCODE(pc + 3u, 2u, 3u, 1u);
            ITEM_OPCODE(pc + 5u, 2u, 3u, 0u);
            selected = record;
            item = record[13];
            break;
        }
        ITEM_OPCODE(0xb69fu, 2u, 3u, 0u);
        ITEM_OPCODE(0xb6a1u, 1u, 2u, 0u);
        ITEM_OPCODE(0xb6a2u, 1u, 2u, 0u);
        ITEM_OPCODE(0xb6a3u, 3u, 3u, 0u);
        ITEM_OPCODE(0xb6a6u, 1u, 2u, 0u);
        ITEM_OPCODE(0xb6a7u, 2u, 3u, 0u);
        ITEM_OPCODE(0xb6a9u, 2u, 3u, 0u);
        offset += 15u;
        if (inspected + 1u == ITEM_REGION_RECORD_LIMIT) {
            plan->landing = 0x8eb653u;
            return true;
        }
    }
    ITEM_OPCODE(0xb6abu, 2u, 3u, 1u);
    ITEM_OPCODE(0xb6adu, 2u, 2u, 0u);
    ITEM_OPCODE(0xb6afu, 1u, 2u, 0u);
    ITEM_OPCODE(0xb6b0u, 2u, item == 0xffu ? 2u : 3u, 0u);
    if (item == 0xffu) {
        ITEM_OPCODE(0xb6b2u, 3u, 4u, 0u);
    } else {
        const unsigned facing = ram[0x1d09du];
        ITEM_OPCODE(0xb6b5u, 4u, 5u, 1u);
        ITEM_OPCODE(0xb6b9u, 2u, 2u, 0u);
        ITEM_OPCODE(0xb6bbu, 2u, facing == 0u ? 3u : 2u, 0u);
        bool accepted;
        assert(selected);
        if (facing == 0u) {
            ITEM_OPCODE(0xb6c4u, 2u, 3u, 1u);
            ITEM_OPCODE(0xb6c6u, 3u, ItemRegionIndexedReadCycles(offset, 2u), 1u);
            accepted = y >= selected[2];
            ITEM_OPCODE(0xb6c9u, 2u, accepted ? 2u : 3u, 0u);
            if (accepted)
                ITEM_OPCODE(0xb6cbu, 2u, 3u, 0u);
        } else {
            ITEM_OPCODE(0xb6bdu, 2u, 2u, 0u);
            ITEM_OPCODE(0xb6bfu, 2u, facing == 1u ? 3u : 2u, 0u);
            if (facing == 1u) {
                ITEM_OPCODE(0xb6cdu, 3u, ItemRegionIndexedReadCycles(offset, 2u), 1u);
                ITEM_OPCODE(0xb6d0u, 2u, 3u, 1u);
                accepted = selected[2] >= y;
                ITEM_OPCODE(0xb6d2u, 2u, accepted ? 2u : 3u, 0u);
            } else {
                ITEM_OPCODE(0xb6c1u, 1u, 2u, 0u);
                ITEM_OPCODE(0xb6c2u, 2u, 3u, 0u);
                accepted = false;
            }
        }
        if (accepted) {
            ITEM_OPCODE(0xb6d4u, 3u, ItemRegionIndexedReadCycles(offset, 0u), 1u);
            ITEM_OPCODE(0xb6d7u, 4u, 5u, 1u);
            ITEM_OPCODE(0xb6dbu, 2u, 2u, 0u);
            ITEM_OPCODE(0xb6ddu, 3u, 3u, 0u);
            plan->landing = 0x8eb6e0u;
            return true;
        }
    }
    ITEM_OPCODE(0xb738u, 1u, 4u, 1u);
#undef ITEM_OPCODE
    plan->landing = 0x8eb739u;
    return true;
}

static bool ItemRegionWindowSupported(const CpuState *cpu, unsigned reserve) {
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->_flag_D || cpu->D ||
        cpu->PB != 0x8eu || cpu->DB != 0x83u || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        cpu->host_return_valid != 3u || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
        !Lufia2DecompFramePairedCallReady(cpu, 0x8eb63bu) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x8eb63bu, 0x1ffcu, false, 1363u, reserve) ||
        !g_snes->apu || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize <= 0x73739u ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit || g_snes->vPos >= 262u)
        return false;
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    if ((end_line - g_snes->vPos) * 1364u - g_snes->hPos < reserve)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

RecompReturn Lufia2TimedItemRegion(CpuState *cpu) {
    ItemRegionPlan plan;
    const uint32_t return_pc = Lufia2DecompFramePairedReturnPc(cpu, 0x8eb63bu);
    if (!ItemRegionWindowSupported(cpu, 0u) ||
        (return_pc != 0x83c217u && return_pc != 0x83bd62u) ||
        (cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8) !=
            (uint16_t)(return_pc - 1u) || cpu->ram[cpu->S + 3u] != 0x83u ||
        !Lufia2DecompFrameRangeQuiet(0x8eb63bu, 0x8eb6e0u) ||
        !Lufia2DecompFrameRangeQuiet(0x8eb738u, 0x8eb73au) ||
        !PlanItemRegion(cpu, &plan) ||
        !ItemRegionWindowSupported(cpu, FieldMapClockReserve(plan.opcodes, plan.count))) {
        const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
        return Lufia2BridgeFallback(cpu, &frame, 0x8eb63bu);
    }
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, return_pc};
    PairedSpanClock clock = BeginPairedSpanClock(cpu, 0x8eb63bu, plan.opcodes, plan.count);
    const Lufia2Memory memory = {PairedSpanRead, PairedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldItemRegionProbeStep(
        &memory, &state, 0x8eb63bu, ITEM_REGION_RECORD_LIMIT);
    PreparePairedSpan(&clock);
    assert(clock.offset == plan.count && !clock.span.remaining && result.pc == plan.landing);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x8eb739u);
    bool progress = false;
    const RecompReturn returned = Lufia2BridgeReturnTimedLongCallWithProgress(
        cpu, &frame, result.pc, &progress);
    Lufia2DecompFramePairedAccountSpan(cpu, 0x8eb63bu, 1u, progress);
    return returned;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_FIELD_MAP_CLOCK) && defined(LUFIA2_HAVE_NATIVE_VEHICLE_TERRAIN)
enum { VEHICLE_TERRAIN_MAX_OPCODES = 96u };

static const FixedSpanOpcode vehicle_terrain_timing[] = {
    {0xbbafu, 3u, 4u, 1u}, {0xbbb2u, 2u, 3u, 1u},
    {0xbbb4u, 3u, 4u, 1u}, {0xbbb7u, 2u, 3u, 1u},
    {0xbbb9u, 4u, 8u, 3u}, {0xbbbdu, 2u, 2u, 0u},
    {0xbbbfu, 2u, 2u, 0u}, {0xbbc1u, 2u, 3u, 1u},
    {0xbbc3u, 4u, 8u, 3u}, {0xbbc7u, 4u, 8u, 3u},
    {0xbbcbu, 2u, 2u, 0u}, {0xbbcdu, 2u, 2u, 0u},
    {0xbbcfu, 1u, 2u, 0u}
};

static const FixedSpanOpcode vehicle_direction_timing[] = {
    {0xfb12u, 1u, 3u, 0u}, {0xfb13u, 2u, 2u, 0u},
    {0xfb15u, 1u, 3u, 0u}, {0xfb16u, 1u, 2u, 0u},
    {0xfb17u, 3u, 6u, 2u}
};

_Static_assert(2u * (sizeof field_map_value_timing / sizeof *field_map_value_timing) +
    sizeof vehicle_terrain_timing / sizeof *vehicle_terrain_timing +
    sizeof vehicle_direction_timing / sizeof *vehicle_direction_timing + 4u <=
    LUFIA2_FIELD_VEHICLE_OPCODE_BUDGET - 2u, "reserve the original call and return");

typedef struct VehicleTerrainPlan {
    FixedSpanOpcode opcodes[VEHICLE_TERRAIN_MAX_OPCODES];
    uint8_t banks[VEHICLE_TERRAIN_MAX_OPCODES];
    unsigned count;
    uint32_t landing;
} VehicleTerrainPlan;

static void AppendVehicleOpcode(VehicleTerrainPlan *plan, unsigned bank,
    FixedSpanOpcode opcode) {
    assert(plan->count < VEHICLE_TERRAIN_MAX_OPCODES);
    plan->banks[plan->count] = (uint8_t)bank;
    plan->opcodes[plan->count++] = opcode;
}

static void AppendVehicleParent(VehicleTerrainPlan *plan, unsigned index,
    bool branch_taken) {
    FixedSpanOpcode opcode = vehicle_terrain_timing[index];
    opcode.cycles += branch_taken;
    AppendVehicleOpcode(plan, 0x8eu, opcode);
}

static void AppendVehicleMapProbe(VehicleTerrainPlan *plan) {
    for (unsigned i = 0u; i < sizeof field_map_value_timing / sizeof *field_map_value_timing; ++i)
        AppendVehicleOpcode(plan, 0x83u, field_map_value_timing[i]);
    AppendVehicleOpcode(plan, 0x83u, (FixedSpanOpcode){0xfb8au, 1u, 6u, 3u});
}

static bool VehicleTerrainValue(const uint8_t *ram, unsigned x, unsigned y,
    unsigned layer, unsigned *value) {
    const unsigned base = ram[0x1d008u + layer] |
        (unsigned)ram[0x1d009u + layer] << 8;
    const uint16_t cell = (uint16_t)(base + 2u * (x + y * ram[0x5b9u]));
    if (cell == 0xffffu)
        return false;
    const unsigned tile = (ram[0x10000u + cell] |
        (unsigned)ram[0x10001u + cell] << 8) & 0x3ffu;
    const unsigned attributes = ram[0x1d03eu] | (unsigned)ram[0x1d03fu] << 8;
    *value = ram[0x10000u + (uint16_t)(attributes + tile)];
    return true;
}

static bool PlanVehicleTerrain(const uint8_t *ram, VehicleTerrainPlan *plan) {
    *plan = (VehicleTerrainPlan){0};
    const unsigned layer = ram[0x5aau] | (unsigned)ram[0x5abu] << 8;
    const unsigned direction = ram[0x23u];
    if (layer > 6u || (layer & 1u) || direction > 6u || (direction & 1u))
        return false;
    unsigned x = ram[0x6bau], y = ram[0x6e2u], value;
    if (!VehicleTerrainValue(ram, x, y, layer, &value))
        return false;
    for (unsigned i = 0u; i < 5u; ++i)
        AppendVehicleParent(plan, i, false);
    AppendVehicleMapProbe(plan);
    AppendVehicleParent(plan, 5u, false);
    AppendVehicleParent(plan, 6u, value != 6u);
    if (value == 6u) {
        AppendVehicleParent(plan, 7u, false);
        AppendVehicleParent(plan, 8u, false);
        for (unsigned i = 0u; i < sizeof vehicle_direction_timing / sizeof *vehicle_direction_timing; ++i)
            AppendVehicleOpcode(plan, 0x83u, vehicle_direction_timing[i]);
        const unsigned modify = 0xfb22u + 3u * (direction / 2u);
        AppendVehicleOpcode(plan, 0x83u, (FixedSpanOpcode){modify, 2u, 5u, 2u});
        AppendVehicleOpcode(plan, 0x83u, (FixedSpanOpcode){modify + 2u, 1u, 6u, 3u});
        if (direction == 0u)
            y = (uint8_t)(y + 1u);
        else if (direction == 2u)
            x = (uint8_t)(x - 1u);
        else if (direction == 4u)
            y = (uint8_t)(y - 1u);
        else
            x = (uint8_t)(x + 1u);
        if (!VehicleTerrainValue(ram, x, y, layer, &value))
            return false;
        AppendVehicleParent(plan, 9u, false);
        AppendVehicleMapProbe(plan);
        AppendVehicleParent(plan, 10u, false);
        AppendVehicleParent(plan, 11u, value == 6u);
        if (value == 6u) {
            plan->landing = 0x8ebbd1u;
            return true;
        }
    }
    AppendVehicleParent(plan, 12u, false);
    plan->landing = 0x8ebbd0u;
    return true;
}

typedef struct VehicleTerrainClock {
    FixedSpanClock span;
    const VehicleTerrainPlan *plan;
    unsigned offset;
    unsigned last_progress;
    bool paired;
    bool fetch_dispatch_opcode;
    uint16_t product;
} VehicleTerrainClock;

static bool VehicleTerrainDispatchFetch(const VehicleTerrainClock *clock, unsigned index) {
    return clock->fetch_dispatch_opcode &&
        (clock->plan->banks[index] == 0x8eu || clock->plan->opcodes[index].pc >= 0xfb00u);
}

static void PrepareVehicleTerrainClock(VehicleTerrainClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index < clock->span.count)
            return;
        for (unsigned opcode = 0u, mask = clock->span.progress_mask;
             mask; ++opcode, mask >>= 1u)
            if (mask & 1u)
                clock->last_progress = clock->offset + opcode + 1u;
        if (clock->paired && clock->span.count)
            Lufia2DecompFramePairedAccountSpan(clock->span.cpu, 0x8ebbafu,
                clock->span.count, clock->span.progress_mask);
        clock->offset += clock->span.count;
        if (clock->offset == clock->plan->count)
            return;
        unsigned count = 1u;
        const unsigned bank = clock->plan->banks[clock->offset];
        while (count < 32u && clock->offset + count < clock->plan->count &&
            clock->plan->banks[clock->offset + count] == bank &&
            VehicleTerrainDispatchFetch(clock, clock->offset + count) ==
                VehicleTerrainDispatchFetch(clock, clock->offset))
            ++count;
        clock->span = (FixedSpanClock){.cpu = clock->span.cpu, .bank = bank << 16,
            .timing = clock->plan->opcodes + clock->offset, .count = count,
            .fetch_dispatch_opcode = VehicleTerrainDispatchFetch(clock, clock->offset)};
    }
}

static uint8_t VehicleTerrainRead(void *context, uint32_t address) {
    VehicleTerrainClock *clock = context;
    PrepareVehicleTerrainClock(clock);
    FixedSpanClock *span = &clock->span;
    assert(clock->offset < clock->plan->count && span->index < span->count);
    if (clock->fetch_dispatch_opcode && span->bank == 0x830000u &&
        span->timing[span->index].pc == 0xf9edu && span->remaining == 2u)
        Lufia2FetchCode(span->cpu, 0x83f9edu, 1u);
    if (span->bank != 0x830000u || span->timing[span->index].pc != 0xfa09u)
        return FixedSpanRead(span, address);
    bool progress = false;
    uint8_t value;
    /* The original multiplier result is a paired hardware bus read. */
    if (span->remaining == 2u) {
        assert(address == 0x4216u);
        clock->product = Lufia2DecompFrameReturnReadWord(
            span->cpu, address, address + 1u, &progress);
        value = (uint8_t)clock->product;
    } else {
        assert(span->remaining == 1u && address == 0x4217u);
        value = (uint8_t)(clock->product >> 8);
    }
    span->data_master += cpu_region_speed(address);
    span->progress |= progress;
    if (!--span->remaining)
        FinishFixedSpanOpcode(span);
    return value;
}

static void VehicleTerrainWrite(void *context, uint32_t address, uint8_t value) {
    VehicleTerrainClock *clock = context;
    PrepareVehicleTerrainClock(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static uint8_t VehicleTerrainChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    const Lufia2Memory *memory = context;
    assert(frame_size == 3u);
    state->program_bank = 0x83u;
    if (target == 0x83fb71u)
        Lufia2ActorReadMapCellValue(memory, state);
    else {
        assert(target == 0x83fb12u);
        const uint32_t returned = Lufia2ActorMovementStep(memory, state);
        assert(returned != 0u);
        (void)returned;
    }
    const uint8_t low = memory->read_byte(memory->context, ++state->stack);
    const uint8_t high = memory->read_byte(memory->context, ++state->stack);
    state->program_bank = memory->read_byte(memory->context, ++state->stack);
    assert((((uint32_t)state->program_bank << 16) |
        (uint16_t)((low | (unsigned)high << 8) + 1u)) == site + 4u);
    return 1u;
}

bool Lufia2VehicleTerrainHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x8ebbafu && hook == Lufia2VehicleTerrainHook;
}

static bool VehicleTerrainWindowSupported(const CpuState *cpu, unsigned reserve, bool paired) {
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->_flag_D || cpu->D ||
        cpu->PB != 0x8eu || cpu->DB != 0x83u || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->host_return_valid != 3u || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
        (paired ? !Lufia2DecompFramePairedCallReady(cpu, 0x8ebbafu)
                : !Lufia2DecompFrameReturnCpuReady()) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x8ebbafu, 0x1ffcu, false, 1363u, reserve) ||
        !g_snes->apu || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize <= 0x73bd1u ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit || g_snes->vPos >= 262u)
        return false;
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    if ((end_line - g_snes->vPos) * 1364u - g_snes->hPos < reserve)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

static bool PrepareVehicleTerrain(const CpuState *cpu, VehicleTerrainPlan *plan,
    unsigned *reserve) {
    if (!VehicleTerrainWindowSupported(cpu, 0u, false) ||
        Lufia2DecompFrameSchedulerBounces())
        return false;
    const unsigned budget = Lufia2DecompFrameOwnedSpanBudget(
        0x8ebbafu, 0x8ebbd1u, Lufia2VehicleTerrainHook);
    if (!budget || !Lufia2DecompFrameRangeQuiet(0x83f9d4u, 0x83fa12u) ||
        !Lufia2DecompFrameRangeQuiet(0x83fb12u, 0x83fb2eu) ||
        !Lufia2DecompFrameRangeQuiet(0x83fb71u, 0x83fb8bu) ||
        !PlanVehicleTerrain(cpu->ram, plan) || plan->count > budget)
        return false;
    *reserve = FieldMapClockReserve(plan->opcodes, plan->count);
    return VehicleTerrainWindowSupported(cpu, *reserve, false);
}

void Lufia2VehicleTerrainHook(CpuState *cpu, uint32_t entry) {
    if (entry != 0x8ebbafu)
        return;
    VehicleTerrainPlan plan;
    unsigned reserve;
    if (!PrepareVehicleTerrain(cpu, &plan, &reserve))
        return;
    const uint64_t start = cpu->master_cycles;
    VehicleTerrainClock clock = {.span = {.cpu = cpu}, .plan = &plan};
    const Lufia2Memory memory = {VehicleTerrainRead, VehicleTerrainWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldProbeVehicleTerrain(
        &memory, &state, VehicleTerrainChild, (void *)&memory);
    PrepareVehicleTerrainClock(&clock);
    assert(clock.offset == plan.count && !clock.span.remaining);
    assert(result.flow == (plan.landing == 0x8ebbd0u ? LUFIA2_EXECUTION_RETURNED :
        LUFIA2_EXECUTION_BOUNDARY) && result.pc == plan.landing);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2DecompFrameReturnCompleteSpan(plan.count, clock.last_progress);
    interp_bridge_pre_opcode_redirect(result.pc);
}


RecompReturn Lufia2TimedVehicleTerrain(CpuState *cpu) {
    VehicleTerrainPlan plan;
    const uint32_t return_pc = Lufia2DecompFramePairedReturnPc(cpu, 0x8ebbafu);
    if (!VehicleTerrainWindowSupported(cpu, 0u, true) ||
        (return_pc != 0x83c202u && return_pc != 0x83bd6bu) ||
        (cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8) != (uint16_t)(return_pc - 1u) ||
        cpu->ram[cpu->S + 3u] != 0x83u ||
        !Lufia2DecompFrameRangeAllows(0x8ebbafu, 0x8ebbd1u, Lufia2VehicleTerrainHookOwned) ||
        !Lufia2DecompFrameRangeQuiet(0x83f9d4u, 0x83fa12u) ||
        !Lufia2DecompFrameRangeQuiet(0x83fb12u, 0x83fb2eu) ||
        !Lufia2DecompFrameRangeQuiet(0x83fb71u, 0x83fb8bu) ||
        !PlanVehicleTerrain(cpu->ram, &plan) ||
        plan.count + 2u > LUFIA2_FIELD_VEHICLE_OPCODE_BUDGET ||
        !VehicleTerrainWindowSupported(cpu, FieldMapClockReserve(plan.opcodes, plan.count), true)) {
        const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
        return Lufia2BridgeFallback(cpu, &frame, 0x8ebbafu);
    }
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, return_pc};
    VehicleTerrainClock clock = {.span = {.cpu = cpu}, .plan = &plan, .paired = true,
        .fetch_dispatch_opcode = return_pc == 0x83bd6bu};
    const Lufia2Memory memory = {VehicleTerrainRead, VehicleTerrainWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldProbeVehicleTerrain(
        &memory, &state, VehicleTerrainChild, (void *)&memory);
    PrepareVehicleTerrainClock(&clock);
    assert(clock.offset == plan.count && !clock.span.remaining && result.pc == plan.landing);
    Lufia2BridgeStoreCpuState(cpu, &state);
    /* The original map children finish through their paired JSR ABI. */
    cpu->host_return_valid = 2u;
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc,
            frame.entry_s, frame.hrv);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x8ebbd0u);
    bool progress = false;
    if (clock.fetch_dispatch_opcode)
        Lufia2FetchCode(cpu, result.pc, 1u);
    const RecompReturn returned = Lufia2BridgeReturnTimedLongCallWithProgress(
        cpu, &frame, result.pc, &progress);
    Lufia2DecompFramePairedAccountSpan(cpu, 0x8ebbafu, 1u, progress);
    return returned;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_EVENT_TIMER_STEPS)
#include "lufia2/event_timer_steps.h"

_Static_assert(LUFIA2_EVENT_TIMER_MAX_OPCODES <= 32u, "Event timer progress mask");

static unsigned PlanEventTimerStep(const CpuState *cpu, uint32_t entry,
                                   FixedSpanOpcode *plan, uint32_t *next) {
    unsigned count = 0u;
    unsigned slot = cpu->X;
#define TIMER_OPCODE(pc, fetched, cycles, data)                                        \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x80cbaeu) {
        TIMER_OPCODE(0xcbaeu, 1u, 3u, 1u);
        TIMER_OPCODE(0xcbafu, 1u, 3u, 1u);
        TIMER_OPCODE(0xcbb0u, 2u, 3u, 0u);
        TIMER_OPCODE(0xcbb2u, 3u, 4u, 1u);
        TIMER_OPCODE(0xcbb5u, 2u, 2u, 0u);
        TIMER_OPCODE(0xcbb7u, 3u, 6u, 2u);
        TIMER_OPCODE(0xcbbau, 3u, 3u, 0u);
        slot = 0u;
    }
    if (entry == 0x80cbaeu || entry == 0x80cbbdu) {
        for (unsigned i = 0u; i < 2u; ++i) {
            const uint8_t timer = cpu->ram[0x1d18cu + slot];
            const bool active = (timer & 0x80u) != 0u;
            TIMER_OPCODE(0xcbbdu, 4u, 5u, 1u);
            TIMER_OPCODE(0xcbc1u, 2u, active ? 2u : 3u, 0u);
            if (active) {
                TIMER_OPCODE(0xcbc3u, 1u, 2u, 0u);
                TIMER_OPCODE(0xcbc4u, 4u, 5u, 1u);
                TIMER_OPCODE(0xcbc8u, 2u, 2u, 0u);
                TIMER_OPCODE(0xcbcau, 2u, timer == 0x81u ? 2u : 3u, 0u);
                if (timer == 0x81u) {
                    *next = 0x80cbccu;
                    return count;
                }
            }
            TIMER_OPCODE(0xcbf0u, 1u, 2u, 0u);
            TIMER_OPCODE(0xcbf1u, 3u, 3u, 0u);
            TIMER_OPCODE(0xcbf4u, 2u, slot == 7u ? 2u : 3u, 0u);
            if (++slot == 8u) {
                *next = 0x80cbf6u;
                return count;
            }
        }
        *next = 0x80cbbdu;
        return count;
    }
    if (entry == 0x80cbf6u) {
        TIMER_OPCODE(0xcbf6u, 3u, 3u, 0u);
        slot = 7u;
    }
    if (entry == 0x80cbf6u || entry == 0x80cbf9u) {
        for (unsigned i = 0u; i < 2u; ++i) {
            const bool active = (cpu->ram[0x1d18cu + slot] & 0x80u) != 0u;
            TIMER_OPCODE(0xcbf9u, 4u, 5u, 1u);
            TIMER_OPCODE(0xcbfdu, 2u, active ? 2u : 3u, 0u);
            if (active) {
                TIMER_OPCODE(0xcbffu, 2u, 2u, 0u);
                TIMER_OPCODE(0xcc01u, 3u, 6u, 2u);
                TIMER_OPCODE(0xcc04u, 2u, 3u, 0u);
                *next = 0x80cc09u;
                return count;
            }
            TIMER_OPCODE(0xcc06u, 1u, 2u, 0u);
            TIMER_OPCODE(0xcc07u, 2u, slot == 0u ? 2u : 3u, 0u);
            if (!slot--) {
                *next = 0x80cc09u;
                return count;
            }
        }
        *next = 0x80cbf9u;
        return count;
    }
    const bool redraw = cpu->ram[(cpu->DB == 0x7fu ? 0x10000u : 0u) + 0x1273u] != 0u;
    TIMER_OPCODE(0xcc09u, 3u, 4u, 1u);
    TIMER_OPCODE(0xcc0cu, 2u, redraw ? 2u : 3u, 0u);
    if (!redraw) {
        TIMER_OPCODE(0xcc23u, 1u, 4u, 1u);
        TIMER_OPCODE(0xcc24u, 1u, 4u, 1u);
    }
    *next = redraw ? 0x80cc0eu : 0x80cc25u;
#undef TIMER_OPCODE
    return count;
}

void Lufia2EventTimerStepHook(CpuState *cpu, uint32_t entry) {
    const unsigned reserve = 768u;
    if (!Lufia2EventTimerStepHookOwned(entry, Lufia2EventTimerStepHook) || cpu != &g_cpu ||
        !cpu->ram || cpu->PB != 0x80u || cpu->D || cpu->_flag_D || cpu->m_flag != 1u ||
        cpu->x_flag ||
        !(cpu->DB == 0x7eu || cpu->DB == 0x7fu || (cpu->DB & 0x7fu) < 0x40u) ||
        ((entry == 0x80cbbdu || entry == 0x80cbf9u) && cpu->X >= 8u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowTimingSupported(cpu, entry, reserve, 0x1ffdu, false) ||
        g_snes->dma->hdmaPendingInit ||
        (!g_snes->hdmaBeamOff && Lufia2BridgeHdmaMayTransfer()))
        return;
    const uint32_t fence = entry <= 0x80cbbdu   ? 0x80cbf6u
                           : entry <= 0x80cbf9u ? 0x80cc09u
                                                : 0x80cc25u;
    if (!Lufia2DecompFrameRangeAllows(entry, fence, Lufia2EventTimerStepHookOwned))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[LUFIA2_EVENT_TIMER_MAX_OPCODES];
    uint32_t next;
    const unsigned count = PlanEventTimerStep(cpu, entry, timing, &next);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, fence, Lufia2EventTimerStepHook) <
        count)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned fetched = fence - entry < 32u ? fence - entry : 32u;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, fetched, &fetch);
    FixedSpanClock clock = {.cpu = cpu,
                            .bank = 0x800000u,
                            .timing = timing,
                            .count = count,
                            .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result =
        Lufia2FieldEventTimerStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

bool Lufia2EventTimerStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_EVENT_TIMER_STEPS)
    return hook == Lufia2EventTimerStepHook &&
        (pc == 0x80cbaeu || pc == 0x80cbbdu || pc == 0x80cbf6u ||
         pc == 0x80cbf9u || pc == 0x80cc09u);
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}
#endif
