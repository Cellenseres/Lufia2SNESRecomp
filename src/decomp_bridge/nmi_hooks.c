#include "nmi_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) || defined(LUFIA2_HAVE_NATIVE_NMI_CONTINUATIONS)
#include <string.h>
#include "bridge_call_frame.h"
#include "common_cpu_infra.h"
#include "host_events.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/decomp.h"
#include "lufia2_play_time.h"
#include "native_opcode_window.h"
#include "nmi_hdma_window.h"
#include "nmi_owner.h"
#include "nmi_resume.h"
#include "nmi_timing.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
#include "lufia2/nmi_finish.h"
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTINUATIONS)
static uint8_t ActorBridgeNmiRead(void *context, uint32_t address) {
    return Lufia2DecompNmiReadByte((CpuState *)context, address);
}

static void ActorBridgeNmiWrite(void *context, uint32_t address, uint8_t value) {
    Lufia2DecompNmiWriteByte((CpuState *)context, address, value);
}

static bool ActorBridgeNmiResumeSupported(const CpuState *cpu, uint32_t pc) {
    if (!g_snes || !g_snes->inNmi || cpu->emulation || !cpu->ram)
        return false;
#if defined(LUFIA2_HAVE_NATIVE_NMI_ENTRY)
    if (pc == 0x00862du || pc == 0x80862du)
        return cpu->PB == pc >> 16 && cpu->m_flag <= 1u && cpu->x_flag <= 1u &&
               cpu->S >= 0x1f08u && cpu->S <= 0x1ffbu;
#endif
    bool byte_mode;
    bool restore = false;
    switch (pc) {
    case 0x808638u:
        byte_mode = false;
        break;
    case 0x80864cu:
    case 0x808653u:
    case 0x80865au:
#if defined(LUFIA2_HAVE_NATIVE_NMI_FINISH)
    case 0x808664u:
#endif
        byte_mode = true;
        break;
#if defined(LUFIA2_HAVE_NATIVE_NMI_FINISH)
    case 0x80869bu:
        byte_mode = true;
        restore = true;
        break;
#endif
    default:
        return false;
    }
    return cpu->PB == 0x80u && cpu->m_flag == (byte_mode && !restore) &&
           cpu->x_flag == byte_mode && !cpu->_flag_D && !cpu->D && cpu->S >= 0x1f00u &&
           cpu->S <= 0x1ff3u && (!byte_mode || cpu->DB == 0x80u);
}

static Lufia2NmiSchedule ActorBridgeNmiSchedule(const CpuState *cpu, uint32_t pc) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_ENTRY)
    if (pc == 0x00862du || pc == 0x80862du)
        return Lufia2NmiEntrySchedule();
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_FINISH)
    if (pc == 0x808664u)
        return Lufia2NmiClockSchedule(cpu->ram);
    if (pc == 0x80869bu)
        return Lufia2NmiRestoreSchedule(cpu->ram);
#endif
    return pc == 0x808638u ? Lufia2NmiPrepareSchedule(cpu->ram)
                           : Lufia2NmiCallbacksSchedule(cpu->ram, pc);
}

static Lufia2ExecutionResult ActorBridgeNmiSlice(const Lufia2Memory *memory,
                                                 Lufia2CpuState *cpu, uint32_t pc) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_ENTRY)
    if (pc == 0x00862du || pc == 0x80862du)
        return Lufia2NmiSaveInterruptFrame(memory, cpu);
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_FINISH)
    if (pc == 0x808664u)
        return Lufia2NmiDisplayAndClock(memory, cpu);
    if (pc == 0x80869bu)
        return Lufia2NmiRestoreInterruptFrame(memory, cpu);
#endif
    return Lufia2MainNmiResume(memory, cpu, pc, NULL, NULL);
}

#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK)
static bool RunNativeNmiRestore(CpuState *cpu);
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK)
static bool RunNativeNmiCallbacks(CpuState *cpu, uint32_t entry);
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
static bool RunNativeNmiDisplay(CpuState *cpu);
#endif

void Lufia2NmiResumeHook(CpuState *cpu, uint32_t pc) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
    if (pc == 0x808664u) {
        (void)RunNativeNmiDisplay(cpu);
        return;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK)
    if (pc == 0x80864cu || pc == 0x808653u || pc == 0x80865au) {
        (void)RunNativeNmiCallbacks(cpu, pc);
        return;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK)
    if (pc == 0x80869bu && !cpu->x_flag) {
        (void)RunNativeNmiRestore(cpu);
        return;
    }
#endif
    if (!ActorBridgeNmiResumeSupported(cpu, pc))
        return;
    const Lufia2NmiSchedule schedule = ActorBridgeNmiSchedule(cpu, pc);
    const unsigned fetch_speed = cpu_region_speed(pc);
    const Lufia2Memory memory = {ActorBridgeNmiRead, ActorBridgeNmiWrite, cpu,
                                 Lufia2BridgeExecutionCheckpoint, cpu};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = ActorBridgeNmiSlice(&memory, &state, pc);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == pc)
        return;
    Lufia2BridgeStoreCpuState(cpu, &state);
    cpu->PB = state.program_bank;
    for (unsigned i = 0; i < schedule.count; ++i) {
        const Lufia2NmiCost cost = schedule.steps[i];
        Lufia2DecompNmiAccountCycles(cpu, Lufia2NmiCpuCycles(cost),
                                     Lufia2NmiMasterClocks(cost, fetch_speed));
    }
    interp_bridge_pre_opcode_redirect(result.pc);
}

#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
bool Lufia2DecompNmiTickReady(const CpuState *cpu) {
    return g_snes && g_snes->inNmi && cpu->ram && !cpu->emulation &&
        cpu->PB == 0x80u && cpu->m_flag <= 1u && cpu->x_flag <= 1u &&
        cpu->master_cycles <= UINT64_MAX - 64u;
}

void Lufia2NmiPrepareFrameRestoreHook(CpuState *cpu, uint32_t pc) {
    if (pc != 0x808699u || !Lufia2DecompNmiTickReady(cpu) ||
        !Lufia2DecompNmiHasInterruptOwner())
        return;
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2NmiPrepareFrameRestore(&state);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc != 0x80869bu)
        return;
    (void)Lufia2DecompNmiReadByte(cpu, 0x808699u);
    (void)Lufia2DecompNmiReadByte(cpu, 0x80869au);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompNmiAccountCycles(cpu, 3u,
                                 2u * cpu_region_speed(0x808699u) + 6u);
    Lufia2DecompFrameReturnComplete(1u, 0u);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK)
static inline bool NmiClockReachesPhaseEdge(const Snes *snes, unsigned budget) {
    if (snes->vPos >= 262u || snes->hPos >= 1364u)
        return false;
    const unsigned next_line = snes->vPos < 225u ? 225u : 262u;
    return budget >= (uint64_t)(next_line - snes->vPos) * 1364u - snes->hPos;
}

static bool NmiClockWindowWithDeferredHdma(const CpuState *cpu, bool byte_index, uint32_t first, uint32_t end,
    unsigned budget, unsigned reserve, bool allow_line_crossing,
    bool (*owned)(uint32_t, InterpPreOpcodeHook), bool defer_hdma_init) {
    if (!g_snes || !g_snes->inNmi || g_snes->inIrq || !g_snes->dma ||
        !cpu->ram || cpu->ram != g_snes->ram || cpu->emulation ||
        cpu->PB != 0x80u || cpu->DB != 0x80u || cpu->D || cpu->_flag_D ||
        cpu->m_flag > 1u || cpu->x_flag != byte_index || cpu->S < 0x1f00u || cpu->S > 0x1ff3u ||
        !Lufia2DecompNmiHasInterruptOwner() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        g_snes->beamMasterLast != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
        !g_snes->cart ||
        !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize < (end & 0xffffu) + 1u - 0x8000u)
        return false;
    if (g_snes->dma->hdmaPendingInit) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
        // Only spans that cannot enable HDMA may defer pending descriptors.
        if (!defer_hdma_init || !g_snes->hdmaBeamOff || snesrecomp_beam_hold_active())
            return false;
#else
        (void)defer_hdma_init;
        return false;
#endif
    }
    const unsigned upload_channel = 6u;
    const bool prepares_inactive_dma = (first == 0x80870cu || first == 0x80873cu) &&
        !g_snes->dma->channel[upload_channel].hdmaActive;
    const bool selects_scroll_dma = first == 0x8087c4u || first == 0x8087cfu ||
        first == 0x8087dau || first == 0x8087e5u;
    const bool resumes_callback_or_display =
        first == 0x80864cu || first == 0x808653u || first == 0x80865au ||
        first == 0x808664u;
    const bool checks_upload_or_joypad = first == 0x808706u || first == 0x808736u || first == 0x808765u;
    const bool handles_tilemap_request =
        first == 0x8087fcu || first == 0x808802u || first == 0x80880du ||
        first == 0x808811u || first == 0x80881cu || first == 0x808820u || first == 0x808829u;
    const bool leaves_hdma_unchanged = prepares_inactive_dma || selects_scroll_dma ||
        resumes_callback_or_display || checks_upload_or_joypad || handles_tilemap_request ||
        first == 0x8086c1u || first == 0x808770u || first == 0x8087b2u ||
        (first == 0x8087f3u && !cpu->ram[0x81u]);
    const bool beam_hdma = !g_snes->hdmaBeamOff &&
        (!leaves_hdma_unchanged || Lufia2BridgeHdmaMayTransfer());
    const bool before_hdma = beam_hdma && g_snes->vPos < 225u &&
        (!leaves_hdma_unchanged || g_snes->hPos < 1024u);
    const bool clocks_hdma = first == 0x808770u || first == 0x8087b2u;
    const unsigned fence = before_hdma && !clocks_hdma ? 1024u : 1364u;
    if ((unsigned)g_snes->hPos + budget >= fence) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
        if (!allow_line_crossing || g_snes->hPos >= 1364u ||
            g_snes->vPos >= 262u || snesrecomp_beam_hold_active())
            return false;
        /* The pad step accounts for one HBlank while leaving HDMA unchanged. */
        if (beam_hdma && (!leaves_hdma_unchanged ||
            (g_snes->vPos < 225u &&
                ((before_hdma && first != 0x808770u) ||
                 budget >= 1364u - g_snes->hPos + 1024u))))
            return false;
        const bool runs_screen_fade = first == 0x8086c1u || first == 0x8086c6u ||
            first == 0x8086dbu || first == 0x8086f2u;
        const bool prepares_listed_dma = first == 0x8087c8u || first == 0x8087d3u ||
            first == 0x8087deu || first == 0x8087e9u;
        const bool supports_phase_crossing = prepares_inactive_dma || prepares_listed_dma ||
            selects_scroll_dma || runs_screen_fade || resumes_callback_or_display ||
            checks_upload_or_joypad || handles_tilemap_request || first == 0x80869bu ||
            first == 0x808770u || first == 0x8087a7u || first == 0x8087b2u || first == 0x8087f3u;
        const bool defers_initialization = defer_hdma_init &&
            (resumes_callback_or_display || first == 0x80869bu);
        if (NmiClockReachesPhaseEdge(g_snes, budget) &&
            (!supports_phase_crossing || !g_snes->hdmaBeamOff ||
             (g_snes->dma->hdmaPendingInit && !defers_initialization) || Lufia2DecompFrameReturnDeadline()))
            return false;
#else
        (void)allow_line_crossing;
        return false;
#endif
    }
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline && (deadline <= cpu->master_cycles ||
        deadline - cpu->master_cycles < budget))
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles) &&
        Lufia2DecompFrameRangeAllows(first, end, owned);
}

