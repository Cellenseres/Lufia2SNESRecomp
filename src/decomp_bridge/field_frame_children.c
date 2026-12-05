#include "field_paired_timing.h"

#include "lufia2/field.h"

#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "field_frame_window.h"
#include "paired_span_clock.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)

extern int g_interp_apu_driving;

#if defined(LUFIA2_HAVE_NATIVE_FIELD_CHILD_CLOCK)
typedef Lufia2ExecutionResult (*FieldChildRoutine)(const Lufia2Memory *,
    Lufia2CpuState *, Lufia2PushedChildCall, void *);

enum { FIELD_CHILD_CLOCK_RESERVE = 512u };

static const FixedSpanOpcode field_effect_idle_timing[] = {
    {0x8000u, 3u, 4u, 1u}, {0x8003u, 2u, 2u, 0u},
    {0x8005u, 2u, 3u, 0u}, {0x800du, 2u, 2u, 0u},
    {0x800fu, 2u, 3u, 0u}, {0x8017u, 2u, 2u, 0u},
    {0x8019u, 2u, 3u, 0u}, {0x8021u, 2u, 2u, 0u},
    {0x8023u, 2u, 3u, 0u}, {0x8048u, 2u, 2u, 0u},
    {0x804au, 2u, 3u, 0u}, {0x809bu, 3u, 4u, 1u},
    {0x809eu, 2u, 2u, 0u}, {0x80a0u, 2u, 3u, 0u}
};

static const FixedSpanOpcode field_timer_idle_timing[] = {
    {0xc21au, 4u, 5u, 1u}, {0xc21eu, 2u, 2u, 0u},
    {0xc220u, 2u, 3u, 0u}
};

static const FixedSpanOpcode field_timer_countdown_timing[] = {
    {0xc21au, 4u, 5u, 1u}, {0xc21eu, 2u, 2u, 0u},
    {0xc220u, 2u, 2u, 0u}, {0xc222u, 1u, 2u, 0u},
    {0xc223u, 4u, 5u, 1u}, {0xc227u, 2u, 3u, 0u}
};

_Static_assert(sizeof field_effect_idle_timing / sizeof *field_effect_idle_timing +
    1u == LUFIA2_FIELD_EFFECT_OPCODES, "review field effect opcode budget");
_Static_assert(sizeof field_timer_countdown_timing / sizeof *field_timer_countdown_timing +
    1u == LUFIA2_FIELD_TIMER_MAX_OPCODES, "review field timer opcode budget");

static bool FieldChildClockSupported(const CpuState *cpu, uint32_t entry,
    uint32_t return_source, uint32_t caller_return, uint8_t frame_size) {
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != entry >> 16 || !Lufia2BridgeSystemBank(cpu->DB) ||
        cpu->m_flag != 1u || cpu->x_flag > 1u || cpu->host_return_valid != frame_size ||
        cpu->S < 0x1f20u || cpu->S > (uint16_t)(0x1fffu - frame_size) ||
        g_interp_apu_driving || !Lufia2DecompFramePairedCallReady(cpu, entry) ||
        Lufia2DecompFramePairedReturnPc(cpu, entry) != caller_return ||
        !FieldFrameClockReady(cpu, entry, 0x1fffu - frame_size, FIELD_CHILD_CLOCK_RESERVE) ||
        !Lufia2DecompFrameRangeQuiet(entry, return_source + 1u))
        return false;
    const uint32_t last = ((entry >> 16) & 0x7fu) * 0x8000u +
        (return_source & 0x7fffu);
    if (last >= g_snes->cart->romSize)
        return false;
    return FieldFrameRefreshReady(cpu, FIELD_CHILD_CLOCK_RESERVE);
}

static RecompReturn RunTimedFieldChild(CpuState *cpu, uint32_t entry,
    uint32_t return_source, uint8_t frame_size, const FixedSpanOpcode *timing,
    unsigned count, FieldChildRoutine run) {
    const uint64_t start = cpu->master_cycles;
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid,
        Lufia2DecompFramePairedReturnPc(cpu, entry)};
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = entry & 0xff0000u;
    clock.timing = timing;
    clock.count = count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    ActorPushedCall call = {cpu, frame, RECOMP_RETURN_NORMAL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, Lufia2BridgePushedChild, &call);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)call.unwound - 1);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == return_source);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    bool return_progress = false;
    const RecompReturn returned = frame_size == 3u
        ? Lufia2BridgeReturnTimedLongCallWithProgress(cpu, &frame, return_source, &return_progress)
        : Lufia2BridgeReturnTimedMenuCallWithProgress(cpu, &frame, return_source, &return_progress);
    Lufia2DecompFramePairedAccountSpan(cpu, entry, count + 1u,
        clock.progress_mask | (unsigned)return_progress << count);
    assert(cpu->master_cycles - start <= FIELD_CHILD_CLOCK_RESERVE);
    return returned;
}

RecompReturn Lufia2TimedFieldEffects(CpuState *cpu) {
    if (!FieldChildClockSupported(cpu, 0x848000u, 0x8480bfu, 0x809c76u, 3u) ||
        (cpu->ram[0x1261u] & 0xb7u) || (cpu->ram[0x1262u] & 1u)) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0x8000u;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    return RunTimedFieldChild(cpu, 0x848000u, 0x8480bfu, 3u,
        field_effect_idle_timing, sizeof field_effect_idle_timing / sizeof *field_effect_idle_timing,
        Lufia2FieldUpdateScreenEffects);
}

