#include "field_paired_timing.h"

#include "lufia2/field.h"

#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "field_frame_window.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)

extern int g_interp_apu_driving;

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REQUEST_CLOCK)
enum { FIELD_REQUEST_MAX_BODY_OPCODES = 13u, FIELD_REQUEST_CLOCK_RESERVE = 512u };

_Static_assert(FIELD_REQUEST_MAX_BODY_OPCODES + 2u <= LUFIA2_FIELD_REQUEST_OPCODE_BUDGET,
    "review request and original caller budget");

static unsigned PlanFieldMenuRequestClocks(const uint8_t *ram, FixedSpanOpcode *plan) {
    unsigned count = 0u;
#define MENU_OPCODE(pc, fetched, cycles, data) \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    const bool queued = (ram[0x05b5u] & 0x40u) != 0u;
    MENU_OPCODE(0x83a0u, 2u, 2u, 0u);
    MENU_OPCODE(0x83a2u, 3u, 6u, 2u);
    MENU_OPCODE(0x83a5u, 2u, queued ? 3u : 2u, 0u);
    if (queued)
        return count;
    const bool window = (ram[0x09a7u] & 2u) != 0u;
    MENU_OPCODE(0x83a7u, 3u, 4u, 1u);
    MENU_OPCODE(0x83aau, 2u, 2u, 0u);
    MENU_OPCODE(0x83acu, 2u, window ? 2u : 3u, 0u);
    if (window) {
        const unsigned held = (ram[0x46u] | (unsigned)ram[0x47u] << 8) & 0x9080u;
        MENU_OPCODE(0x83aeu, 2u, 3u, 0u);
        MENU_OPCODE(0x83b0u, 3u, 3u, 0u);
        MENU_OPCODE(0x83b3u, 2u, 4u, 2u);
        MENU_OPCODE(0x83b5u, 2u, held ? 2u : 3u, 0u);
        if (held) {
            const bool pressed = ((ram[0x4au] | (unsigned)ram[0x4bu] << 8) & held) != 0u;
            MENU_OPCODE(0x83b7u, 2u, 7u, 4u);
            MENU_OPCODE(0x83b9u, 2u, pressed ? 2u : 3u, 0u);
            MENU_OPCODE(pressed ? 0x83bbu : 0x83ddu, 2u, 3u, 0u);
            return count;
        }
    }
    MENU_OPCODE(0x83ddu, 2u, 3u, 0u);
#undef MENU_OPCODE
    return count;
}

static unsigned PlanFieldStatusRequestClocks(const uint8_t *ram, FixedSpanOpcode *plan) {
    unsigned count = 0u;
#define STATUS_OPCODE(pc, fetched, cycles, data) \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    const bool busy = (ram[0x09a8u] & 8u) != 0u;
    STATUS_OPCODE(0x8103u, 3u, 4u, 1u);
    STATUS_OPCODE(0x8106u, 2u, 2u, 0u);
    STATUS_OPCODE(0x8108u, 2u, busy ? 3u : 2u, 0u);
    if (!busy) {
        static const uint8_t masks[] = {2u, 4u, 1u};
        static const uint16_t tests[] = {0x810fu, 0x8119u, 0x8123u};
        static const uint16_t branches[] = {0x8111u, 0x811bu, 0x8125u};
        STATUS_OPCODE(0x810au, 2u, 3u, 0u);
        STATUS_OPCODE(0x810cu, 3u, 4u, 1u);
        for (unsigned request = 0u; request < 3u; ++request) {
            const bool active = (ram[0x05b7u] & masks[request]) != 0u;
            STATUS_OPCODE(tests[request], 2u, 2u, 0u);
            STATUS_OPCODE(branches[request], 2u, active ? 2u : 3u, 0u);
            if (active)
                return count;
        }
    }
    STATUS_OPCODE(0x812bu, 2u, 3u, 0u);
#undef STATUS_OPCODE
    return count;
}

static bool FieldRequestClockSupported(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x8383a0u && entry != 0x838103u)
        return false;
    const uint32_t caller_return = entry == 0x8383a0u ? 0x83807au : 0x838092u;
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        cpu->host_return_valid != 2u || cpu->S < 0x1f20u || cpu->S > 0x1ffdu ||
        g_interp_apu_driving || !Lufia2DecompFramePairedCallReady(cpu, entry) ||
        Lufia2DecompFramePairedReturnPc(cpu, entry) != caller_return ||
        !FieldFrameClockReady(cpu, entry, 0x1ffdu, FIELD_REQUEST_CLOCK_RESERVE) ||
        g_snes->cart->romSize <= 0x18681u)
        return false;
    const uint32_t end = entry == 0x8383a0u ? 0x8383e0u : 0x83812eu;
    if (!Lufia2DecompFrameRangeQuiet(entry, end))
        return false;
    return FieldFrameRefreshReady(cpu, FIELD_REQUEST_CLOCK_RESERVE);
}

