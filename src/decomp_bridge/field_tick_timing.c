#include "field_paired_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_FIELD_TICK_CLOCK)
#include "text_hooks.h"
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"
#include "lufia2/field.h"

extern int g_interp_apu_driving;

enum {
    FIELD_TICK_CLOCK_RESERVE = 256u,
    FIELD_TICK_EFFECT_FLAGS = 0x1261u,
    FIELD_TICK_PALETTE_FLAGS = 0x1262u,
    FIELD_TICK_WINDOW_TIMER = 0x1d0c1u,
    FIELD_TICK_TEXT_STATE = 0x099bu,
    FIELD_TICK_PROMPT_TIMER = 0x1265u,
    FIELD_TICK_PROMPT_ELAPSED = 0x1266u,
    FIELD_TICK_PROMPT_CLOCK_RESERVE = 320u,
    FIELD_TICK_PROMPT_BUTTONS_HELD = 0x46u,
    FIELD_TICK_PROMPT_BUTTONS_PRESSED = 0x4au,
    FIELD_TICK_PROMPT_BUTTON_MASK = 0xa0u,
    FIELD_TICK_BUTTON_CLOCK_RESERVE = 448u,
    FIELD_TICK_PRINT_DELAY = 0x1d0ffu,
    FIELD_TICK_PRINT_DELAY_CLOCK_RESERVE = 368u
};

static const FixedSpanOpcode field_tick_effect_call[] = {
    {0x9c72u, 4u, 8u, 3u}
};

static const FixedSpanOpcode field_tick_timer_call[] = {
    {0x9c76u, 3u, 6u, 2u}
};

static const FixedSpanOpcode field_tick_idle_text[] = {
    {0x9c79u, 3u, 4u, 1u}, {0x9c7cu, 2u, 2u, 0u},
    {0x9c7eu, 2u, 3u, 0u}, {0x9cb2u, 3u, 4u, 1u},
    {0x9cb5u, 2u, 2u, 0u}
};

static const FixedSpanOpcode field_tick_prompt_timer[] = {
    {0x9c79u, 3u, 4u, 1u}, {0x9c7cu, 2u, 2u, 0u},
    {0x9c7eu, 2u, 2u, 0u}, {0x9c80u, 3u, 4u, 1u},
    {0x9c83u, 2u, 2u, 0u}, {0x9c85u, 3u, 6u, 2u},
    {0x9c88u, 3u, 4u, 1u}, {0x9c8bu, 2u, 3u, 0u}
};

static const FixedSpanOpcode field_tick_prompt_released[] = {
    {0x9c79u, 3u, 4u, 1u}, {0x9c7cu, 2u, 2u, 0u},
    {0x9c7eu, 2u, 2u, 0u}, {0x9c80u, 3u, 4u, 1u},
    {0x9c83u, 2u, 3u, 0u}, {0x9c8fu, 2u, 2u, 0u},
    {0x9c91u, 3u, 6u, 2u}, {0xc81eu, 2u, 3u, 1u},
    {0xc820u, 2u, 3u, 0u}, {0xc824u, 1u, 6u, 2u},
    {0x9c94u, 2u, 3u, 0u}
};

static const FixedSpanOpcode field_tick_prompt_held[] = {
    {0x9c79u, 3u, 4u, 1u}, {0x9c7cu, 2u, 2u, 0u},
    {0x9c7eu, 2u, 2u, 0u}, {0x9c80u, 3u, 4u, 1u},
    {0x9c83u, 2u, 3u, 0u}, {0x9c8fu, 2u, 2u, 0u},
    {0x9c91u, 3u, 6u, 2u}, {0xc81eu, 2u, 3u, 1u},
    {0xc820u, 2u, 2u, 0u}, {0xc822u, 2u, 5u, 2u},
    {0xc824u, 1u, 6u, 2u}, {0x9c94u, 2u, 3u, 0u}
};