static bool NmiClockWindow(const CpuState *cpu, bool byte_index, uint32_t first, uint32_t end,
    unsigned budget, unsigned reserve, bool allow_line_crossing,
    bool (*owned)(uint32_t, InterpPreOpcodeHook)) {
    return NmiClockWindowWithDeferredHdma(cpu, byte_index, first, end, budget, reserve,
        allow_line_crossing, owned, false);
}
#include "lufia2/nmi_finish.h"

enum { NMI_RESTORE_CLOCK_BUDGET = 592u, NMI_RESTORE_NO_RESET_BUDGET = 504u };

typedef struct NmiRestoreClock {
    FixedSpanClock span;
    uint8_t interrupt_high;
    bool interrupt_high_pending;
} NmiRestoreClock;

static bool NmiRestoreHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x80869bu && hook == Lufia2NmiResumeHook;
}

static bool NmiRestoreSupported(const CpuState *cpu, unsigned *budget) {
    if (!g_snes || !cpu->ram || cpu->ram != g_snes->ram || cpu->m_flag ||
        (cpu->ram[0x520u] && cpu->ram[0x46u] == 0x30u && cpu->ram[0x47u] == 0x30u))
        return false;
    *budget = cpu->ram[0x520u]
        ? NMI_RESTORE_CLOCK_BUDGET : NMI_RESTORE_NO_RESET_BUDGET;
    return NmiClockWindowWithDeferredHdma(cpu, false, 0x80869bu, 0x8086bfu, *budget,
        NMI_RESTORE_CLOCK_BUDGET, true, NmiRestoreHookOwned, true);
}

static uint8_t NmiRestoreRead(void *context, uint32_t address) {
    NmiRestoreClock *clock = context;
    if (clock->interrupt_high_pending) {
        assert(address == 0x804211u);
        clock->interrupt_high_pending = false;
        return clock->interrupt_high;
    }
    BeginFixedSpanOpcode(&clock->span);
    if (address != 0x804210u || clock->span.remaining != 2u)
        return FixedSpanRead(&clock->span, address);
    assert(clock->span.remaining == 2u);
    bool progress = false;
    const uint16_t value = Lufia2DecompFrameReturnReadWord(
        clock->span.cpu, address, address + 1u, &progress);
    clock->span.data_master += cpu_region_speed(address) + cpu_region_speed(address + 1u);
    clock->span.progress |= progress;
    clock->span.remaining = 0u;
    clock->interrupt_high = (uint8_t)(value >> 8);
    clock->interrupt_high_pending = true;
    FinishFixedSpanOpcode(&clock->span);
    return (uint8_t)value;
}

static void NmiRestoreWrite(void *context, uint32_t address, uint8_t value) {
    NmiRestoreClock *clock = context;
    FixedSpanWrite(&clock->span, address, value);
}

static bool RunNativeNmiRestore(CpuState *cpu) {
    unsigned budget;
    if (!NmiRestoreSupported(cpu, &budget))
        return false;
    static const FixedSpanOpcode timing[] = {
        {0x869bu, 2u, 7u, 4u}, {0x869du, 2u, 7u, 4u},
        {0x869fu, 4u, 6u, 2u}, {0x86a3u, 3u, 3u, 0u},
        {0x86a6u, 2u, 3u, 0u}, {0x86b5u, 3u, 5u, 2u},
        {0x86b8u, 2u, 3u, 0u}, {0x86bau, 1u, 5u, 2u},
        {0x86bbu, 1u, 5u, 2u}, {0x86bcu, 1u, 5u, 2u},
        {0x86bdu, 1u, 4u, 1u}, {0x86beu, 1u, 4u, 1u}
    };
    static const FixedSpanOpcode reset_enabled[] = {
        {0x869bu, 2u, 7u, 4u}, {0x869du, 2u, 7u, 4u},
        {0x869fu, 4u, 6u, 2u}, {0x86a3u, 3u, 3u, 0u},
        {0x86a6u, 2u, 2u, 0u}, {0x86a8u, 2u, 4u, 2u},
        {0x86aau, 3u, 3u, 0u}, {0x86adu, 2u, 3u, 0u},
        {0x86afu, 2u, 3u, 0u}, {0x86b5u, 3u, 4u, 1u},
        {0x86b8u, 2u, 3u, 0u}, {0x86bau, 1u, 5u, 2u},
        {0x86bbu, 1u, 5u, 2u}, {0x86bcu, 1u, 5u, 2u},
        {0x86bdu, 1u, 4u, 1u}, {0x86beu, 1u, 4u, 1u}
    };
    NmiRestoreClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x800000u;
    clock.span.fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, budget);
    const bool reset_allowed = cpu->ram[0x520u] != 0u;
    clock.span.timing = reset_allowed ? reset_enabled : timing;
    clock.span.count = reset_allowed ? sizeof reset_enabled / sizeof reset_enabled[0]
        : sizeof timing / sizeof timing[0];
    const Lufia2Memory memory = {NmiRestoreRead, NmiRestoreWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2NmiRestoreInterruptFrame(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == 0x8086bfu);
    assert(clock.span.index == clock.span.count && !clock.span.remaining &&
        !clock.interrupt_high_pending);
    Lufia2BridgeStoreCpuState(cpu, &state);
    cpu->PB = state.program_bank;
    Lufia2DecompFrameReturnComplete(clock.span.count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
    return true;
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK) || defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
void Lufia2NmiClockBeginOpcode(FixedSpanClock *clock) {
    if (clock->fetch_dispatch_opcode) {
        BeginFixedSpanOpcode(clock);
        return;
    }
    while (!clock->remaining && clock->index < clock->count) {
        const FixedSpanOpcode *timing = clock->timing + clock->index;
        const uint32_t pc = clock->bank | timing->pc;
        Cart *cart = g_snes->cart;
        const uint32_t last = pc + timing->fetched - 1u;
        /* Immutable ROM; the admitted window excludes observers. */
        clock->cpu->open_bus = cart->rom[last & 0x7fffu];
        cart->cpuBusAddress = last;
        clock->fetch_master += timing->fetched * cpu_region_speed(pc);
        clock->remaining = timing->data_bytes;
        if (!clock->remaining)
            FinishFixedSpanOpcode(clock);
    }
}

uint8_t Lufia2NmiClockRead(void *context, uint32_t address) {
    FixedSpanClock *clock = context;
    Lufia2NmiClockBeginOpcode(clock);
    assert(clock->remaining);
    bool progress = false;
    const uint8_t value = Lufia2DecompFrameReturnReadByte(clock->cpu, address, &progress);
    clock->data_master += cpu_region_speed(address);
    clock->progress |= progress;
    if (!--clock->remaining)
        FinishFixedSpanOpcode(clock);
    return value;
}

#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
void Lufia2NmiClockWrite(void *context, uint32_t address, uint8_t value) {
    FixedSpanClock *clock = context;
    Lufia2NmiClockBeginOpcode(clock);
    assert(clock->remaining);
    bool progress = false;
    Lufia2DecompFrameReturnWriteByte(clock->cpu, address, value, &progress);
    clock->data_master += cpu_region_speed(address);
    clock->progress |= progress;
    if (!--clock->remaining)
        FinishFixedSpanOpcode(clock);
}
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_REQUEST)
void Lufia2ScreenFadeRequestHook(CpuState *cpu, uint32_t entry);

static uint32_t ScreenFadeRequestHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc & 0x7fffffu) == 0x0086c1u && hook == Lufia2ScreenFadeRequestHook
        ? pc + 5u : 0u;
}

bool Lufia2ScreenFadeRequestHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return ScreenFadeRequestHookEnd(pc, hook) != 0u;
}

void Lufia2ScreenFadeRequestHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = ScreenFadeRequestHookEnd(entry, Lufia2ScreenFadeRequestHook);
    const unsigned budget = 192u;
    if (!end || entry < 0x800000u || cpu != &g_cpu || cpu->m_flag != 1u ||
        !NmiClockWindowWithDeferredHdma(cpu, cpu->x_flag != 0u, entry, end, budget, budget,
            true, Lufia2ScreenFadeRequestHookOwned, true))
        return;
    const FixedSpanOpcode timing[] = {
        {0x86c1u, 3u, 4u, 1u},
        {0x86c4u, 2u, (uint8_t)(cpu->ram[0x0581u] & 0x80u ? 2u : 3u), 0u}
    };
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u,
        .timing = timing, .count = LUFIA2_NMI_FADE_REQUEST_OPCODES,
        .fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, budget)};
    const Lufia2Memory memory = {Lufia2NmiClockRead, Lufia2NmiClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2ScreenFadeCheckRequest(&memory, &state);
    Lufia2NmiClockBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == LUFIA2_NMI_FADE_REQUEST_OPCODES && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(LUFIA2_NMI_FADE_REQUEST_OPCODES, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_STEPS)
#include "lufia2/screen_fade_steps.h"
#include "screen_fade_timing.h"


void Lufia2ScreenFadeStepHook(CpuState *cpu, uint32_t entry);

static uint32_t ScreenFadeStepHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2ScreenFadeStepHook)
        return 0u;
    switch (pc & 0x7fffffu) {
    case 0x0086c6u: return pc + 0x15u;
    case 0x0086dbu: return pc + 0x17u;
    case 0x0086f2u: return pc + 0x10u;
    default: return 0u;
    }
}

bool Lufia2ScreenFadeStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return ScreenFadeStepHookEnd(pc, hook) != 0u;
}

bool Lufia2ScreenFadeClockHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2ScreenFadeStepHookOwned(pc, hook)
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_REQUEST)
        || Lufia2ScreenFadeRequestHookOwned(pc, hook)
#endif
        ;
}

static unsigned PrepareScreenFadeStepClock(
    const CpuState *cpu, uint32_t entry, FixedSpanOpcode *timing) {
    const FixedSpanOpcode *source;
    unsigned count;
    bool finished = false;
    if (entry == 0x8086c6u) {
        source = screen_fade_common_timing + 2u;
        count = LUFIA2_NMI_FADE_ACCUMULATE_OPCODES;
    } else if (entry == 0x8086dbu) {
        const uint8_t remaining_brightness = (uint8_t)(0x0fu - (cpu->A >> 8u));
        finished = ((uint8_t)(remaining_brightness - 1u) & 0x80u) != 0u;
        source = screen_fade_out_timing;
        count = finished ? LUFIA2_NMI_FADE_OUT_OPCODES : 8u;
    } else {
        finished = (cpu->A >> 8u) >= 0x0fu;
        source = screen_fade_in_timing;
        count = finished ? LUFIA2_NMI_FADE_IN_OPCODES : 4u;
    }
    memcpy(timing, source, count * sizeof timing[0]);
    if (entry == 0x8086c6u)
        timing[count - 1u].cycles += !(cpu->A & 0x40u);
    else if (!finished)
        ++timing[count - 1u].cycles;
    return count;
}