RecompReturn Lufia2TimedFieldRequest(CpuState *cpu, uint32_t entry) {
    if (!FieldRequestClockSupported(cpu, entry)) {
        const uint32_t actual_entry = (uint32_t)cpu->PB << 16 | (entry & 0xffffu);
        return interp_tier_dispatch_tail(cpu, actual_entry, actual_entry,
            cpu->S, cpu->host_return_valid);
    }
    const uint64_t start = cpu->master_cycles;
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid,
        Lufia2DecompFramePairedReturnPc(cpu, entry)};
    FixedSpanOpcode plan[FIELD_REQUEST_MAX_BODY_OPCODES];
    const bool menu = entry == 0x8383a0u;
    const unsigned count = menu ? PlanFieldMenuRequestClocks(cpu->ram, plan)
        : PlanFieldStatusRequestClocks(cpu->ram, plan);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x830000u, .timing = plan, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = menu ? Lufia2FieldMenuRequest(&memory, &state)
        : Lufia2FieldStatusRequests(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= FIELD_REQUEST_CLOCK_RESERVE);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY) {
        assert((menu && result.pc == 0x8383bdu) ||
            (!menu && (result.pc == 0x838113u || result.pc == 0x83811du || result.pc == 0x838127u)));
        Lufia2DecompFramePairedAccountSpan(cpu, entry, count, clock.progress_mask);
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    }
    assert(result.flow == LUFIA2_EXECUTION_RETURNED &&
        result.pc == (menu ? 0x8383dfu : 0x83812du));
    bool return_progress = false;
    const RecompReturn returned = Lufia2BridgeReturnTimedMenuCallWithProgress(
        cpu, &frame, result.pc, &return_progress);
    Lufia2DecompFramePairedAccountSpan(cpu, entry, count + 1u,
        clock.progress_mask | (unsigned)return_progress << count);
    assert(cpu->master_cycles - start <= FIELD_REQUEST_CLOCK_RESERVE);
    return returned;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_TRIGGER_CLOCK)
enum { FIELD_TRIGGER_CLOCK_RESERVE = 512u };

static unsigned PlanFieldTriggerClocks(const uint8_t *ram, unsigned stage,
    FixedSpanOpcode *plan) {
    unsigned count = 0u;
#define TRIGGER_OPCODE(pc, fetched, cycles, data) \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (!stage) {
        TRIGGER_OPCODE(0x81c6u, 1u, 3u, 1u);
        TRIGGER_OPCODE(0x81c7u, 2u, 3u, 0u);
        TRIGGER_OPCODE(0x81c9u, 2u, 3u, 0u);
        TRIGGER_OPCODE(0x81cbu, 4u, 8u, 3u);
        return count;
    }
    if (stage == 1u) {
        const bool contact = (ram[0x09a7u] & 1u) != 0u;
        TRIGGER_OPCODE(0x81cfu, 3u, 4u, 1u);
        TRIGGER_OPCODE(0x81d2u, 2u, 2u, 0u);
        TRIGGER_OPCODE(0x81d4u, 2u, contact ? 2u : 3u, 0u);
        if (contact) {
            TRIGGER_OPCODE(0x81d6u, 2u, 3u, 0u);
            TRIGGER_OPCODE(0x81d8u, 3u, 6u, 2u);
            return count;
        }
    } else {
        assert(stage == 2u);
        TRIGGER_OPCODE(0x81dbu, 2u, 3u, 0u);
        TRIGGER_OPCODE(0x81ddu, 2u, 3u, 0u);
    }
    const bool pending = (ram[0x0622u] & 0x40u) != 0u;
    TRIGGER_OPCODE(0x81fau, 3u, 4u, 1u);
    TRIGGER_OPCODE(0x81fdu, 2u, 2u, 0u);
    TRIGGER_OPCODE(0x81ffu, 2u, pending ? 2u : 3u, 0u);
    if (pending) {
        TRIGGER_OPCODE(0x8201u, 2u, 2u, 0u);
        TRIGGER_OPCODE(0x8203u, 2u, 3u, 0u);
    }
    const bool regions = (ram[0x05b5u] & 0x10u) != 0u;
    TRIGGER_OPCODE(0x823bu, 3u, 4u, 1u);
    TRIGGER_OPCODE(0x823eu, 2u, 2u, 0u);
    TRIGGER_OPCODE(0x8240u, 2u, regions ? 2u : 3u, 0u);
    if (regions) {
        TRIGGER_OPCODE(0x8242u, 3u, 4u, 1u);
        TRIGGER_OPCODE(0x8245u, 2u, 2u, 0u);
        TRIGGER_OPCODE(0x8247u, 2u, 3u, 0u);
    }
    TRIGGER_OPCODE(0x829eu, 1u, 4u, 1u);
#undef TRIGGER_OPCODE
    return count;
}