static const FixedSpanOpcode field_tick_print_delay[] = {
    {0x9c79u, 3u, 4u, 1u}, {0x9c7cu, 2u, 2u, 0u},
    {0x9c7eu, 2u, 3u, 0u}, {0x9cb2u, 3u, 4u, 1u},
    {0x9cb5u, 2u, 3u, 0u}, {0x9cb8u, 4u, 5u, 1u},
    {0x9cbcu, 2u, 2u, 0u}, {0x9cbeu, 2u, 2u, 0u},
    {0x9cc0u, 2u, 2u, 0u}, {0x9cc2u, 1u, 2u, 0u},
    {0x9cc3u, 4u, 5u, 1u}
};

_Static_assert(sizeof field_tick_effect_call / sizeof *field_tick_effect_call +
    sizeof field_tick_timer_call / sizeof *field_tick_timer_call +
    sizeof field_tick_prompt_held / sizeof *field_tick_prompt_held + 1u ==
    LUFIA2_FIELD_TICK_OPCODES, "review field caller opcode budget");


typedef struct FieldTickClock {
    FixedSpanClock span;
    ActorPushedCall call;
    uint32_t return_pc;
    uint8_t data_bank;
    uint8_t index_width;
} FieldTickClock;

static bool FieldTickTextHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x809cb8u && Lufia2TextStepHookOwned(pc, hook);
}

static bool FieldTickClockSupported(const CpuState *cpu, unsigned reserve, uint32_t end) {
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x80u || !Lufia2BridgeSystemBank(cpu->DB) ||
        cpu->m_flag != 1u || cpu->x_flag > 1u ||
        cpu->S < 0x1f20u || cpu->S > 0x1ffcu || g_interp_apu_driving ||
        !Lufia2DecompFramePairedCallReady(cpu, 0x809c72u) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x809c72u, 0x1ffcu,
            false, LUFIA2_SCANLINE_CLOCKS - 1u, reserve) ||
        !g_snes->apu || (!g_snes->hdmaBeamOff && Lufia2BridgeHdmaMayTransfer()) ||
        g_snes->dma->hdmaPendingInit ||
        g_snes->vPos >= 262u || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < (end & 0xffffu) - 0x8000u ||
        !Lufia2DecompFrameRangeAllows(0x809c72u, end, FieldTickTextHookOwned))
        return false;
    return Lufia2ClocksUntilBlankEdge() >= reserve && Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareFieldTickClock(FieldTickClock *clock, uint32_t landing) {
    CpuState *cpu = clock->call.cpu;
    if (!cpu->ram || cpu->S != clock->call.frame.entry_s ||
        cpu->DB != clock->data_bank || cpu->x_flag != clock->index_width)
        return false;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x800000u;
    unsigned reserve = FIELD_TICK_CLOCK_RESERVE;
    bool checks_button = false;
    clock->return_pc = 0x809cb7u;
    if (landing == 0x809c72u) {
        /* Only JSL $83:8073 with inactive child services is certified here. */
        if (cpu->host_return_valid != 3u ||
            Lufia2DecompFramePairedReturnPc(cpu, 0x809c72u) != 0x838077u ||
            (cpu->ram[FIELD_TICK_EFFECT_FLAGS] & 0xb7u) ||
            (cpu->ram[FIELD_TICK_PALETTE_FLAGS] & 1u) || cpu->ram[FIELD_TICK_WINDOW_TIMER] == 1u)
            return false;
        clock->span.timing = field_tick_effect_call;
        clock->span.count = sizeof field_tick_effect_call / sizeof *field_tick_effect_call;
    } else if (landing == 0x809c76u) {
        if (cpu->host_return_valid != 3u || cpu->ram[FIELD_TICK_WINDOW_TIMER] == 1u)
            return false;
        clock->span.timing = field_tick_timer_call;
        clock->span.count = sizeof field_tick_timer_call / sizeof *field_tick_timer_call;
    } else if (landing == 0x809c79u) {
        if (cpu->host_return_valid != 2u)
            return false;
        const uint8_t text_state = cpu->ram[FIELD_TICK_TEXT_STATE];
        if (!(text_state & 0x8au)) {
            clock->span.timing = field_tick_idle_text;
            clock->span.count = sizeof field_tick_idle_text / sizeof *field_tick_idle_text;
        } else if (text_state & 0x0au) {
            const uint8_t timer = cpu->ram[FIELD_TICK_PROMPT_TIMER];
            const uint8_t next_elapsed = (uint8_t)(cpu->ram[FIELD_TICK_PROMPT_ELAPSED] + 1u);
            if (timer) {
                if (timer < next_elapsed)
                    return false;
                clock->span.timing = field_tick_prompt_timer;
                clock->span.count = sizeof field_tick_prompt_timer / sizeof *field_tick_prompt_timer;
                reserve = FIELD_TICK_PROMPT_CLOCK_RESERVE;
            } else {
                const uint8_t held = cpu->ram[FIELD_TICK_PROMPT_BUTTONS_HELD] &
                    FIELD_TICK_PROMPT_BUTTON_MASK;
                if (held & cpu->ram[FIELD_TICK_PROMPT_BUTTONS_PRESSED])
                    return false;
                clock->span.timing = held ? field_tick_prompt_held : field_tick_prompt_released;
                clock->span.count = held
                    ? sizeof field_tick_prompt_held / sizeof *field_tick_prompt_held
                    : sizeof field_tick_prompt_released / sizeof *field_tick_prompt_released;
                reserve = FIELD_TICK_BUTTON_CLOCK_RESERVE;
                checks_button = true;
            }
        } else {
            const uint8_t print_delay = cpu->ram[FIELD_TICK_PRINT_DELAY];
            if (!print_delay || print_delay >= 3u)
                return false;
            clock->span.timing = field_tick_print_delay;
            clock->span.count = sizeof field_tick_print_delay / sizeof *field_tick_print_delay;
            clock->return_pc = 0x809cc7u;
            reserve = FIELD_TICK_PRINT_DELAY_CLOCK_RESERVE;
        }
    } else {
        return false;
    }
    return FieldTickClockSupported(cpu, reserve, clock->return_pc + 1u) &&
        (!checks_button || (g_snes->cart->romSize >= 0x4825u &&
            Lufia2DecompFrameRangeQuiet(0x80c81eu, 0x80c825u)));
}