void Lufia2ScreenFadeStepHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = ScreenFadeStepHookEnd(entry, Lufia2ScreenFadeStepHook);
    const unsigned budget = entry == 0x8086f2u ? 256u : 352u;
    if (!end || entry < 0x800000u || cpu != &g_cpu || cpu->m_flag != 1u ||
        !g_snes || !g_snes->apu || g_snes->vPos >= 262u ||
        !NmiClockWindowWithDeferredHdma(cpu, cpu->x_flag != 0u, entry, end,
            budget, budget, true, Lufia2ScreenFadeStepHookOwned, true))
        return;
    FixedSpanOpcode timing[LUFIA2_SCREEN_FADE_STEPS_MAX_OPCODES];
    const unsigned count = PrepareScreenFadeStepClock(cpu, entry, timing);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u, .timing = timing,
        .count = count, .fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, budget)};
    const Lufia2Memory memory = {Lufia2NmiClockRead, Lufia2NmiClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2ScreenFadeStep(&memory, &state, entry);
    Lufia2NmiClockBeginOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        (result.pc == 0x8086dbu || result.pc == 0x8086f2u || result.pc == 0x808702u));
    assert(cpu->master_cycles - start <= budget);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_STEPS)
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_LOADS)
#include "lufia2/nmi_tilemap_steps.h"
#endif

void Lufia2NmiTilemapStepHook(CpuState *cpu, uint32_t entry);

static uint32_t NmiTilemapStepHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2NmiTilemapStepHook)
        return 0u;
    switch (pc & 0x7fffffu) {
    case 0x0087fcu: return pc + 6u;
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_LOADS)
    case 0x008802u: case 0x008811u: case 0x008820u: return pc + 6u;
#endif
    case 0x00880du: case 0x00881cu: case 0x008829u: return pc + 4u;
    default: return 0u;
    }
}

bool Lufia2NmiTilemapStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return NmiTilemapStepHookEnd(pc, hook) != 0u;
}

void Lufia2NmiTilemapStepHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = NmiTilemapStepHookEnd(entry, Lufia2NmiTilemapStepHook);
    const unsigned budget = 256u;
    if (!end || entry < 0x800000u || cpu != &g_cpu || cpu->m_flag != 1u ||
        cpu->x_flag || !NmiClockWindowWithDeferredHdma(cpu, false, entry, end, budget, budget,
            true, Lufia2NmiTilemapStepHookOwned, true))
        return;
    FixedSpanOpcode timing[LUFIA2_NMI_TILEMAP_HEADER_OPCODES];
    unsigned count = 0u;
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_LOADS)
    const bool prepare = entry == 0x808802u || entry == 0x808811u || entry == 0x808820u;
    if (prepare) {
        timing[count++] = (FixedSpanOpcode){(uint16_t)entry, 3u, 3u, 0u};
        timing[count++] = (FixedSpanOpcode){(uint16_t)(entry + 3u), 3u, 3u, 0u};
    } else
#endif
    if (entry == 0x808829u) {
        timing[count++] = (FixedSpanOpcode){0x8829u, 2u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0x882bu, 2u, 5u, 2u};
    } else {
        const bool header = entry == 0x8087fcu;
        const uint8_t requests = header ? cpu->ram[0x74u] : (uint8_t)cpu->A;
        const uint8_t mask = header ? 0xc0u : entry == 0x80880du ? 0x30u : 0x0cu;
        const uint16_t bit_pc = (uint16_t)(entry + (header ? 2u : 0u));
        if (header)
            timing[count++] = (FixedSpanOpcode){(uint16_t)entry, 2u, 3u, 1u};
        timing[count++] = (FixedSpanOpcode){bit_pc, 2u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){bit_pc + 2u, 2u,
            (uint8_t)(requests & mask ? 2u : 3u), 0u};
    }
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u,
        .timing = timing, .count = count,
        .fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, budget)};
    const Lufia2Memory memory = {Lufia2NmiClockRead, Lufia2NmiClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_LOADS)
        prepare ? Lufia2NmiPrepareTilemapBlock(&state, entry) :
#endif
        Lufia2NmiStepTilemapRequests(&memory, &state, entry);
    Lufia2NmiClockBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FRONTS)
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
#include "lufia2/nmi_listed_dma_steps.h"
#endif

void Lufia2NmiScrollFrontHook(CpuState *cpu, uint32_t entry);

static uint32_t NmiScrollFrontHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2NmiScrollFrontHook)
        return 0u;
    switch (pc & 0x7fffffu) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FINISH)
    case 0x0087f3u: return (pc & 0xff0000u) | 0x87fcu;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
    case 0x0087c8u: case 0x0087d3u: case 0x0087deu: case 0x0087e9u:
        return pc + 4u;
#endif
    case 0x0087a7u: return (pc & 0xff0000u) | 0x87b2u;
    case 0x0087c4u: case 0x0087cfu: case 0x0087dau: case 0x0087e5u:
        return pc + 4u;
    default: return 0u;
    }
}

bool Lufia2NmiScrollFrontHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return NmiScrollFrontHookEnd(pc, hook) != 0u;
}

void Lufia2NmiScrollFrontHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = NmiScrollFrontHookEnd(entry, Lufia2NmiScrollFrontHook);
    const unsigned budget = 256u;
    const bool setup = entry == 0x8087a7u;
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FINISH)
    const bool finish = entry == 0x8087f3u;
#else
    const bool finish = false;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
    const bool prepare_dma = entry == 0x8087c8u || entry == 0x8087d3u ||
        entry == 0x8087deu || entry == 0x8087e9u;
#endif
    if (!end || entry < 0x800000u || cpu != &g_cpu ||
        (!setup && (cpu->m_flag != 1u || cpu->x_flag)) ||
        !NmiClockWindowWithDeferredHdma(cpu, cpu->x_flag != 0u, entry, end, budget, budget, true,
            Lufia2NmiScrollFrontHookOwned, true))
        return;
    const bool writes_hdma = finish && cpu->ram[0x81u];
    if (finish && (cpu->ram[cpu->S + 2u] != 0x60u || cpu->ram[cpu->S + 3u] != 0x86u))
        return;
    if (writes_hdma && (!g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit))
        return;
    FixedSpanOpcode timing[LUFIA2_NMI_SCROLL_SETUP_OPCODES];
    unsigned count;
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
    if (prepare_dma) {
        timing[0] = (FixedSpanOpcode){(uint16_t)entry, 2u, 3u, 1u};
        timing[1] = (FixedSpanOpcode){(uint16_t)(entry + 2u), 2u, 4u, 2u};
        count = LUFIA2_NMI_DMA_PREPARE_OPCODES;
    } else
#endif
    if (finish) {
        timing[0] = (FixedSpanOpcode){0x87f3u, 2u, 3u, 1u};
        timing[1] = (FixedSpanOpcode){0x87f5u, 2u, writes_hdma ? 2u : 3u, 0u};
        count = 2u;
        if (writes_hdma)
            timing[count++] = (FixedSpanOpcode){0x87f7u, 3u, 4u, 1u};
        timing[count++] = (FixedSpanOpcode){0x87fau, 1u, 4u, 1u};
        timing[count++] = (FixedSpanOpcode){0x87fbu, 1u, 6u, 2u};
    } else if (setup) {
        static const FixedSpanOpcode preparation[] = {
            {0x87a7u, 1u, 3u, 1u}, {0x87a8u, 2u, 3u, 0u},
            {0x87aau, 2u, 3u, 0u}, {0x87acu, 3u, 3u, 0u},
            {0x87afu, 3u, 3u, 0u}
        };
        memcpy(timing, preparation, sizeof preparation);
        count = LUFIA2_NMI_SCROLL_SETUP_OPCODES;
    } else {
        const unsigned request = (entry - 0x8087c4u) / 11u;
        timing[0] = (FixedSpanOpcode){(uint16_t)entry, 2u, 3u, 1u};
        timing[1] = (FixedSpanOpcode){(uint16_t)(entry + 2u), 2u,
            cpu->ram[0x75u + request] ? 2u : 3u, 0u};
        count = LUFIA2_NMI_DMA_SELECT_OPCODES;
    }
    const bool fetch_dispatch_opcode = writes_hdma || NmiClockReachesPhaseEdge(g_snes, budget);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u,
        .timing = timing, .count = count, .fetch_dispatch_opcode = fetch_dispatch_opcode};
    const Lufia2Memory memory = {
        fetch_dispatch_opcode ? FixedSpanRead : Lufia2NmiClockRead,
        fetch_dispatch_opcode ? FixedSpanWrite : Lufia2NmiClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FINISH)
    if (finish)
        result = Lufia2NmiFinishScrollAndReturn(&memory, &state);
    else
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
    if (prepare_dma)
        result = Lufia2NmiPrepareListedDma(&memory, &state, entry);
    else
#endif
        result = setup ? Lufia2NmiPrepareScrollWrites(&memory, &state)
            : Lufia2NmiSelectListedDma(&memory, &state, entry);
    if (fetch_dispatch_opcode)
        BeginFixedSpanOpcode(&clock);
    else
        Lufia2NmiClockBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_PAIRS) && defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK) && defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
void Lufia2NmiScrollPairHook(CpuState *cpu, uint32_t entry);

enum { NMI_SCROLL_PAIR_CLOCK_BUDGET = 320u };

bool Lufia2NmiScrollPairHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x8087b2u && hook == Lufia2NmiScrollPairHook;
}

bool Lufia2DecompNmiScrollPairHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2NmiScrollPairHookOwned(pc, hook);
}

static void PrepareNmiScrollPairClock(const CpuState *cpu, FixedSpanOpcode *timing) {
    static const FixedSpanOpcode pair[] = {
        {0x87b2u, 3u, 4u, 1u}, {0x87b5u, 2u, 4u, 1u},
        {0x87b7u, 3u, 4u, 1u}, {0x87bau, 2u, 4u, 1u},
        {0x87bcu, 1u, 2u, 0u}, {0x87bdu, 1u, 2u, 0u},
        {0x87beu, 1u, 2u, 0u}, {0x87bfu, 3u, 3u, 0u},
        {0x87c2u, 2u, 3u, 0u}
    };
    memcpy(timing, pair, sizeof pair);
    if (cpu->Y == 14u)
        --timing[8].cycles;
}

static bool NmiScrollPairClockSupported(const CpuState *cpu) {
    return cpu == &g_cpu && g_snes && g_snes->apu && g_snes->vPos < 262u &&
        cpu->m_flag == 1u &&
        cpu->X >= 0x210du && cpu->X <= 0x2114u &&
        cpu->Y == 2u * (cpu->X - 0x210du) &&
        NmiClockWindowWithDeferredHdma(cpu, false, 0x8087b2u, 0x8087c4u,
            NMI_SCROLL_PAIR_CLOCK_BUDGET, NMI_SCROLL_PAIR_CLOCK_BUDGET, true,
            Lufia2NmiScrollPairHookOwned, true);
}

void Lufia2NmiScrollPairHook(CpuState *cpu, uint32_t entry) {
    if (entry != 0x8087b2u || !NmiScrollPairClockSupported(cpu))
        return;
    FixedSpanOpcode timing[LUFIA2_NMI_SCROLL_PAIR_OPCODES];
    PrepareNmiScrollPairClock(cpu, timing);
    const bool reaches_phase_edge = NmiClockReachesPhaseEdge(g_snes, NMI_SCROLL_PAIR_CLOCK_BUDGET);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u, .timing = timing,
        .count = LUFIA2_NMI_SCROLL_PAIR_OPCODES, .fetch_dispatch_opcode = reaches_phase_edge};
    const Lufia2Memory memory = {
        reaches_phase_edge ? FixedSpanRead : Lufia2NmiClockRead,
        reaches_phase_edge ? FixedSpanWrite : Lufia2NmiClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2NmiWriteScrollPair(&memory, &state);
    if (reaches_phase_edge)
        BeginFixedSpanOpcode(&clock);
    else
        Lufia2NmiClockBeginOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        (result.pc == 0x8087b2u || result.pc == 0x8087c4u));
    assert(cpu->master_cycles - start <= NMI_SCROLL_PAIR_CLOCK_BUDGET);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK)