typedef struct FieldTriggerClock {
    FixedSpanClock span;
    ActorPushedCall call;
    FixedSpanOpcode plan[LUFIA2_FIELD_TRIGGER_OWN_OPCODES];
    unsigned own_opcodes;
} FieldTriggerClock;

#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_PHASES) || defined(LUFIA2_HAVE_NATIVE_FIELD_TRIGGER_FRONTS)
static bool FieldTriggerWholeHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_PHASES)
    if (Lufia2DecompFieldRegionHookOwned(pc, hook))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_TRIGGER_FRONTS)
    if (Lufia2DecompFieldTriggerFrontHookOwned(pc, hook))
        return true;
#endif
    return false;
}
#endif

static bool FieldTriggerRangeQuiet(void) {
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_PHASES) || defined(LUFIA2_HAVE_NATIVE_FIELD_TRIGGER_FRONTS)
    return Lufia2DecompFrameRangeAllows(0x8381c6u, 0x8382a0u, FieldTriggerWholeHookOwned);
#else
    return Lufia2DecompFrameRangeQuiet(0x8381c6u, 0x8382a0u);
#endif
}

static bool FieldTriggerClockSupported(const CpuState *cpu, uint16_t stack,
    uint8_t return_frame) {
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        cpu->host_return_valid != return_frame || cpu->S != stack ||
        stack < 0x1f20u || stack > 0x1ffdu || !(cpu->ram[0x0622u] & 0x80u) ||
        g_interp_apu_driving || !Lufia2DecompFramePairedCallReady(cpu, 0x8381c6u) ||
        Lufia2DecompFramePairedReturnPc(cpu, 0x8381c6u) != 0x83808fu ||
        !FieldFrameClockReady(cpu, 0x8381c6u, 0x1ffdu, FIELD_TRIGGER_CLOCK_RESERVE) ||
        g_snes->cart->romSize <= 0x1829fu ||
        !FieldTriggerRangeQuiet())
        return false;
    return FieldFrameRefreshReady(cpu, FIELD_TRIGGER_CLOCK_RESERVE);
}

static void BeginFieldTriggerStage(FieldTriggerClock *clock, unsigned stage) {
    const unsigned count = PlanFieldTriggerClocks(clock->call.cpu->ram, stage, clock->plan);
    clock->span = (FixedSpanClock){.cpu = clock->call.cpu, .bank = 0x830000u,
        .timing = clock->plan, .count = count};
    clock->own_opcodes += count;
    assert(clock->own_opcodes + 1u <= LUFIA2_FIELD_TRIGGER_OWN_OPCODES);
}

static uint8_t FieldTriggerChildClock(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    FieldTriggerClock *clock = context;
    const bool timer = target == 0x80cbaeu && site == 0x8381cbu && frame_size == 3u;
    const bool idle = target == 0x8380cdu && site == 0x8381d8u && frame_size == 2u;
    assert(timer || idle);
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    Lufia2DecompFramePairedAccountSpan(clock->call.cpu, 0x8381c6u,
        clock->span.count, clock->span.progress_mask);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = site + frame_size + 1u;
    const uint16_t stack = (uint16_t)(clock->call.frame.entry_s - 1u);
    if (!FieldTriggerClockSupported(clock->call.cpu, stack, frame_size)) {
        clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
            clock->call.cpu, landing, landing,
            clock->call.frame.entry_s, clock->call.frame.hrv) + 1);
        return 0u;
    }
    BeginFieldTriggerStage(clock, timer ? 1u : 2u);
    return 1u;
}

RecompReturn Lufia2TimedFieldTrigger(CpuState *cpu) {
    if (!FieldTriggerClockSupported(cpu, cpu->S, 2u)) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0x81c6u;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    for (unsigned slot = 0u; slot < 8u; ++slot)
        if (cpu->ram[0x1d18cu + slot] == 0x81u) {
            const uint32_t entry = (uint32_t)cpu->PB << 16 | 0x81c6u;
            return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
        }
    FieldTriggerClock clock = {0};
    clock.call.cpu = cpu;
    clock.call.frame = (ActorBridgeFrame){cpu->S, cpu->host_return_valid,
        Lufia2DecompFramePairedReturnPc(cpu, 0x8381c6u)};
    clock.call.unwound = RECOMP_RETURN_NORMAL;
    BeginFieldTriggerStage(&clock, 0u);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldTriggerUpdateWithServices(
        &memory, &state, FieldTriggerChildClock, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x83829fu);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    bool return_progress = false;
    const RecompReturn returned = Lufia2BridgeReturnTimedMenuCallWithProgress(
        cpu, &clock.call.frame, result.pc, &return_progress);
    Lufia2DecompFramePairedAccountSpan(cpu, 0x8381c6u,
        clock.span.count + 1u,
        clock.span.progress_mask | (unsigned)return_progress << clock.span.count);
    return returned;
}
#endif
#endif