static uint8_t FieldTickChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    FieldTickClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    assert((site == 0x809c72u && target == 0x848000u && frame_size == 3u) ||
        (site == 0x809c76u && target == 0x80c21au && frame_size == 2u));
    Lufia2DecompFramePairedAccountSpan(clock->call.cpu, 0x809c72u,
        clock->span.count, clock->span.progress_mask);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareFieldTickClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s,
        clock->call.frame.hrv) + 1);
    return 0u;
}

RecompReturn Lufia2TimedFieldTick(CpuState *cpu) {
    FieldTickClock clock = {0};
    clock.call = (ActorPushedCall){cpu,
        {cpu->S, cpu->host_return_valid, UINT32_MAX}, RECOMP_RETURN_NORMAL};
    clock.data_bank = cpu->DB;
    clock.index_width = cpu->x_flag;
    if (!PrepareFieldTickClock(&clock, 0x809c72u)) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0x9c72u;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    clock.call.frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, 0x809c72u);
    const Lufia2Memory memory = {
        FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldEventTickWithServices(
        &memory, &state, FieldTickChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == clock.return_pc);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    bool return_progress = false;
    const RecompReturn returned = Lufia2BridgeReturnTimedLongCallWithProgress(
        cpu, &clock.call.frame, result.pc, &return_progress);
    Lufia2DecompFramePairedAccountSpan(cpu, 0x809c72u,
        clock.span.count + 1u,
        clock.span.progress_mask | (unsigned)return_progress << clock.span.count);
    return returned;
}
#endif