#include "lufia2/nmi_calls.h"

typedef struct NmiCallbackPlan {
    const FixedSpanOpcode *timing;
    unsigned count;
    uint32_t next;
    unsigned budget;
} NmiCallbackPlan;

static bool NmiCallbackHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2NmiResumeHook &&
        (pc == 0x80864cu || pc == 0x808653u || pc == 0x80865au);
}

static NmiCallbackPlan NmiCallbacksPlan(const CpuState *cpu, uint32_t entry) {
    static const FixedSpanOpcode primary_present[] = {
        {0x864cu, 2u, 3u, 1u}, {0x864eu, 2u, 2u, 0u}
    };
    static const FixedSpanOpcode secondary_present[] = {
        {0x864cu, 2u, 3u, 1u}, {0x864eu, 2u, 3u, 0u},
        {0x8653u, 2u, 3u, 1u}, {0x8655u, 2u, 2u, 0u}
    };
    static const FixedSpanOpcode scroll_present[] = {
        {0x864cu, 2u, 3u, 1u}, {0x864eu, 2u, 3u, 0u},
        {0x8653u, 2u, 3u, 1u}, {0x8655u, 2u, 3u, 0u},
        {0x865au, 2u, 3u, 1u}, {0x865cu, 2u, 2u, 0u}
    };
    static const FixedSpanOpcode callbacks_absent[] = {
        {0x864cu, 2u, 3u, 1u}, {0x864eu, 2u, 3u, 0u},
        {0x8653u, 2u, 3u, 1u}, {0x8655u, 2u, 3u, 0u},
        {0x865au, 2u, 3u, 1u}, {0x865cu, 2u, 3u, 0u}
    };
    const unsigned offset = entry == 0x80864cu ? 0u : entry == 0x808653u ? 2u : 4u;
    NmiCallbackPlan plan;
    if (entry == 0x80864cu && cpu->ram[0x6au]) {
        plan = (NmiCallbackPlan){primary_present, 2u, 0x808650u, 0u};
    } else if (entry != 0x80865au && cpu->ram[0x6fu]) {
        plan = (NmiCallbackPlan){secondary_present + offset, 4u - offset, 0x808657u, 0u};
    } else {
        const bool scroll = cpu->ram[0x71u] != 0u;
        plan = (NmiCallbackPlan){(scroll ? scroll_present : callbacks_absent) + offset,
            6u - offset, scroll ? 0x80865eu : 0x808661u, 0u};
    }
    const unsigned reads = plan.count / 2u;
    const unsigned taken = reads - (plan.next != 0x808661u);
    plan.budget = plan.count * 2u * cpu_region_speed(entry) + reads * 8u + taken * 6u + 80u;
    return plan;
}

static bool NmiCallbacksSupported(const CpuState *cpu, uint32_t entry,
    NmiCallbackPlan *plan) {
    if ((entry != 0x80864cu && entry != 0x808653u && entry != 0x80865au) ||
        (entry == 0x80864cu && cpu->x_flag != 1u) || cpu->m_flag != 1u ||
        !g_snes || !cpu->ram || cpu->ram != g_snes->ram)
        return false;
    *plan = NmiCallbacksPlan(cpu, entry);
    const unsigned reserve = entry == 0x80864cu ? 218u : 172u;
    return NmiClockWindowWithDeferredHdma(cpu, cpu->x_flag != 0u, entry, plan->next,
        plan->budget, reserve, true, NmiCallbackHookOwned, true);
}

static bool RunNativeNmiCallbacks(CpuState *cpu, uint32_t entry) {
    NmiCallbackPlan plan;
    if (!NmiCallbacksSupported(cpu, entry, &plan))
        return false;
    const bool reaches_phase_edge = NmiClockReachesPhaseEdge(g_snes, plan.budget);
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x800000u;
    clock.timing = plan.timing;
    clock.count = reaches_phase_edge ? 2u : plan.count;
    clock.fetch_dispatch_opcode = reaches_phase_edge;
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    uint32_t next;
    if (reaches_phase_edge) {
        /* A later check may fit its own window and fold its ROM fetches. */
        const uint16_t request = entry == 0x80864cu ? 0x6au : entry == 0x808653u ? 0x6fu : 0x71u;
        const uint8_t value = Lufia2NmiClockRead(&clock, request);
        state.accumulator = (uint16_t)((state.accumulator & 0xff00u) | value);
        state.zero = value == 0u;
        state.negative = (value & 0x80u) != 0u;
        next = entry + (value ? 4u : 7u);
    } else {
        const Lufia2Memory memory = {Lufia2NmiClockRead, NULL, &clock, NULL, NULL};
        const Lufia2ExecutionResult result = Lufia2MainNmiResume(&memory, &state, entry, NULL, NULL);
        assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == plan.next);
        next = result.pc;
    }
    Lufia2NmiClockBeginOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    cpu->PB = state.program_bank;
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(next);
    return true;
}
extern int g_interp_apu_driving;
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
bool Lufia2NmiPadStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_DMA_SETUP)
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
static bool NmiUploadHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
#endif

bool Lufia2NmiDmaSetupHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool NmiUploadDmaHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    if (Lufia2NmiDmaSetupHookOwned(pc, hook))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
    return NmiUploadHookOwned(pc, hook);
#elif defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
    return Lufia2NmiPadStepHookOwned(pc, hook);
#else
    return false;
#endif
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
bool Lufia2NmiUploadCheckHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool NmiUploadHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
    if (Lufia2NmiPadStepHookOwned(pc, hook))
        return true;
#endif
    return Lufia2NmiUploadCheckHookOwned(pc, hook);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_JOYPAD_GATE)
bool Lufia2NmiJoypadGateHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

static bool NmiUploadJoypadHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    if (Lufia2NmiJoypadGateHookOwned(pc, hook))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_NMI_DMA_SETUP)
    return NmiUploadDmaHookOwned(pc, hook);
#elif defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
    return NmiUploadHookOwned(pc, hook);
#elif defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
    return Lufia2NmiPadStepHookOwned(pc, hook);
#else
    return false;
#endif
}
#endif

typedef enum NmiUploadPhase {
    NMI_UPLOAD_STATUS,
    NMI_UPLOAD_OAM_FLAG,
    NMI_UPLOAD_OAM_BRANCH,
    NMI_UPLOAD_OAM_DATA,
    NMI_UPLOAD_PALETTE_FLAG,
    NMI_UPLOAD_PALETTE_BRANCH,
    NMI_UPLOAD_PALETTE_DATA,
    NMI_UPLOAD_BUSY_READ,
    NMI_UPLOAD_BUSY_BRANCH,
    NMI_UPLOAD_PAD_SETUP,
    NMI_UPLOAD_PAD_READ,
    NMI_UPLOAD_PAD_BRANCH,
    NMI_UPLOAD_PAD_CHANGED,
    NMI_UPLOAD_PAD_COUNTDOWN,
    NMI_UPLOAD_REPEAT_BRANCH,
    NMI_UPLOAD_PAD_REPEAT,
    NMI_UPLOAD_PAD_NEXT,
    NMI_UPLOAD_PAD_LOOP,
    NMI_UPLOAD_RESTORE,
    NMI_UPLOAD_RETURN,
    NMI_UPLOAD_DONE
} NmiUploadPhase;

typedef struct NmiUploadClock {
    FixedSpanClock bus;
    NmiUploadPhase phase;
    FixedSpanOpcode branch;
    unsigned pad;
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
    bool pad_step;
    unsigned opcodes;
    unsigned progress_mask;
#endif
    uint8_t request;
    bool busy;
    uint16_t buttons;
    uint16_t previous_buttons;
    uint16_t countdown;
    uint16_t word;
    uint32_t word_address;
    bool word_pending;
} NmiUploadClock;

static void NmiUploadSelectPhase(NmiUploadClock *clock, NmiUploadPhase phase) {
    static const FixedSpanOpcode status[] = {
        {0x8703u, 1u, 3u, 1u}, {0x8704u, 2u, 3u, 0u}};
    static const FixedSpanOpcode oam_flag[] = {
        {0x8706u, 2u, 3u, 1u}, {0x8708u, 2u, 2u, 0u}};
    static const FixedSpanOpcode oam_data[] = {
        {0x870cu, 2u, 2u, 0u}, {0x870eu, 2u, 5u, 2u},
        {0x8710u, 3u, 3u, 0u}, {0x8713u, 3u, 5u, 2u},
        {0x8716u, 2u, 2u, 0u}, {0x8718u, 3u, 4u, 1u},
        {0x871bu, 3u, 3u, 0u}, {0x871eu, 3u, 5u, 2u},
        {0x8721u, 2u, 2u, 0u}, {0x8723u, 3u, 4u, 1u},
        {0x8726u, 2u, 2u, 0u}, {0x8728u, 3u, 4u, 1u},
        {0x872bu, 3u, 3u, 0u}, {0x872eu, 3u, 5u, 2u},
        {0x8731u, 2u, 2u, 0u}, {0x8733u, 3u, 4u, 1u}};
    static const FixedSpanOpcode palette_flag[] = {
        {0x8736u, 2u, 3u, 1u}, {0x8738u, 2u, 2u, 0u}};
    static const FixedSpanOpcode palette_data[] = {
        {0x873cu, 2u, 2u, 0u}, {0x873eu, 2u, 5u, 2u},
        {0x8740u, 2u, 2u, 0u}, {0x8742u, 3u, 4u, 1u},
        {0x8745u, 2u, 2u, 0u}, {0x8747u, 3u, 4u, 1u},
        {0x874au, 3u, 3u, 0u}, {0x874du, 3u, 5u, 2u},
        {0x8750u, 2u, 2u, 0u}, {0x8752u, 3u, 4u, 1u},
        {0x8755u, 2u, 2u, 0u}, {0x8757u, 3u, 4u, 1u},
        {0x875au, 3u, 3u, 0u}, {0x875du, 3u, 5u, 2u},
        {0x8760u, 2u, 2u, 0u}, {0x8762u, 3u, 4u, 1u}};
    static const FixedSpanOpcode busy_read[] = {
        {0x8765u, 3u, 4u, 1u}, {0x8768u, 1u, 2u, 0u}};
    static const FixedSpanOpcode pad_setup[] = {
        {0x876bu, 2u, 3u, 0u}, {0x876du, 3u, 3u, 0u}};
    static const FixedSpanOpcode pad_read[] = {
        {0x8770u, 3u, 5u, 2u}, {0x8773u, 2u, 5u, 2u},
        {0x8775u, 3u, 5u, 2u}};
    static const FixedSpanOpcode pad_changed[] = {
        {0x8791u, 3u, 7u, 2u}, {0x8794u, 3u, 3u, 0u},
        {0x8797u, 2u, 5u, 2u}, {0x8799u, 2u, 5u, 2u},
        {0x879bu, 3u, 3u, 0u}, {0x879eu, 3u, 7u, 2u}};
    static const FixedSpanOpcode countdown[] = {{0x877au, 3u, 10u, 4u}};
    static const FixedSpanOpcode pad_repeat[] = {
        {0x877fu, 3u, 5u, 2u}, {0x8782u, 3u, 5u, 2u},
        {0x8785u, 2u, 5u, 2u}, {0x8787u, 2u, 5u, 2u},
        {0x8789u, 3u, 3u, 0u}, {0x878cu, 3u, 7u, 2u},
        {0x878fu, 2u, 3u, 0u}};
    static const FixedSpanOpcode pad_next[] = {
        {0x87a1u, 1u, 2u, 0u}, {0x87a2u, 1u, 2u, 0u}};
    static const FixedSpanOpcode restore[] = {{0x87a5u, 1u, 4u, 1u}};
    static const FixedSpanOpcode return_frame[] = {{0x87a6u, 1u, 6u, 2u}};
    const FixedSpanOpcode *timing = NULL;
    unsigned count = 0u;
#define NMI_UPLOAD_PLAN(name) timing = name; count = sizeof name / sizeof *name
    switch (phase) {
    case NMI_UPLOAD_STATUS: NMI_UPLOAD_PLAN(status); break;
    case NMI_UPLOAD_OAM_FLAG: NMI_UPLOAD_PLAN(oam_flag); break;
    case NMI_UPLOAD_OAM_DATA: NMI_UPLOAD_PLAN(oam_data); break;
    case NMI_UPLOAD_PALETTE_FLAG: NMI_UPLOAD_PLAN(palette_flag); break;
    case NMI_UPLOAD_PALETTE_DATA: NMI_UPLOAD_PLAN(palette_data); break;
    case NMI_UPLOAD_BUSY_READ: NMI_UPLOAD_PLAN(busy_read); break;
    case NMI_UPLOAD_PAD_SETUP: NMI_UPLOAD_PLAN(pad_setup); break;
    case NMI_UPLOAD_PAD_READ: NMI_UPLOAD_PLAN(pad_read); break;
    case NMI_UPLOAD_PAD_CHANGED: NMI_UPLOAD_PLAN(pad_changed); break;
    case NMI_UPLOAD_PAD_COUNTDOWN: NMI_UPLOAD_PLAN(countdown); break;
    case NMI_UPLOAD_PAD_REPEAT: NMI_UPLOAD_PLAN(pad_repeat); break;
    case NMI_UPLOAD_PAD_NEXT: NMI_UPLOAD_PLAN(pad_next); break;
    case NMI_UPLOAD_RESTORE: NMI_UPLOAD_PLAN(restore); break;
    case NMI_UPLOAD_RETURN: NMI_UPLOAD_PLAN(return_frame); break;
    case NMI_UPLOAD_DONE: break;
    default: {
        unsigned pc;
        bool taken;
        switch (phase) {
        case NMI_UPLOAD_OAM_BRANCH: pc = 0x870au; taken = !(clock->request & 0xc0u); break;
        case NMI_UPLOAD_PALETTE_BRANCH: pc = 0x873au; taken = !(clock->request & 0xc0u); break;
        case NMI_UPLOAD_BUSY_BRANCH: pc = 0x8769u; taken = clock->busy; break;
        case NMI_UPLOAD_PAD_BRANCH: pc = 0x8778u; taken = clock->buttons != clock->previous_buttons; break;
        case NMI_UPLOAD_REPEAT_BRANCH: pc = 0x877du; taken = clock->countdown != 1u; break;
        default: assert(phase == NMI_UPLOAD_PAD_LOOP); pc = 0x87a3u; taken = clock->pad != 0u; break;
        }
        clock->branch = (FixedSpanOpcode){(uint16_t)pc, 2u, (uint8_t)(2u + taken), 0u};
        timing = &clock->branch;
        count = 1u;
        break;
    }
    }
#undef NMI_UPLOAD_PLAN
    clock->phase = phase;
    clock->bus.timing = timing;
    clock->bus.count = count;
    clock->bus.index = 0u;
    clock->bus.progress_mask = 0u;
}

