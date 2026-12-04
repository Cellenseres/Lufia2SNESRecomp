#include "decomp_bridge/frame_returns.h"
#include <assert.h>
#include <stddef.h>
#include "snesrecomp_platform/beam_clock.h"

static unsigned s_frame_return_opcodes;
static unsigned s_frame_return_progress_mask;
static unsigned s_frame_return_last_progress;

bool Lufia2DecompFrameReturnCpuReady(void) {
    return !s_frame_return_interrupt_blocked;
}

bool Lufia2DecompFrameRangeAllows(uint32_t first, uint32_t end,
    bool (*owned)(uint32_t, void (*)(struct CpuState *, uint32_t))) {
    if (g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;
    first &= 0x7fffffu;
    end &= 0x7fffffu;
    if (first >= end || end - first > 256u ||
        (first >> 16) != ((end - 1u) >> 16))
        return false;
    for (unsigned page = first >> 8; page <= ((end - 1u) >> 8); ++page) {
        for (unsigned link = s_pre_opcode_hook_heads[page]; link;
             link = s_pre_opcode_hook_next[link - 1u]) {
            const uint32_t pc = s_pre_opcode_hooks[link - 1u].pc24;
            if (pc >= first && pc < end &&
                (!owned || !owned(0x800000u | pc, s_pre_opcode_hooks[link - 1u].hook)))
                return false;
        }
    }
    return true;
}

bool Lufia2DecompFrameRangeQuiet(uint32_t first, uint32_t end) {
    return Lufia2DecompFrameRangeAllows(first, end, NULL);
}

void Lufia2DecompFrameReturnWriteByte(CpuState *cpu, uint32_t address, uint8_t value,
                                      bool *progress) {
    const uint64_t before = g_interp_bridge_write_epoch;
    bridge_bus_write(cpu, address, value);
    *progress = before != g_interp_bridge_write_epoch;
}

uint8_t Lufia2DecompFrameReturnReadByte(CpuState *cpu, uint32_t address,
                                        bool *progress) {
    const uint64_t before = s_interp_dynamic_progress_epoch;
    const uint8_t value = bridge_bus_read(cpu, address);
    *progress = before != s_interp_dynamic_progress_epoch;
    return value;
}

uint8_t Lufia2DecompNmiReadJoypadBusy(CpuState *cpu, bool *progress) {
    assert(Lufia2DecompFramePairedCallReady(cpu, 0x808703u));
    const int previous = g_interp_apu_driving;
    g_interp_apu_driving = 1;
    const uint8_t value = Lufia2DecompFrameReturnReadByte(cpu, 0x804212u, progress);
    g_interp_apu_driving = previous;
    return value;
}

uint16_t Lufia2DecompFrameReturnReadWord(CpuState *cpu, uint32_t low, uint32_t high,
                                         bool *progress) {
    const uint64_t before = s_interp_dynamic_progress_epoch;
    uint16_t value;
    if (!bridge_bus_read_word(cpu, low, high, &value)) {
        value = bridge_bus_read(cpu, low);
        value |= (uint16_t)bridge_bus_read(cpu, high) << 8;
    }
    *progress = before != s_interp_dynamic_progress_epoch;
    return value;
}

void Lufia2DecompFrameReturnWriteWord(CpuState *cpu, uint32_t low, uint32_t high,
                                      uint16_t value, bool *progress) {
    const uint64_t before = g_interp_bridge_write_epoch;
    if (!bridge_bus_write_word(cpu, low, high, value, false)) {
        bridge_bus_write(cpu, low, (uint8_t)value);
        bridge_bus_write(cpu, high, (uint8_t)(value >> 8));
    }
    *progress = before != g_interp_bridge_write_epoch;
}

void Lufia2DecompFrameReturnAccountOpcode(CpuState *cpu, unsigned cycles,
                                          uint64_t master, bool progress) {
    Lufia2DecompNmiAccountCycles(cpu, cycles, master);
    if (progress && s_frame_return_auto_quiescent)
        bridge_apu_flush(cpu);
}

bool Lufia2DecompPrepareClockSpan(CpuState *cpu, unsigned budget, Lufia2DecompClockSpan *span) {
    if (!span)
        return false;
    span->remaining = 0;
#if defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY) && !defined(SNES_COSIM) &&                        \
    !defined(SNESRECOMP_INTERP_PROFILE) &&                                                         \
    (!defined(SNESRECOMP_REVERSE_DEBUG) || !SNESRECOMP_REVERSE_DEBUG)
    if (cpu != &g_cpu || !budget || budget > 352u || !s_frame_return_batch_allowed ||
        !s_frame_return_auto_quiescent || s_interp_bus_timing_active ||
        Lufia2NativeObserversActive() || !g_snes || !g_snes->apu || g_snes->ram != cpu->ram ||
        !g_snes->cart || !g_snes->hdmaBeamOff || g_snes->inNmi || g_snes->inIrq ||
        g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->beamMasterLast != cpu->master_cycles || cpu->master_cycles > UINT64_MAX - budget ||
        s_apu_pending_master > UINT64_MAX - budget || snesrecomp_beam_hold_active())
        return false;
    const Cart *cart = g_snes->cart;
    if (cart->type != CART_LOROM || cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 ||
        cart->sa1 || !g_snes->dma || g_snes->dma->dmaBusy || g_snes->dma->dmaTimer)
        return false;
    for (unsigned i = 0; i < 8; ++i)
        if (g_snes->dma->channel[i].dmaActive)
            return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (!charged || charged != cpu->master_cycles || phase >= 1364u || budget >= 1364u - phase ||
        !snesrecomp_beam_eventless_step(g_snes->hPos, g_snes->vPos, budget, true, false,
                                        g_snes->autoJoyRead))
        return false;
    span->cpu = cpu;
    span->system = g_snes;
    span->master = charged;
    span->refresh_phase = phase;
    span->remaining = budget;
    return true;
#else
    (void)cpu;
    (void)budget;
    return false;
#endif
}

bool Lufia2DecompClockSpanCanJoin(CpuState *cpu, const Lufia2DecompClockSpan *span, uint64_t first,
                                  uint64_t total) {
    if (!span || !span->remaining || !first || first >= total || span->cpu != cpu ||
        span->system != g_snes || span->master != cpu->master_cycles || total > span->remaining)
        return false;
    if (rtl_apu_extended_frame_timing() ||
        !interp_bridge_use_absolute_apu_timeline(rtl_apu_frame_timeline_active(), false, false)) {
        const uint64_t threshold = bridge_bounce_flush_thresh();
        if (s_apu_pending_master >= threshold || first >= threshold - s_apu_pending_master)
            return false;
    }
    return true;
}

void Lufia2DecompAccountClockSpan(CpuState *cpu, Lufia2DecompClockSpan *span, unsigned cycles,
                                  uint64_t master, bool progress) {
    if (!span || !span->remaining || !master || span->cpu != cpu || span->system != g_snes ||
        span->master != cpu->master_cycles || master > span->remaining) {
        if (span)
            span->remaining = 0;
        Lufia2DecompFrameReturnAccountOpcode(cpu, cycles, master, progress);
        return;
    }
    /* The certificate excludes every refresh/beam/device edge for the whole
     * bounded slice. Publish the same state at each observable boundary;
     * a certified pair may join eventless updates only after CanJoin proves
     * that the first cannot flush APU work. Guest cycles remain unchanged. */
    cpu->cycles += cycles;
    cpu->master_cycles += master;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    span->master = cpu->master_cycles;
    span->refresh_phase += master;
    span->remaining -= (uint32_t)master;
    snes_refresh_state_set(span->refresh_phase, cpu->master_cycles);
    g_snes->hPos = (uint16_t)(g_snes->hPos + master);
    g_snes->beamMasterLast = cpu->master_cycles;
    if (g_snes->autoJoyTimer)
        g_snes->autoJoyTimer =
            master >= g_snes->autoJoyTimer ? 0 : (uint16_t)(g_snes->autoJoyTimer - master);
    g_snes->inVblank = g_snes->vPos >= 225u;
    /* Same APU accounting as NmiAccountCycles for a certified no-SA1 cart.
     * In particular, relative floating credit is still updated at every
     * original progress flush, never merged across WRAM writes. */
    if (rtl_apu_extended_frame_timing() ||
        !interp_bridge_use_absolute_apu_timeline(rtl_apu_frame_timeline_active(), false, false)) {
        s_apu_pending_master += master;
        if (s_apu_pending_master >= bridge_bounce_flush_thresh())
            bridge_apu_flush(cpu);
    }
    if (progress && s_frame_return_auto_quiescent)
        bridge_apu_flush(cpu);
}

bool Lufia2DecompPrepareRomOpcodeSpan(CpuState *cpu, uint32_t base, unsigned count,
                                      Lufia2DecompRomOpcodeSpan *span) {
    if (!span)
        return false;
    span->count = 0;
    if (!cpu || !count || count > sizeof span->bytes || (base & 0xff000000u) ||
        !s_frame_return_batch_allowed || s_interp_bus_timing_active ||
        Lufia2NativeObserversActive() || !g_snes || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || (base & 0xffffu) < 0x8000u ||
        (base & 0xffffu) > 0x10000u - count || ((base >> 16) & 0x7fu) >= 0x40u)
        return false;
    Cart *cart = g_snes->cart;
    if (cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return false;
    const uint32_t offset = (((base >> 16) & 0x7fu) << 15) | (base & 0x7fffu);
    if (!cart->rom || offset >= cart->romSize || cart->romSize - offset < count)
        return false;
    memcpy(span->bytes, cart->rom + offset, count);
    span->cpu = cpu;
    span->cart = cart;
    span->base = base;
    span->count = (uint8_t)count;
    return true;
}

bool Lufia2DecompFetchRomOpcodeSpan(CpuState *cpu, const Lufia2DecompRomOpcodeSpan *span,
                                    uint32_t pc, unsigned fetched) {
    if (!span || !span->count || span->cpu != cpu || !span->cart || !fetched || fetched > 4u ||
        fetched > span->count || pc < span->base || pc - span->base > span->count - fetched)
        return false;
    cpu->open_bus = span->bytes[pc - span->base + fetched - 1u];
    ((Cart *)span->cart)->cpuBusAddress = pc + fetched - 1u;
    return true;
}

void Lufia2DecompFramePairedAccountSpan(const CpuState *cpu, uint32_t entry,
    unsigned count, unsigned progress_mask) {
    assert(Lufia2DecompFramePairedCallReady(cpu, entry) && count && count <= 32u);
    assert(s_frame_paired_call.steps && s_frame_paired_call.write_epoch &&
        s_frame_paired_call.dynamic_epoch);
    /* Preserve the owning interpreter's checkpoint before a child can yield. */
    *s_frame_paired_call.steps += (long)count;
    if (s_frame_return_auto_quiescent) {
        for (unsigned opcode = 0u; opcode < count && progress_mask;
             ++opcode, progress_mask >>= 1u)
            if (progress_mask & 1u)
                *s_frame_paired_call.steps = (long)(count - opcode - 1u);
        *s_frame_paired_call.write_epoch = g_interp_bridge_write_epoch;
        *s_frame_paired_call.dynamic_epoch = s_interp_dynamic_progress_epoch;
    }
}

int Lufia2DecompFramePairedFieldChild(CpuState *cpu, uint32_t target,
    uint32_t site, uint8_t frame_size, uint32_t *return_pc) {
    _Static_assert(LUFIA2_FIELD_TICK_OPCODES + LUFIA2_FIELD_EFFECT_OPCODES +
        LUFIA2_FIELD_TIMER_MAX_OPCODES + 1u <= LUFIA2_FIELD_CALL_OPCODE_BUDGET,
        "review composed field opcode budget");
    _Static_assert(LUFIA2_FIELD_TRIGGER_OWN_OPCODES + LUFIA2_EVENT_SLOT_OPCODE_BUDGET +
        LUFIA2_FIELD_IDLE_OPCODE_BUDGET + 1u <= LUFIA2_FIELD_TRIGGER_OPCODE_BUDGET,
        "review composed field trigger budget");
    const bool effects = site == 0x809c72u && target == 0x848000u && frame_size == 3u;
    const bool timer = site == 0x809c76u && target == 0x80c21au && frame_size == 2u;
    const bool event_timer = site == 0x8381cbu && target == 0x80cbaeu && frame_size == 3u;
    const bool idle = site == 0x8381d8u && target == 0x8380cdu && frame_size == 2u;
    const bool trigger = event_timer || idle;
    const uint32_t parent = trigger ? 0x8381c6u : 0x809c72u;
    const uint32_t caller_return = trigger ? 0x83808fu : 0x838077u;
    if ((!effects && !timer && !trigger) ||
        !Lufia2DecompFramePairedCallReady(cpu, parent) ||
        s_frame_paired_return_pc != caller_return)
        return (int)cpu_dispatch_call_pc_pushed(cpu, target, site, frame_size, return_pc);
    const FramePairedCallContext previous = s_frame_paired_call;
    const uint32_t previous_return = s_frame_paired_return_pc;
    const int previous_auto = s_frame_return_auto_quiescent;
    /* Each certified parent reserves its complete bounded call tree. */
    const unsigned preceding_opcodes = event_timer ? 4u : idle
        ? 9u + LUFIA2_EVENT_SLOT_OPCODE_BUDGET
        : effects ? 1u : LUFIA2_FIELD_EFFECT_OPCODES + 2u;
    const unsigned parent_budget = trigger
        ? LUFIA2_FIELD_TRIGGER_OPCODE_BUDGET : LUFIA2_FIELD_CALL_OPCODE_BUDGET;
    s_frame_paired_call.entry = target & 0x7fffffu;
    s_frame_paired_call.blocked = FramePairedCallBlocked(target, false,
        previous_auto, g_interp_bridge_pc_hook || Lufia2NativeObserversActive(),
        (long)(parent_budget - preceding_opcodes));
    s_frame_paired_return_pc = site + (uint32_t)frame_size + 1u;
    const RecompReturn result = cpu_dispatch_call_pc_pushed(
        cpu, target, site, frame_size, return_pc);
    s_frame_paired_call = previous;
    s_frame_paired_return_pc = previous_return;
    s_frame_return_auto_quiescent = previous_auto;
    return (int)result;
}

void Lufia2DecompFrameReturnComplete(unsigned count, unsigned progress_mask) {
    s_frame_return_opcodes = count;
    s_frame_return_progress_mask = progress_mask;
    s_frame_return_last_progress = 0u;
}

void Lufia2DecompFrameReturnCompleteSpan(unsigned count, unsigned last_progress) {
    s_frame_return_opcodes = count;
    s_frame_return_progress_mask = 0u;
    s_frame_return_last_progress = last_progress;
}

static unsigned FrameSpanHookBudget(uint32_t first, uint32_t end,
    void (*owner)(CpuState *, uint32_t), bool allow_internal) {
    if ((allow_internal && g_interp_bridge_pc_hook) ||
        !s_frame_return_batch_allowed || s_interp_bus_timing_active ||
        !owner || !s_frame_return_poll_opcode_budget ||
        s_frame_return_poll_opcode_budget > LUFIA2_FRAME_POLL_MAX_OPCODES ||
        Lufia2NativeObserversActive() || s_interp_continuous_read_epoch >
            UINT64_MAX - 8u * s_frame_return_poll_opcode_budget)
        return 0u;
    first &= 0x7fffffu;
    end &= 0x7fffffu;
    if (first >= end || end - first > 256u)
        return 0u;
    bool found = false;
    for (unsigned page = first >> 8; page <= ((end - 1u) >> 8); ++page) {
        for (unsigned link = s_pre_opcode_hook_heads[page]; link;
             link = s_pre_opcode_hook_next[link - 1u]) {
            const unsigned slot = link - 1u;
            const uint32_t pc = s_pre_opcode_hooks[slot].pc24;
            if (pc < first || pc >= end)
                continue;
            if ((!allow_internal && pc != first) ||
                s_pre_opcode_hooks[slot].hook != owner)
                return 0u;
            found |= pc == first;
        }
    }
    return found ? s_frame_return_poll_opcode_budget : 0u;
}

unsigned Lufia2DecompFrameSpanBudget(uint32_t first, uint32_t end,
    void (*owner)(CpuState *, uint32_t)) {
    return FrameSpanHookBudget(first, end, owner, false);
}

unsigned Lufia2DecompFrameOwnedSpanBudget(uint32_t first, uint32_t end,
    void (*owner)(CpuState *, uint32_t)) {
    return FrameSpanHookBudget(first, end, owner, true);
}

static void Lufia2DecompFrameReturnContinue(long *steps, int auto_quiescent,
                                            uint64_t *write_epoch,
                                            uint64_t *dynamic_epoch) {
    if (!s_frame_return_opcodes)
        return;
    *steps += (long)s_frame_return_opcodes - 1;
    if (auto_quiescent) {
        if (s_frame_return_last_progress)
            *steps = (long)(s_frame_return_opcodes - s_frame_return_last_progress);
        for (unsigned opcode = 0, mask = s_frame_return_progress_mask;
             opcode < s_frame_return_opcodes && mask; ++opcode, mask >>= 1u)
            if (mask & 1u)
                *steps = (long)(s_frame_return_opcodes - opcode - 1u);
        *write_epoch = g_interp_bridge_write_epoch;
        *dynamic_epoch = s_interp_dynamic_progress_epoch;
    }
    s_frame_return_opcodes = 0u;
    s_frame_return_progress_mask = 0u;
    s_frame_return_last_progress = 0u;
}

/* No opcode hook/observer may be bypassed by a native pair. Every CMP
 * advances the continuous-read epoch, so omitted intermediate ring entries
 * cannot match later states. Admission excludes the epoch-wrap boundary. */
bool Lufia2DecompFramePollBatchSupported(uint32_t entry) {
    if (!s_frame_return_batch_allowed || s_interp_bus_timing_active ||
        s_interp_continuous_read_epoch > UINT64_MAX - LUFIA2_FRAME_POLL_MAX_OPCODES ||
        Lufia2NativeObserversActive()) return false;
    /* The setter replaces an existing normalized PC in place. Cached slots
     * remain valid only while BOTH current keys and callbacks still match;
     * clearing/rebuilding the table is therefore safe without live pointers. */
    typedef struct PairSlots { uint32_t key; int slot[2]; bool valid; } PairSlots;
    static PairSlots cache[4];
    const uint32_t normalized = entry & 0x7fffffu;
    PairSlots *const saved = cache + ((normalized ^ (normalized >> 8)) & 3u);
    if (saved->valid && saved->key == normalized) {
        bool current = true;
        for (unsigned part = 0; part < 2u; ++part) {
            const int slot = saved->slot[part];
            if (slot < 0 || slot >= s_pre_opcode_hook_count ||
                s_pre_opcode_hooks[slot].pc24 != ((normalized + part * 2u) & 0x7fffffu)) {
                current = false; break;
            }
        }
        if (current)
            return Lufia2DecompFramePollHookIsNative(s_pre_opcode_hooks[saved->slot[0]].hook) &&
                Lufia2DecompFramePollHookIsNative(s_pre_opcode_hooks[saved->slot[1]].hook);
    }
    saved->valid = false;
    saved->key = normalized;
    for (unsigned part = 0; part < 2u; ++part) {
        const uint32_t key = (entry + part * 2u) & 0x7fffffu;
        bool native = false;
        for (int slot = (int)s_pre_opcode_hook_heads[key >> 8] - 1; slot >= 0;
             slot = (int)s_pre_opcode_hook_next[slot] - 1) {
            if (s_pre_opcode_hooks[slot].pc24 == key) {
                native = Lufia2DecompFramePollHookIsNative(s_pre_opcode_hooks[slot].hook);
                saved->slot[part] = slot;
                break;
            }
        }
        if (!native) return false;
    }
    saved->valid = true;
    return true;
}

/* Only an observer-free native poll may fold its pure LoROM opcode bytes.
 * There is no intervening clock or device work;
 * Fetched bytes are discarded; the last supplies the final bus latches.
 * Data reads and every opcode's clock accounting stay on the original path.
 * No pointer is retained past this call, and mapper/allocation/timing refusal
 * leaves every latch untouched for the ordinary fetch callbacks. */
bool Lufia2DecompPollFetchOpcode(CpuState *cpu, uint32_t pc, uint32_t fetched) {
    if (fetched < 1u || fetched > 4u || (pc & 0xff000000u) ||
        !s_frame_return_batch_allowed || s_interp_bus_timing_active ||
        Lufia2NativeObserversActive() || !g_snes ||
        !g_snes->cart || g_snes->cart->type != CART_LOROM ||
        (pc & 0xffffu) < 0x8000u || (pc & 0xffffu) > 0x10000u - fetched ||
        ((pc >> 16) & 0x7fu) >= 0x40u)
        return false;
    Cart *cart = g_snes->cart;
    const uint32_t offset = (((pc >> 16) & 0x7fu) << 15) | (pc & 0x7fffu);
    if (!cart->rom || offset >= cart->romSize || cart->romSize - offset < fetched)
        return false;
    cpu->open_bus = cart->rom[offset + fetched - 1u];
    cart->cpuBusAddress = (pc + fetched - 1u) & 0xffffffu;
    return true;
}

#include "native_frame_poll_idle.h"

static const uint8_t *FramePollRecordedValue(uint32_t address, uint8_t expected) {
    const BridgeDynamicValue *known =
        &s_bridge_dynamic_values[(address ^ (address >> 8) ^ (address >> 16)) & 63u];
    return known->valid && known->address == address && known->value == expected
        ? &known->value : NULL;
}

const FramePollIdleRuntime lufia2_frame_poll_idle_runtime = {
    .opcode_budget = &s_frame_return_poll_opcode_budget,
    .continuous_read_epoch = &s_interp_continuous_read_epoch,
    .apu_pending_master = &s_apu_pending_master,
    .apu_flush_threshold = bridge_bounce_flush_thresh,
    .recorded_value = FramePollRecordedValue,
};


#if defined(LUFIA2_HAVE_NATIVE_WAIT_RUNTIME)
#include "native_wait.h"
#include "native_wait_runtime.h"

static bool NativeWaitAdmissionBlocked(void) {
    return s_interp_bus_timing_active || !s_lle_master_deadline || Lufia2NativeObserversActive();
}

static bool NativeWaitTraceEnabled(void) {
    return s_interp_pctrace || itrace_enabled();
}

static void BeginNativeWaitOpcode(CpuState *cpu, NativeWaitBusTiming *bus) {
    *bus = (NativeWaitBusTiming){s_interp_bus_master, s_interp_bus_cycles};
    s_interp_bus_master = 0u;
    s_interp_bus_cycles = 0u;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
}

static void FinishNativeWaitOpcode(CpuState *cpu, const NativeWaitBusTiming *bus, unsigned cycles) {
    s_interp_bus_timing_active = 0;
    const unsigned internal = cycles > s_interp_bus_cycles ? cycles - s_interp_bus_cycles : 0u;
    const uint64_t master = s_interp_bus_master + (uint64_t)internal * 6u;
    s_interp_bus_master = bus->master_cycles;
    s_interp_bus_cycles = bus->bus_cycles;
    ++g_interp_bridge_steps;
    Lufia2DecompNmiAccountCycles(cpu, cycles, master);
}

static bool NativeWaitHookWindowReady(void) {
    return s_interp_bridge_depth == 1 && s_interp_bounce_owner_depth == 0 &&
        s_frame_return_auto_quiescent && !s_frame_return_interrupt_blocked;
}

static bool NativeWaitResumeReady(void) {
    return s_interp_bridge_depth == 0;
}

static void NativeWaitYieldQuiescent(void) {
    s_lle_quiescent_yield = 1;
}

static void NativeWaitResumeStopped(CpuState *cpu, uint32_t next) {
    s_lle_resume_pc24 = next;
    bridge_apu_flush(cpu);
}

const NativeWaitRuntime lufia2_native_wait_runtime = {
    .dynamic_progress_epoch = &s_interp_dynamic_progress_epoch,
    .admission_blocked = NativeWaitAdmissionBlocked,
    .trace_enabled = NativeWaitTraceEnabled,
    .step_cap = interp_step_cap,
    .begin_opcode = BeginNativeWaitOpcode,
    .finish_opcode = FinishNativeWaitOpcode,
    .hook_window_ready = NativeWaitHookWindowReady,
    .resume_ready = NativeWaitResumeReady,
    .yield_quiescent = NativeWaitYieldQuiescent,
    .flush_apu = bridge_apu_flush,
    .resume_stopped = NativeWaitResumeStopped,
};
#endif