RecompReturn Lufia2TimedFieldTimer(CpuState *cpu) {
    if (!FieldChildClockSupported(cpu, 0x80c21au, 0x80c23cu, 0x809c79u, 2u) ||
        cpu->ram[0x1d0c1u] == 1u) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0xc21au;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    const bool idle = cpu->ram[0x1d0c1u] == 0xffu;
    return RunTimedFieldChild(cpu, 0x80c21au, 0x80c23cu, 2u,
        idle ? field_timer_idle_timing : field_timer_countdown_timing,
        idle ? sizeof field_timer_idle_timing / sizeof *field_timer_idle_timing :
            sizeof field_timer_countdown_timing / sizeof *field_timer_countdown_timing,
        Lufia2FieldTextWindowTimer);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FIELD_IDLE_CLOCK)
enum { FIELD_IDLE_CLOCK_RESERVE = 2048u, FIELD_IDLE_BODY_MAX_OPCODES = 58u };

_Static_assert(FIELD_IDLE_BODY_MAX_OPCODES + 2u <= LUFIA2_FIELD_IDLE_OPCODE_BUDGET,
    "review field idle and original caller budget");

static unsigned PlanFieldIdleClocks(const uint8_t *ram, FixedSpanOpcode *plan) {
    static const uint16_t addresses[] = {0x09a8u, 0x0622u, 0x05b7u, 0x05b5u, 0x17aau, 0x099bu};
    static const uint8_t masks[] = {8u, 0x88u, 7u, 0xa2u, 0xffu, 0x80u};
    static const uint16_t loads[] = {0x80cdu, 0x80d4u, 0x80dbu, 0x80e2u, 0x80e9u, 0x80eeu};
    static const uint16_t tests[] = {0x80d0u, 0x80d7u, 0x80deu, 0x80e5u, 0u, 0x80f1u};
    static const uint16_t branches[] = {0x80d2u, 0x80d9u, 0x80e0u, 0x80e7u, 0x80ecu, 0x80f3u};
    unsigned count = 0u;
#define IDLE_OPCODE(pc, fetched, cycles, data) \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    for (unsigned gate = 0u; gate < 6u; ++gate) {
        const bool busy = (ram[addresses[gate]] & masks[gate]) != 0u;
        IDLE_OPCODE(loads[gate], 3u, 4u, 1u);
        if (tests[gate])
            IDLE_OPCODE(tests[gate], 2u, 2u, 0u);
        IDLE_OPCODE(branches[gate], 2u, busy ? 3u : 2u, 0u);
        if (busy)
            return count;
    }
    IDLE_OPCODE(0x80f5u, 2u, 2u, 0u);
    for (unsigned slot = 0u; slot < 8u; ++slot) {
        const bool busy = (ram[0x1d057u + slot] & 0x80u) != 0u;
        IDLE_OPCODE(0x80f7u, 4u, 5u, 1u);
        IDLE_OPCODE(0x80fbu, 2u, busy ? 3u : 2u, 0u);
        if (busy)
            return count;
        IDLE_OPCODE(0x80fdu, 1u, 2u, 0u);
        IDLE_OPCODE(0x80feu, 2u, 2u, 0u);
        IDLE_OPCODE(0x8100u, 2u, slot == 7u ? 2u : 3u, 0u);
    }
#undef IDLE_OPCODE
    assert(count <= FIELD_IDLE_BODY_MAX_OPCODES);
    return count;
}

static bool FieldIdleClockSupported(const CpuState *cpu) {
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x83u || !Lufia2BridgeSystemBank(cpu->DB) ||
        cpu->m_flag != 1u || cpu->x_flag != 1u || cpu->host_return_valid != 2u ||
        cpu->S < 0x1f20u || cpu->S > 0x1ffdu || g_interp_apu_driving ||
        !Lufia2DecompFramePairedCallReady(cpu, 0x8380cdu) ||
        Lufia2DecompFramePairedReturnPc(cpu, 0x8380cdu) == UINT32_MAX ||
        !FieldFrameClockReady(cpu, 0x8380cdu, 0x1ffdu, FIELD_IDLE_CLOCK_RESERVE) ||
        g_snes->cart->romSize <= 0x18102u ||
        !Lufia2DecompFrameRangeQuiet(0x8380cdu, 0x838103u))
        return false;
    return FieldFrameRefreshReady(cpu, FIELD_IDLE_CLOCK_RESERVE);
}

RecompReturn Lufia2TimedFieldIdle(CpuState *cpu) {
    if (!FieldIdleClockSupported(cpu)) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0x80cdu;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    const uint64_t start = cpu->master_cycles;
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid,
        Lufia2DecompFramePairedReturnPc(cpu, 0x8380cdu)};
    FixedSpanOpcode plan[FIELD_IDLE_BODY_MAX_OPCODES];
    const unsigned count = PlanFieldIdleClocks(cpu->ram, plan);
    PairedSpanClock clock = BeginPairedSpanClock(cpu, 0x8380cdu, plan, count);
    const Lufia2Memory memory = {PairedSpanRead, PairedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldIdleTest(&memory, &state);
    PreparePairedSpan(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x838102u);
    assert(clock.offset == count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    bool return_progress = false;
    const RecompReturn returned = Lufia2BridgeReturnTimedMenuCallWithProgress(cpu, &frame, result.pc, &return_progress);
    Lufia2DecompFramePairedAccountSpan(cpu, 0x8380cdu, 1u, return_progress);
    assert(cpu->master_cycles - start <= FIELD_IDLE_CLOCK_RESERVE);
    return returned;
}
#endif
#endif