static void NmiUploadAdvancePhase(NmiUploadClock *clock) {
    NmiUploadPhase next;
    switch (clock->phase) {
    case NMI_UPLOAD_STATUS: next = NMI_UPLOAD_OAM_FLAG; break;
    case NMI_UPLOAD_OAM_FLAG: next = NMI_UPLOAD_OAM_BRANCH; break;
    case NMI_UPLOAD_OAM_BRANCH: next = clock->request & 0xc0u ? NMI_UPLOAD_OAM_DATA : NMI_UPLOAD_PALETTE_FLAG; break;
    case NMI_UPLOAD_OAM_DATA: next = NMI_UPLOAD_PALETTE_FLAG; break;
    case NMI_UPLOAD_PALETTE_FLAG: next = NMI_UPLOAD_PALETTE_BRANCH; break;
    case NMI_UPLOAD_PALETTE_BRANCH: next = clock->request & 0xc0u ? NMI_UPLOAD_PALETTE_DATA : NMI_UPLOAD_BUSY_READ; break;
    case NMI_UPLOAD_PALETTE_DATA: next = NMI_UPLOAD_BUSY_READ; break;
    case NMI_UPLOAD_BUSY_READ: next = NMI_UPLOAD_BUSY_BRANCH; break;
    case NMI_UPLOAD_BUSY_BRANCH: next = clock->busy ? NMI_UPLOAD_BUSY_READ : NMI_UPLOAD_PAD_SETUP; break;
    case NMI_UPLOAD_PAD_SETUP: clock->pad = 2u; next = NMI_UPLOAD_PAD_READ; break;
    case NMI_UPLOAD_PAD_READ: next = NMI_UPLOAD_PAD_BRANCH; break;
    case NMI_UPLOAD_PAD_BRANCH: next = clock->buttons != clock->previous_buttons ? NMI_UPLOAD_PAD_CHANGED : NMI_UPLOAD_PAD_COUNTDOWN; break;
    case NMI_UPLOAD_PAD_COUNTDOWN: next = NMI_UPLOAD_REPEAT_BRANCH; break;
    case NMI_UPLOAD_REPEAT_BRANCH: next = clock->countdown != 1u ? NMI_UPLOAD_PAD_NEXT : NMI_UPLOAD_PAD_REPEAT; break;
    case NMI_UPLOAD_PAD_CHANGED:
    case NMI_UPLOAD_PAD_REPEAT: next = NMI_UPLOAD_PAD_NEXT; break;
    case NMI_UPLOAD_PAD_NEXT: next = NMI_UPLOAD_PAD_LOOP; break;
    case NMI_UPLOAD_PAD_LOOP:
        next = clock->pad ? NMI_UPLOAD_PAD_READ : NMI_UPLOAD_RESTORE;
        clock->pad = 0u;
        break;
    case NMI_UPLOAD_RESTORE: next = NMI_UPLOAD_RETURN; break;
    default: assert(clock->phase == NMI_UPLOAD_RETURN); next = NMI_UPLOAD_DONE; break;
    }
    NmiUploadSelectPhase(clock, next);
}

static void NmiUploadBeginOpcode(NmiUploadClock *clock) {
    while (!clock->bus.remaining && clock->phase != NMI_UPLOAD_DONE) {
        if (clock->bus.index == clock->bus.count) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
            const bool finished = clock->pad_step && clock->phase == NMI_UPLOAD_PAD_LOOP;
            if (clock->pad_step) {
                clock->progress_mask |= clock->bus.progress_mask << clock->opcodes;
                clock->opcodes += clock->bus.count;
            } else
#endif
                Lufia2DecompFramePairedAccountSpan(clock->bus.cpu, 0x808703u,
                    clock->bus.count, clock->bus.progress_mask);
            NmiUploadAdvancePhase(clock);
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
            if (finished)
                return;
#endif
        }
        if (clock->phase != NMI_UPLOAD_DONE) {
            if (clock->bus.fetch_dispatch_opcode)
                BeginFixedSpanOpcode(&clock->bus);
            else
                Lufia2NmiClockBeginOpcode(&clock->bus);
        }
    }
}

static void NmiUploadCaptureByte(NmiUploadClock *clock, uint32_t address, uint8_t value) {
    const unsigned offset = address & 0xffffu;
    if (clock->phase == NMI_UPLOAD_OAM_FLAG || clock->phase == NMI_UPLOAD_PALETTE_FLAG)
        clock->request = value;
    else if (clock->phase == NMI_UPLOAD_BUSY_READ)
        clock->busy = (value & 1u) != 0u;
    else {
        uint16_t *word = NULL;
        unsigned low = 0u;
        if (clock->phase == NMI_UPLOAD_PAD_READ) {
            low = 0x4218u + clock->pad;
            if (offset == low || offset == low + 1u)
                word = &clock->buttons;
            else {
                low = 0x055eu + clock->pad;
                word = &clock->previous_buttons;
            }
        } else if (clock->phase == NMI_UPLOAD_PAD_COUNTDOWN) {
            low = 0x055au + clock->pad;
            word = &clock->countdown;
        }
        if (word)
            *word = offset == low ? value : (uint16_t)(*word | ((uint16_t)value << 8));
    }
}

static uint8_t NmiUploadRead(void *context, uint32_t address) {
    NmiUploadClock *clock = context;
    NmiUploadBeginOpcode(clock);
    FixedSpanClock *bus = &clock->bus;
    assert(bus->remaining);
    bool progress = false;
    uint8_t value;
    if (clock->word_pending) {
        assert(address == clock->word_address + 1u);
        value = (uint8_t)(clock->word >> 8);
        clock->word_pending = false;
    } else if (clock->phase == NMI_UPLOAD_PAD_READ &&
               bus->timing[bus->index].pc == 0x8770u) {
        clock->word = Lufia2DecompFrameReturnReadWord(bus->cpu, address, address + 1u, &progress);
        clock->word_address = address;
        clock->word_pending = true;
        value = (uint8_t)clock->word;
    } else if (clock->phase == NMI_UPLOAD_BUSY_READ) {
        value = Lufia2DecompNmiReadJoypadBusy(bus->cpu, &progress);
    } else {
        value = Lufia2DecompFrameReturnReadByte(bus->cpu, address, &progress);
    }
    NmiUploadCaptureByte(clock, address, value);
    bus->data_master += cpu_region_speed(address);
    bus->progress |= progress;
    if (!--bus->remaining)
        FinishFixedSpanOpcode(bus);
    return value;
}

static void NmiUploadWrite(void *context, uint32_t address, uint8_t value) {
    NmiUploadClock *clock = context;
    NmiUploadBeginOpcode(clock);
    FixedSpanClock *bus = &clock->bus;
    assert(bus->remaining);
    const FixedSpanOpcode *opcode = bus->timing + bus->index;
    const bool hardware_word = opcode->data_bytes == 2u &&
        (address & 0xffffu) >= 0x2100u && (address & 0xffffu) < 0x4380u;
    bool progress = false;
    if (hardware_word && bus->remaining == 2u) {
        clock->word = value;
        clock->word_address = address;
    } else if (hardware_word) {
        assert(address == clock->word_address + 1u);
        const uint16_t word = (uint16_t)(clock->word | ((uint16_t)value << 8));
        Lufia2DecompFrameReturnWriteWord(bus->cpu, clock->word_address, address, word, &progress);
    } else {
        Lufia2DecompFrameReturnWriteByte(bus->cpu, address, value, &progress);
    }
    bus->data_master += cpu_region_speed(address);
    bus->progress |= progress;
    if (!--bus->remaining)
        FinishFixedSpanOpcode(bus);
}

bool Lufia2NmiUploadSupported(const CpuState *cpu) {
    unsigned reserve = 20000u;
    if (cpu == &g_cpu && g_snes && cpu->ram && cpu->ram == g_snes->ram &&
        !((cpu->ram[0x72u] | cpu->ram[0x73u]) & 0xc0u) &&
        !g_snes->autoJoyRead && !g_snes->autoJoyTimer)
        reserve = 2048u;
    if (!g_snes || !g_snes->inNmi || g_snes->inIrq || !g_snes->dma || !g_snes->apu ||
        cpu != &g_cpu || !cpu->ram || cpu->ram != g_snes->ram ||
        cpu->emulation || cpu->PB != 0x80u ||
        cpu->DB != 0x80u || cpu->D || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        cpu->S < 0x1f00u || cpu->S > 0x1ff3u || cpu->host_return_valid != 2u ||
        !Lufia2DecompFramePairedCallReady(cpu, 0x808703u) || g_interp_apu_driving ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        g_snes->beamMasterLast != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled || !g_snes->hdmaBeamOff ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
        g_snes->dma->hdmaPendingInit || g_snes->autoJoyTimer > 4224u ||
        g_snes->vPos >= 262u || g_snes->hPos >= 1364u || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || !g_snes->cart->rom ||
        g_snes->cart->romSize < 0x07a7u)
        return false;
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    const unsigned end_line = g_snes->vPos < 225u ? 225u : 262u;
    if ((end_line - g_snes->vPos) * 1364u - g_snes->hPos < reserve)
        return false;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline && (deadline <= cpu->master_cycles || deadline - cpu->master_cycles < reserve))
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles) &&
#if defined(LUFIA2_HAVE_NATIVE_NMI_JOYPAD_GATE)
        Lufia2DecompFrameRangeAllows(0x808703u, 0x8087a7u, NmiUploadJoypadHookOwned);
#elif defined(LUFIA2_HAVE_NATIVE_NMI_DMA_SETUP)
        Lufia2DecompFrameRangeAllows(0x808703u, 0x8087a7u, NmiUploadDmaHookOwned);
#elif defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
        Lufia2DecompFrameRangeAllows(0x808703u, 0x8087a7u, NmiUploadHookOwned);
#elif defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
        Lufia2DecompFrameRangeAllows(0x808703u, 0x8087a7u, Lufia2NmiPadStepHookOwned);
#else
        Lufia2DecompFrameRangeQuiet(0x808703u, 0x8087a7u);
#endif
}

RecompReturn Lufia2NmiRunUploads(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    NmiUploadClock clock = {0};
    clock.bus.cpu = cpu;
    clock.bus.bank = 0x800000u;
    NmiUploadSelectPhase(&clock, NMI_UPLOAD_STATUS);
    const Lufia2Memory memory = {NmiUploadRead, NmiUploadWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2NmiSpritesPaletteAndPads(&memory, &state);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x8087a6u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    cpu->S = (uint16_t)(cpu->S + 1u);
    const uint16_t low = NmiUploadRead(&clock, cpu->S);
    cpu->S = (uint16_t)(cpu->S + 1u);
    const uint16_t high = NmiUploadRead(&clock, cpu->S);
    NmiUploadBeginOpcode(&clock);
    assert(clock.phase == NMI_UPLOAD_DONE && !clock.word_pending);
    const uint16_t ret_s = (uint16_t)(cpu->S - 2u);
    const uint32_t target = ((uint32_t)cpu->PB << 16) | (uint16_t)((high << 8) + low + 1u);
    return Lufia2BridgeResolveReturn(cpu, &frame, 2u, result.pc, ret_s, target);
}
#if defined(LUFIA2_HAVE_NATIVE_NMI_JOYPAD_GATE)
#include "lufia2/nmi_joypad_gate.h"

void Lufia2NmiJoypadGateHook(CpuState *cpu, uint32_t entry);

typedef struct NmiJoypadGateClock {
    FixedSpanClock bus;
    FixedSpanOpcode timing[LUFIA2_NMI_JOYPAD_GATE_OPCODES];
} NmiJoypadGateClock;

static uint32_t NmiJoypadGateHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x808765u && hook == Lufia2NmiJoypadGateHook ? 0x80876bu : 0u;
}

bool Lufia2NmiJoypadGateHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return NmiJoypadGateHookEnd(pc, hook) != 0u;
}

static uint8_t NmiJoypadGateRead(void *context, uint32_t address) {
    NmiJoypadGateClock *clock = context;
    const uint8_t status = Lufia2NmiClockRead(&clock->bus, address);
    clock->timing[2].cycles = (uint8_t)(2u + (status & 1u));
    return status;
}

void Lufia2NmiJoypadGateHook(CpuState *cpu, uint32_t entry) {
    const unsigned budget = 128u;
    if (!NmiJoypadGateHookEnd(entry, Lufia2NmiJoypadGateHook) ||
        cpu != &g_cpu || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        !NmiClockWindow(cpu, cpu->x_flag != 0u, entry, 0x80876bu, budget, budget,
            true, Lufia2NmiJoypadGateHookOwned))
        return;
    const uint64_t start = cpu->master_cycles;
    NmiJoypadGateClock clock = {0};
    clock.timing[0] = (FixedSpanOpcode){0x8765u, 3u, 4u, 1u};
    clock.timing[1] = (FixedSpanOpcode){0x8768u, 1u, 2u, 0u};
    clock.timing[2] = (FixedSpanOpcode){0x8769u, 2u, 2u, 0u};
    clock.bus = (FixedSpanClock){.cpu = cpu, .bank = 0x800000u,
        .timing = clock.timing, .count = LUFIA2_NMI_JOYPAD_GATE_OPCODES,
        .fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, budget)};
    const Lufia2Memory memory = {NmiJoypadGateRead, NULL, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2NmiPollJoypadReady(&memory, &state);
    Lufia2NmiClockBeginOpcode(&clock.bus);
    assert(clock.bus.index == clock.bus.count && !clock.bus.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        (result.pc == entry || result.pc == 0x80876bu));
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= budget);
    Lufia2DecompFrameReturnComplete(clock.bus.count, clock.bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_DMA_SETUP)
#include "lufia2/nmi_dma_setup.h"

void Lufia2NmiDmaSetupHook(CpuState *cpu, uint32_t entry);

static uint32_t NmiDmaSetupHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2NmiDmaSetupHook)
        return 0u;
    return pc == 0x80870cu ? 0x808731u : pc == 0x80873cu ? 0x808760u : 0u;
}

bool Lufia2NmiDmaSetupHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return NmiDmaSetupHookEnd(pc, hook) != 0u;
}

void Lufia2NmiDmaSetupHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = NmiDmaSetupHookEnd(entry, Lufia2NmiDmaSetupHook);
    const unsigned budget = 512u;
    if (!end || cpu != &g_cpu || cpu->m_flag != 1u || cpu->x_flag ||
        !NmiClockWindow(cpu, false, entry, end, budget, budget, true,
            Lufia2NmiDmaSetupHookOwned))
        return;
    const uint64_t start = cpu->master_cycles;
    NmiUploadClock clock = {0};
    clock.bus.cpu = cpu;
    clock.bus.bank = 0x800000u;
    clock.bus.fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, budget);
    NmiUploadSelectPhase(&clock, entry == 0x80870cu
        ? NMI_UPLOAD_OAM_DATA : NMI_UPLOAD_PALETTE_DATA);
    /* Stop before the existing LDA/STA pair that starts the transfer. */
    clock.bus.count = LUFIA2_NMI_DMA_SETUP_OPCODES;
    const Lufia2Memory memory = {NmiUploadRead, NmiUploadWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2NmiPrepareUploadDma(&memory, &state, entry);
    assert(clock.bus.index == clock.bus.count && !clock.bus.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == end);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= budget);
    Lufia2DecompFrameReturnComplete(clock.bus.count, clock.bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
#include "lufia2/nmi_upload_checks.h"

void Lufia2NmiUploadCheckHook(CpuState *cpu, uint32_t entry);

static uint32_t NmiUploadCheckHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2NmiUploadCheckHook &&
        (pc == 0x808706u || pc == 0x808736u) ? pc + 6u : 0u;
}

bool Lufia2NmiUploadCheckHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return NmiUploadCheckHookEnd(pc, hook) != 0u;
}

void Lufia2NmiUploadCheckHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = NmiUploadCheckHookEnd(entry, Lufia2NmiUploadCheckHook);
    const unsigned budget = 128u;
    if (!end || cpu != &g_cpu || cpu->m_flag != 1u || cpu->x_flag ||
        !NmiClockWindow(cpu, false, entry, end, budget, budget,
            true, Lufia2NmiUploadCheckHookOwned))
        return;
    const uint8_t request = cpu->ram[entry == 0x808706u ? 0x72u : 0x73u];
    const FixedSpanOpcode timing[] = {
        {(uint16_t)entry, 2u, 3u, 1u},
        {(uint16_t)(entry + 2u), 2u, 2u, 0u},
        {(uint16_t)(entry + 4u), 2u, (uint8_t)(request & 0xc0u ? 2u : 3u), 0u}
    };
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u,
        .timing = timing, .count = LUFIA2_NMI_UPLOAD_CHECK_OPCODES,
        .fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, budget)};
    const Lufia2Memory memory = {Lufia2NmiClockRead, Lufia2NmiClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2NmiCheckUploadRequest(&memory, &state, entry);
    Lufia2NmiClockBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        clock.index == LUFIA2_NMI_UPLOAD_CHECK_OPCODES && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
#include "lufia2/nmi_pad_steps.h"

void Lufia2NmiPadStepHook(CpuState *cpu, uint32_t entry);

static uint32_t NmiPadStepHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x808770u && hook == Lufia2NmiPadStepHook ? 0x8087a5u : 0u;
}

bool Lufia2NmiPadStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return NmiPadStepHookEnd(pc, hook) != 0u;
}

void Lufia2NmiPadStepHook(CpuState *cpu, uint32_t entry) {
    /* The repeat path uses at most 69 cycles plus one refresh. */
    const unsigned budget = 640u;
    if (entry != 0x808770u || cpu != &g_cpu || cpu->m_flag || cpu->x_flag ||
        (cpu->X != 0u && cpu->X != 2u) ||
        !NmiClockWindow(cpu, false, entry, 0x8087a5u, budget, budget,
            true, Lufia2NmiPadStepHookOwned))
        return;
    NmiUploadClock clock = {0};
    clock.bus.cpu = cpu;
    clock.bus.bank = 0x800000u;
    clock.bus.fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, budget);
    clock.pad = cpu->X;
    clock.pad_step = true;
    NmiUploadSelectPhase(&clock, NMI_UPLOAD_PAD_READ);
    const Lufia2Memory memory = {NmiUploadRead, NmiUploadWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2NmiReadPadStep(&memory, &state);
    NmiUploadBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(cpu->master_cycles - start <= budget);
    (void)start;
    assert(!clock.bus.remaining && !clock.word_pending &&
        clock.opcodes <= LUFIA2_NMI_PAD_STEP_OPCODES &&
        (clock.phase == NMI_UPLOAD_PAD_READ || clock.phase == NMI_UPLOAD_RESTORE));
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.opcodes, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
#include "lufia2/nmi_finish.h"

enum { NMI_DISPLAY_MAX_CLOCKS = 632u, NMI_DISPLAY_MAX_OPCODES = 22u };

typedef struct NmiDisplayPlan {
    FixedSpanOpcode timing[NMI_DISPLAY_MAX_OPCODES];
    unsigned count;
    unsigned budget;
} NmiDisplayPlan;

static void NmiDisplaySchedule(const CpuState *cpu, NmiDisplayPlan *plan) {
    static const FixedSpanOpcode rollover[] = {
        {0x8664u, 3u, 4u, 1u}, {0x8667u, 3u, 4u, 1u},
        {0x866au, 3u, 4u, 1u}, {0x866du, 2u, 2u, 0u},
        {0x866fu, 1u, 2u, 0u}, {0x8670u, 3u, 4u, 1u},
        {0x8673u, 2u, 2u, 0u}, {0x8675u, 2u, 2u, 0u},
        {0x8677u, 3u, 4u, 1u}, {0x867au, 3u, 4u, 1u},
        {0x867du, 1u, 2u, 0u}, {0x867eu, 3u, 4u, 1u},
        {0x8681u, 2u, 2u, 0u}, {0x8683u, 2u, 2u, 0u},
        {0x8685u, 3u, 4u, 1u}, {0x8688u, 3u, 4u, 1u},
        {0x868bu, 1u, 2u, 0u}, {0x868cu, 3u, 4u, 1u},
        {0x868fu, 2u, 2u, 0u}, {0x8691u, 2u, 2u, 0u},
        {0x8693u, 3u, 4u, 1u}, {0x8696u, 3u, 6u, 2u}
    };
    unsigned count = NMI_DISPLAY_MAX_OPCODES;
    if (cpu->ram[0xb50u] & 0x80u) {
        count = 4u;
    } else {
        for (unsigned field = 0u; field < 3u; ++field) {
            if ((uint8_t)(cpu->ram[0xb50u - field] + 1u) < 60u) {
                count = 8u + field * 6u;
                break;
            }
        }
    }
    memcpy(plan->timing, rollover, count * sizeof rollover[0]);
    plan->count = count;
    if (count != NMI_DISPLAY_MAX_OPCODES)
        ++plan->timing[count - 1u].cycles;
    unsigned budget = 80u;
    const unsigned fetch_speed = cpu_region_speed(0x808664u);
    for (unsigned i = 0u; i < count; ++i) {
        const FixedSpanOpcode *step = plan->timing + i;
        budget += step->fetched * fetch_speed + step->data_bytes * 8u +
            (step->cycles - step->fetched - step->data_bytes) * 6u;
    }
    plan->budget = budget - 2u;
}

static bool NmiDisplayHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x808664u && hook == Lufia2NmiResumeHook;
}

static bool NmiDisplaySupported(const CpuState *cpu, NmiDisplayPlan *plan) {
    if (!g_snes || !cpu->ram || cpu->ram != g_snes->ram || cpu->m_flag != 1u)
        return false;
    NmiDisplaySchedule(cpu, plan);
    return NmiClockWindowWithDeferredHdma(cpu, cpu->x_flag != 0u, 0x808664u, 0x808699u, plan->budget,
        NMI_DISPLAY_MAX_CLOCKS, true, NmiDisplayHookOwned, true);
}

static bool RunNativeNmiDisplay(CpuState *cpu) {
    NmiDisplayPlan plan;
    if (!NmiDisplaySupported(cpu, &plan))
        return false;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x800000u;
    clock.timing = plan.timing;
    clock.count = plan.count;
    clock.fetch_dispatch_opcode = NmiClockReachesPhaseEdge(g_snes, plan.budget);
    const Lufia2Memory memory = {Lufia2NmiClockRead, Lufia2NmiClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2NmiDisplayAndClock(&memory, &state);
    Lufia2NmiClockBeginOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == 0x808699u);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    cpu->PB = state.program_bank;
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
    return true;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_STEPS)
#include "lufia2/battle_nmi_timer_steps.h"

enum { BATTLE_TIMER_HEADER_BUDGET = 288u, BATTLE_TIMER_ADVANCE_BUDGET = 160u };

void Lufia2BattleTimerStepHook(CpuState *cpu, uint32_t entry);

static bool BattleTimerStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleTimerStepHook &&
        (pc == 0x858f1fu || pc == 0x858f3eu);
}

static bool BattleTimerClockSupported(const CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
    if ((entry != 0x858f1fu && entry != 0x858f3eu) ||
        cpu->PB != 0x85u || cpu->DB != 0x85u || cpu->D || cpu->emulation ||
        cpu->_flag_D || cpu->m_flag != 1u || cpu->x_flag != 1u ||
        cpu->X > 0x38u || (cpu->X & 7u) || cpu->Y > 0xffu ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) || !cpu->ram ||
        cpu->S < 0x1f00u || cpu->S > 0x1ffdu ||
        !Lufia2DecompNmiHasInterruptOwner() ||
        !Lufia2DecompFrameReturnCpuReady())
        return false;
    const uint64_t budget = entry == 0x858f1fu
        ? BATTLE_TIMER_HEADER_BUDGET : BATTLE_TIMER_ADVANCE_BUDGET;
    if (cpu->master_cycles > UINT64_MAX - budget ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !g_snes || !g_snes->dma || g_snes->ram != cpu->ram ||
        !g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->hPos >= 1364u || g_snes->vPos >= 262u ||
        g_snes->beamMasterLast != cpu->master_cycles ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
        cpu->ram[cpu->S + 1u] != 0x78u || cpu->ram[cpu->S + 2u] != 0x8eu)
        return false;
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    if (phase >= 1364u || clock != cpu->master_cycles)
        return false;
    const unsigned next_line = g_snes->vPos < 225u ? 225u : 262u;
    const uint64_t before_edge =
        (uint64_t)(next_line - g_snes->vPos) * 1364u - g_snes->hPos;
    return budget < before_edge && NmiSpanAvoidsHdma(g_snes, budget, true) &&
        (entry != 0x858f1fu || Lufia2DecompFrameRangeAllows(
            0x858f1fu, 0x858f29u, BattleTimerStepHookOwned)) &&
        Lufia2DecompFrameRangeAllows(
            0x858f3eu, 0x858f47u, BattleTimerStepHookOwned);
#else
    (void)cpu;
    (void)entry;
    return false;
#endif
}

void Lufia2BattleTimerStepHook(CpuState *cpu, uint32_t entry) {
    if (!BattleTimerClockSupported(cpu, entry))
        return;
    FixedSpanOpcode timing[10];
    unsigned count = 0u;
    bool expired = false;
    if (entry == 0x858f1fu) {
        const bool active = cpu->ram[0x1b17u + cpu->X] != 0u;
        timing[count++] = (FixedSpanOpcode){0x8f1fu, 3u, 4u, 1u};
        timing[count++] = (FixedSpanOpcode){0x8f22u, 2u,
            (uint8_t)(active ? 2u : 3u), 0u};
        if (active) {
            expired = cpu->ram[0x1b18u + cpu->X] == 1u;
            timing[count++] = (FixedSpanOpcode){0x8f24u, 3u, 7u, 2u};
            timing[count++] = (FixedSpanOpcode){0x8f27u, 2u,
                (uint8_t)(expired ? 2u : 3u), 0u};
        }
    }
    if (!expired) {
        timing[count++] = (FixedSpanOpcode){0x8f3eu, 1u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0x8f3fu, 1u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0x8f40u, 2u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0x8f42u, 1u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0x8f43u, 2u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0x8f45u, 2u,
            (uint8_t)(cpu->X == 0x38u ? 2u : 3u), 0u};
    }
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x850000u;
    clock.timing = timing;
    clock.count = count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleTimerStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    assert(result.pc == 0x858f1fu || result.pc == 0x858f29u || result.pc == 0x858f47u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_CALLS)
#include "lufia2/battle_timed_callbacks.h"

enum { BATTLE_TIMER_CALL_CLOCK_CAPACITY = 96u };

void Lufia2BattleTimerCallHook(CpuState *cpu, uint32_t entry);

bool Lufia2BattleTimerCallHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_STEPS)
    if (BattleTimerStepHookOwned(pc, hook))
        return true;
#endif
    return hook == Lufia2BattleTimerCallHook &&
        (pc == 0x858f1bu || pc == 0x858f3cu);
}

typedef struct BattleTimerCallClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[BATTLE_TIMER_CALL_CLOCK_CAPACITY];
    uint32_t next;
    bool child;
    bool returning;
    unsigned visited;
} BattleTimerCallClock;

static void BattleTimerCallOpcode(BattleTimerCallClock *clock, uint16_t pc,
    unsigned fetched, unsigned cycles, unsigned data) {
    assert(clock->span.count < BATTLE_TIMER_CALL_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

static bool PrepareBattleTimerCallClock(BattleTimerCallClock *clock,
                                        CpuState *cpu, uint32_t entry) {
    if (!cpu->ram || cpu->PB != 0x85u || cpu->DB != 0x85u || cpu->D ||
        cpu->emulation || cpu->_flag_D || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        (entry != 0x858f1bu && entry != 0x858f3cu))
        return false;
    unsigned slot = entry == 0x858f1bu ? 0u : (uint8_t)cpu->X;
    if (slot > 0x38u || (slot & 7u))
        return false;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x850000u;
    clock->span.timing = clock->timing;
    clock->child = false;
    clock->returning = false;
    BattleTimerCallOpcode(clock, (uint16_t)entry, 2u, 3u, 0u);
    if (entry == 0x858f1bu) {
        clock->visited = 0u;
        BattleTimerCallOpcode(clock, 0x8f1du, 2u, 2u, 0u);
    } else {
        BattleTimerCallOpcode(clock, 0x8f3eu, 1u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f3fu, 1u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f40u, 2u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f42u, 1u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f43u, 2u, 2u, 0u);
        slot += 8u;
        BattleTimerCallOpcode(clock, 0x8f45u, 2u, slot == 0x40u ? 2u : 3u, 0u);
        if (slot != 0x40u && clock->visited == 8u) {
            clock->next = 0x858f1fu;
            return true;
        }
    }
    for (; slot < 0x40u; slot += 8u) {
        ++clock->visited;
        const bool active = cpu->ram[0x1b17u + slot] != 0u;
        const bool expired = active && cpu->ram[0x1b18u + slot] == 1u;
        BattleTimerCallOpcode(clock, 0x8f1fu, 3u, 4u, 1u);
        BattleTimerCallOpcode(clock, 0x8f22u, 2u, active ? 2u : 3u, 0u);
        if (active) {
            BattleTimerCallOpcode(clock, 0x8f24u, 3u, 7u, 2u);
            BattleTimerCallOpcode(clock, 0x8f27u, 2u, expired ? 2u : 3u, 0u);
        }
        if (expired) {
            const unsigned selector = (uint8_t)(cpu->ram[0x1b19u + slot] << 1);
            BattleTimerCallOpcode(clock, 0x8f29u, 3u, 4u, 1u);
            BattleTimerCallOpcode(clock, 0x8f2cu, 1u, 2u, 0u);
            BattleTimerCallOpcode(clock, 0x8f2du, 1u, 2u, 0u);
            BattleTimerCallOpcode(clock, 0x8f2eu, 2u, 3u, 0u);
            BattleTimerCallOpcode(clock, 0x8f30u, 3u,
                5u + ((0x05u + selector) > 0xffu), 2u);
            BattleTimerCallOpcode(clock, 0x8f33u, 3u, 5u, 2u);
            BattleTimerCallOpcode(clock, 0x8f36u, 1u, 4u, 2u);
            BattleTimerCallOpcode(clock, 0x8f37u, 2u, 3u, 0u);
            BattleTimerCallOpcode(clock, 0x8f39u, 2u, 3u, 0u);
            BattleTimerCallOpcode(clock, 0x8f3bu, 1u, 6u, 2u);
            clock->child = true;
            clock->next = 0x858f3cu;
            return true;
        }
        BattleTimerCallOpcode(clock, 0x8f3eu, 1u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f3fu, 1u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f40u, 2u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f42u, 1u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f43u, 2u, 2u, 0u);
        BattleTimerCallOpcode(clock, 0x8f45u, 2u, slot == 0x38u ? 2u : 3u, 0u);
        if (slot != 0x38u && clock->visited == 8u) {
            clock->next = 0x858f1fu;
            return true;
        }
    }
    BattleTimerCallOpcode(clock, 0x8f47u, 2u, 3u, 0u);
    clock->returning = true;
    clock->next = 0x858f49u;
    return true;
}

static bool BattleTimerCallWindowSupported(const BattleTimerCallClock *clock) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
    const CpuState *cpu = clock->span.cpu;
    if (!Lufia2DecompFrameReturnCpuReady() ||
        !Lufia2DecompNmiHasInterruptOwner() ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) || cpu->S < 0x1f20u || cpu->S > 0x1ff8u ||
        cpu->master_cycles != cpu->coprocessor_master_cycles ||
        !g_snes || !g_snes->dma || g_snes->ram != cpu->ram ||
        !g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->hPos >= 1364u || g_snes->vPos >= 262u ||
        g_snes->beamMasterLast != cpu->master_cycles ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer ||
        cpu->ram[cpu->S + 1u] != 0x78u || cpu->ram[cpu->S + 2u] != 0x8eu)
        return false;
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (g_snes->dma->channel[channel].dmaActive)
            return false;
    uint64_t budget = clock->returning
        ? cpu_region_speed(0x858f49u) + 2u * 8u + 3u * 6u : 0u;
    for (unsigned index = 0u; index < clock->span.count; ++index) {
        const FixedSpanOpcode *op = clock->timing + index;
        budget += op->fetched * cpu_region_speed(0x850000u | op->pc) +
            op->data_bytes * 8u +
            (op->cycles - op->fetched - op->data_bytes) * 6u;
    }
    budget += 40u * (budget / 1324u + 1u);
    if (cpu->master_cycles > UINT64_MAX - budget)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || current != cpu->master_cycles)
        return false;
    const unsigned edge = g_snes->vPos < 225u ? 225u : 262u;
    return budget < (uint64_t)(edge - g_snes->vPos) * 1364u - g_snes->hPos &&
        NmiSpanAvoidsHdma(g_snes, budget, true) &&
        Lufia2DecompFrameRangeAllows(
            0x858f1bu, 0x858f49u, Lufia2BattleTimerCallHookOwned);
#else
    (void)clock;
    return false;
#endif
}

static uint8_t BattleTimerCallChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    BattleTimerCallClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->child && site == 0x858f3bu && frame_size == 2u &&
        clock->span.index == clock->span.count && !clock->span.remaining);
    state->resume_pc = target;
    return 0u;
}

void Lufia2BattleTimerCallHook(CpuState *cpu, uint32_t entry) {
    BattleTimerCallClock clock = {0};
    if (!PrepareBattleTimerCallClock(&clock, cpu, entry) ||
        !BattleTimerCallWindowSupported(&clock))
        return;
    const Lufia2Memory memory = {
        FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = entry == 0x858f1bu
        ? Lufia2BattleRunTimedCallbacks(&memory, &state, BattleTimerCallChild, &clock)
        : Lufia2BattleResumeTimedCallbacks(&memory, &state, BattleTimerCallChild, &clock);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    const uint32_t next = result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND
        ? state.resume_pc : result.pc;
    assert((clock.child && result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND) ||
        (clock.returning && next == 0x858f49u));
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.span.count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(next);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_NMI_CALLBACKS)
#include "lufia2/battle_timed_callbacks.h"

void Lufia2BattleNmiCallbackHook(CpuState *cpu, uint32_t entry);

static uint32_t BattleNmiCallbackHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2BattleNmiCallbackHook)
        return 0u;
    switch (pc) {
    case 0x858e79u: case 0x858e7cu: case 0x858e8eu: return 0x858e97u;
    default: return 0u;
    }
}

bool Lufia2BattleNmiCallbackHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return BattleNmiCallbackHookEnd(pc, hook) != 0u;
}

static bool BattleNmiCallbackWindow(const CpuState *cpu, bool *fetch_dispatch_opcode) {
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
    const unsigned budget = 512u;
    if (cpu != &g_cpu || !Lufia2DecompFrameReturnCpuReady() ||
        !Lufia2DecompNmiHasInterruptOwner() || cpu->emulation || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x85u || cpu->DB != 0x85u || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->S < 0x1f02u || cpu->S > 0x1ff3u ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u && cpu->host_return_valid != 3u) ||
        cpu->master_cycles != cpu->coprocessor_master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget || !g_snes || !g_snes->dma ||
        !g_snes->apu || !cpu->ram || cpu->ram != g_snes->ram ||
        !g_snes->inNmi || g_snes->inIrq || g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->hPos >= 1364u || g_snes->vPos >= 262u ||
        g_snes->beamMasterLast != cpu->master_cycles || g_snes->dma->dmaBusy ||
        g_snes->dma->dmaTimer || (g_snes->dma->hdmaPendingInit && !g_snes->hdmaBeamOff) ||
        snesrecomp_beam_hold_active())
        return false;
    const Cart *cart = g_snes->cart;
    if (!cart || cart->type != CART_LOROM || !cart->rom || cart->romSize <= 0x28e97u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return false;
    for (unsigned i = 0u; i < 8u; ++i)
        if (g_snes->dma->channel[i].dmaActive)
            return false;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline && (deadline <= cpu->master_cycles || deadline - cpu->master_cycles < budget))
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    const unsigned edge = g_snes->vPos < 225u ? 225u : 262u;
    const bool reaches_phase_edge = budget >= (uint64_t)(edge - g_snes->vPos) * 1364u - g_snes->hPos;
    if (phase >= 1364u || (current && current != cpu->master_cycles) ||
        (reaches_phase_edge && (!g_snes->hdmaBeamOff || deadline)) ||
        !NmiSpanAvoidsHdma(g_snes, budget, true) ||
        !Lufia2DecompFrameRangeAllows(0x858e79u, 0x858e97u, Lufia2BattleNmiCallbackHookOwned))
        return false;
    *fetch_dispatch_opcode = reaches_phase_edge || g_snes->dma->hdmaPendingInit != 0u;
    return true;
#else
    (void)cpu;
    (void)fetch_dispatch_opcode;
    return false;
#endif
}

void Lufia2BattleNmiCallbackHook(CpuState *cpu, uint32_t entry) {
    bool fetch_dispatch_opcode;
    if (!BattleNmiCallbackHookEnd(entry, Lufia2BattleNmiCallbackHook) ||
        !BattleNmiCallbackWindow(cpu, &fetch_dispatch_opcode))
        return;
    FixedSpanOpcode timing[LUFIA2_NMI_BATTLE_CALLBACK_OPCODES];
    unsigned count = 0u;
#define CALLBACK_OPCODE(pc, fetched, cycles, data) \
    (timing[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x858e8eu) {
        const unsigned cursor = cpu->ram[cpu->S + 1u] |
            (unsigned)cpu->ram[cpu->S + 2u] << 8;
        if (cursor > 14u || (cursor & 1u))
            return;
        CALLBACK_OPCODE(0x8e8eu, 1u, 5u, 2u);
        CALLBACK_OPCODE(0x8e8fu, 1u, 2u, 0u);
        CALLBACK_OPCODE(0x8e90u, 1u, 2u, 0u);
        CALLBACK_OPCODE(0x8e91u, 3u, 3u, 0u);
        CALLBACK_OPCODE(0x8e94u, 2u, cursor == 14u ? 2u : 3u, 0u);
        if (cursor == 14u)
            CALLBACK_OPCODE(0x8e96u, 1u, 4u, 1u);
    } else {
        const unsigned cursor = entry == 0x858e79u ? 0u : cpu->Y;
        if (cursor > 14u || (cursor & 1u))
            return;
        if (entry == 0x858e79u)
            CALLBACK_OPCODE(0x8e79u, 3u, 3u, 0u);
        CALLBACK_OPCODE(0x8e7cu, 3u, 4u, 1u);
        const bool finished = (cpu->ram[0x12e3u + cursor] & 0x80u) != 0u;
        CALLBACK_OPCODE(0x8e7fu, 2u, finished ? 3u : 2u, 0u);
        if (finished) {
            CALLBACK_OPCODE(0x8e96u, 1u, 4u, 1u);
        } else {
            CALLBACK_OPCODE(0x8e81u, 2u, 3u, 0u);
            CALLBACK_OPCODE(0x8e83u, 1u, 2u, 0u);
            CALLBACK_OPCODE(0x8e84u, 3u, 3u, 0u);
            CALLBACK_OPCODE(0x8e87u, 1u, 2u, 0u);
            CALLBACK_OPCODE(0x8e88u, 2u, 3u, 0u);
            CALLBACK_OPCODE(0x8e8au, 1u, 4u, 2u);
        }
    }
#undef CALLBACK_OPCODE
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x850000u, .timing = timing, .count = count,
        .fetch_dispatch_opcode = fetch_dispatch_opcode};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleNmiCallbackStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTINUATIONS)
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
uint32_t Lufia2DecompNmiTimedHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_JOYPAD_GATE)
    const uint32_t joypad_end = NmiJoypadGateHookEnd(pc, hook);
    if (joypad_end)
        return joypad_end;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_DMA_SETUP)
    const uint32_t dma_end = NmiDmaSetupHookEnd(pc, hook);
    if (dma_end)
        return dma_end;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
    const uint32_t upload_end = NmiUploadCheckHookEnd(pc, hook);
    if (upload_end)
        return upload_end;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
    const uint32_t pad_end = NmiPadStepHookEnd(pc, hook);
    if (pad_end)
        return pad_end;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_NMI_CALLBACKS)
    const uint32_t battle_end = BattleNmiCallbackHookEnd(pc, hook);
    if (battle_end)
        return battle_end;
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_STEPS)
    const uint32_t fade_step_end = ScreenFadeStepHookEnd(pc, hook);
    if (fade_step_end)
        return fade_step_end;
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_REQUEST)
    const uint32_t fade_end = ScreenFadeRequestHookEnd(pc, hook);
    if (fade_end)
        return fade_end;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_STEPS)
    const uint32_t tilemap_end = NmiTilemapStepHookEnd(pc, hook);
    if (tilemap_end)
        return tilemap_end;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FRONTS)
    const uint32_t scroll_end = NmiScrollFrontHookEnd(pc, hook);
    if (scroll_end)
        return scroll_end;
#endif
    if (hook != Lufia2NmiResumeHook)
        return 0u;
    switch (pc & 0x7fffffu) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
    case 0x008664u: return (pc & 0xff0000u) | 0x8699u;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_CLOCK)
    case 0x00864cu: case 0x008653u: case 0x00865au:
        return (pc & 0xff0000u) | 0x8661u;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK)
    case 0x00869bu: return (pc & 0xff0000u) | 0x86bfu;
#endif
    default: return 0u;
    }
}

bool Lufia2DecompNmiResumeHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_WIDTH)
    if ((pc & 0x7fffffu) == 0x008699u)
        return hook == Lufia2DecompPlayTimeTick &&
            Lufia2DecompPlayTimeTickMatches(Lufia2HoldPlayTime, Lufia2NmiPrepareFrameRestoreHook);
#endif
    if (hook != Lufia2NmiResumeHook)
        return false;
    switch (pc & 0x7fffffu) {
#if defined(LUFIA2_HAVE_NATIVE_NMI_ENTRY)
    case 0x00862du:
#endif
    case 0x008638u: case 0x00864cu: case 0x008653u: case 0x00865au:
#if defined(LUFIA2_HAVE_NATIVE_NMI_FINISH)
    case 0x008664u: case 0x00869bu:
#endif
        return true;
    default:
        return false;
    }
}
#endif

#endif
