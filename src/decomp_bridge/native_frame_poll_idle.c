#include "native_frame_poll_idle.h"

#include <string.h>
#include "common_rtl.h"
#include "frame_returns.h"
#include "nmi_resume.h"
#include "runtime_timing.h"
#include "snes/interp_bridge.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

extern Snes *g_snes;

#if defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && \
    (!defined(SNESRECOMP_REVERSE_DEBUG) || !SNESRECOMP_REVERSE_DEBUG)
#define LUFIA2_FRAME_POLL_BEAM_CLOCKS 1
#endif

static uint64_t s_frame_return_idle_opcodes;
uint64_t Lufia2DecompNativeIdleSteps(void) { return s_frame_return_idle_opcodes; }

#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS)
static uint64_t s_native_idle_diagnostics[16], s_native_idle_contexts[16];
static bool s_native_idle_reference_clock;
#endif
uint32_t Lufia2DecompFramePollReferenceClock(uint32_t enabled) {
#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS)
    s_native_idle_reference_clock = enabled != 0u;
    return 1u;
#else
    (void)enabled;
    return 0u;
#endif
}
static bool Lufia2NativeIdleDenied(unsigned reason) {
#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS)
    ++s_native_idle_diagnostics[reason];
#else
    (void)reason;
#endif
    return false;
}
static void Lufia2NativeIdleAccepted(unsigned reason) {
#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS)
    ++s_native_idle_diagnostics[reason];
#else
    (void)reason;
#endif
}
uint32_t Lufia2DecompNativeIdleDiagnostics(uint64_t out[16], uint64_t contexts[16]) {
    if (!out || !contexts) return 0;
#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS)
    memcpy(out, s_native_idle_diagnostics, sizeof s_native_idle_diagnostics);
    memcpy(contexts, s_native_idle_contexts, sizeof s_native_idle_contexts);
    return 1;
#else
    memset(out, 0, 16u * sizeof *out);
    memset(contexts, 0, 16u * sizeof *contexts);
    return 0;
#endif
}
/* Only classifies a rejected top-level gate; it never advances guest state. */
static unsigned Lufia2NativeIdleContextReason(const CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS) && defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
    if (cpu != &g_cpu) return 0;
    if (!Lufia2DecompFramePollBatchSupported(entry)) return 1;
    if (!cpu->m_flag || cpu->x_flag > 1u || cpu->emulation || cpu->D ||
        cpu->S < 0x1f00u || cpu->S > 0x1fffu || cpu->PB != entry >> 16 || !cpu->ram) return 0;
    if (!g_snes || g_snes->ram != cpu->ram || !g_snes->apu || !g_snes->dma) return 2;
    if (g_snes->inNmi || g_snes->inIrq) return 3;
    if (g_snes->hIrqEnabled || g_snes->vIrqEnabled) return 4;
    if (!g_snes->hdmaBeamOff || g_snes->beamMasterLast != cpu->master_cycles) return 5;
    if (g_snes->hPos >= 1364u || g_snes->vPos >= 262u) return 6;
    if (snesrecomp_beam_hold_active()) return 7;
    if (!g_snes->cart) return 8;
    return 14;
#else
    (void)cpu; (void)entry;
#endif
    return 0;
}


/* Diagnostic wrapper calls this only with DetailProfile enabled. */
void Lufia2DecompFramePollProbe(const CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS)
    if (Lufia2DecompFramePollIsCounterPair(entry))
        ++s_native_idle_contexts[Lufia2NativeIdleContextReason(cpu, entry)];
#else
    (void)cpu; (void)entry;
#endif
}

#if defined(LUFIA2_FRAME_POLL_BEAM_CLOCKS)
static bool FramePollApuFlushEdgesEnabled(void) {
    return rtl_apu_extended_frame_timing() ||
        !interp_bridge_use_absolute_apu_timeline(rtl_apu_frame_timeline_active(), false, false);
}

static bool FramePollCpuReady(const CpuState *cpu, uint32_t entry) {
    return !(cpu != &g_cpu || !Lufia2DecompFramePollIsCounterPair(entry) ||
        !Lufia2DecompFramePollBatchSupported(entry) ||
        !cpu->m_flag || cpu->x_flag > 1u || cpu->emulation || cpu->D ||
        cpu->S < 0x1f00u || cpu->S > 0x1fffu ||
        cpu->PB != entry >> 16 || !cpu->ram || !g_snes ||
        g_snes->ram != cpu->ram || !g_snes->apu || !g_snes->dma ||
        g_snes->inNmi || g_snes->inIrq || g_snes->hIrqEnabled ||
        g_snes->vIrqEnabled ||
        g_snes->beamMasterLast != cpu->master_cycles ||
        g_snes->hPos >= 1364u || g_snes->vPos >= 262u ||
        snesrecomp_beam_hold_active() || !g_snes->cart);
}

static bool FramePollCartReady(const Cart *cart, const Dma *dma) {
    return !(cart->type != CART_LOROM || cart->superfx || cart->cx4 || cart->dsp1 ||
        cart->sdd1 || cart->sa1 || dma->dmaBusy || dma->dmaTimer);
}

static bool FramePollCounterMatches(const Cart *cart, const CpuState *cpu, uint32_t entry) {
    const uint32_t offset = (((entry >> 16) & 0x7fu) << 15) | (entry & 0x7fffu);
    return !(!cart->rom || offset >= cart->romSize || cart->romSize - offset < 4u ||
        cart->rom[offset] != 0xc5u || cart->rom[offset + 1u] != 0x40u ||
        cart->rom[offset + 2u] != 0xf0u || cart->rom[offset + 3u] != 0xfcu ||
        (uint8_t)cpu->A != cpu->ram[0x40u]);
}

#endif

static bool FramePollClockedEdges(CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_FRAME_POLL_BEAM_CLOCKS)
    if (!FramePollCpuReady(cpu, entry))
        return false;
    Cart *cart = g_snes->cart;
    if (!FramePollCartReady(cart, g_snes->dma))
        return false;
    if (!FramePollChannelsIdle(g_snes))
        return false;
    if (!FramePollCounterMatches(cart, cpu, entry))
        return false;
    const uint8_t *known = lufia2_frame_poll_idle_runtime.recorded_value(0x40u, cpu->ram[0x40u]);
    if (!known)
        return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    unsigned budget = *lufia2_frame_poll_idle_runtime.opcode_budget;
    if (budget > LUFIA2_FRAME_POLL_MAX_OPCODES) budget = LUFIA2_FRAME_POLL_MAX_OPCODES;
    const uint32_t reserve = (budget + 127u) & ~127u;
    _Static_assert(LUFIA2_FRAME_POLL_MAX_OPCODES <= 1024u, "review native poll clock bounds");
    if (phase >= 1364u || charged != cpu->master_cycles ||
        deadline <= cpu->master_cycles || deadline - cpu->master_cycles <= reserve)
        return false;
    const uint32_t compare_master =
        2u * cpu_region_speed(entry) + cpu_region_speed(0x40u);
    const uint32_t branch_master = 2u * cpu_region_speed(entry) + 6u;
    const uint32_t pair_master = compare_master + branch_master;
    unsigned pairs = budget / 2u;
    const uint64_t room = deadline - cpu->master_cycles - reserve;
    if ((uint64_t)pairs * pair_master > room)
        pairs = (uint32_t)room / pair_master;
    if (!pairs) return false;
    cpu->_flag_C = cpu->_flag_Z = 1u;
    cpu->_flag_N = 0u;
    cpu_mirrors_to_p(cpu);
    unsigned opcode = 0u;
    const unsigned opcodes = pairs * 2u;
    while (opcode < opcodes) {
        unsigned chunk = opcodes - opcode;
        /* Refresh and beam walks are split-invariant without IRQ/HDMA.
         * Reserve 128 clocks per 128 opcode slots. For at most 1024 slots,
         * raw clocks plus this reserve span fewer than 20 refresh periods;
         * their maximum 800 clocks fit within the 1024-clock reserve. */
        const uint32_t first_master = opcode & 1u ?
            branch_master : compare_master;
        /* Auto-pad's start-of-vblank latch occurs before the first walk. */
        if (g_snes->autoJoyRead && g_snes->vPos == 225u && !g_snes->hPos)
            chunk = 1u;
        if (FramePollApuFlushEdgesEnabled()) {
            const uint64_t threshold = lufia2_frame_poll_idle_runtime.apu_flush_threshold();
            const uint64_t need = threshold > *lufia2_frame_poll_idle_runtime.apu_pending_master ?
                threshold - *lufia2_frame_poll_idle_runtime.apu_pending_master : 0u;
            chunk = Lufia2DecompFramePollEdgeChunk(need, pair_master, first_master, chunk);
        }
        const unsigned compares = (chunk + ((opcode & 1u) ? 0u : 1u)) / 2u;
        const unsigned branches = chunk - compares;
        const bool last_compare = !((opcode + chunk - 1u) & 1u);
        cpu->open_bus = last_compare ? *known : 0xfcu;
        cart->cpuBusAddress = last_compare ? 0x40u : entry + 3u;
        *lufia2_frame_poll_idle_runtime.continuous_read_epoch += compares;
        Lufia2DecompNmiAccountCycles(cpu, chunk * 3u,
            compares * compare_master + branches * branch_master);
        opcode += chunk;
    }
    s_frame_return_idle_opcodes += opcodes;
    Lufia2DecompFrameReturnComplete(opcodes, 0u);
    interp_bridge_pre_opcode_redirect(entry);
    Lufia2NativeIdleAccepted(15);
    return true;
#else
    (void)cpu; (void)entry;
    return false;
#endif
}

bool Lufia2DecompFramePollTryIdle(CpuState *cpu, uint32_t entry) {
    /* A native, read-only counter kernel may cross a device edge only by
     * running the real clock handlers at the same original opcode boundary.
     * IRQ/HDMA/observer ownership remains excluded by its full certificate.
     * The diagnostic reference retains the old eventless/per-opcode path. */
#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS)
    if (!s_native_idle_reference_clock)
#endif
        if (FramePollClockedEdges(cpu, entry)) return true;
#if defined(LUFIA2_FRAME_POLL_BEAM_CLOCKS)
    if (!FramePollCpuReady(cpu, entry))
        return Lufia2NativeIdleDenied(Lufia2NativeIdleContextReason(cpu, entry));
    Cart *cart = g_snes->cart;
    if (!FramePollCartReady(cart, g_snes->dma))
        return Lufia2NativeIdleDenied(8);
    if (!FramePollChannelsIdle(g_snes))
        return Lufia2NativeIdleDenied(9);
    if (!FramePollCounterMatches(cart, cpu, entry))
        return Lufia2NativeIdleDenied(10);
    const uint8_t *known = lufia2_frame_poll_idle_runtime.recorded_value(0x40u, cpu->ram[0x40u]);
    if (!known)
        return Lufia2NativeIdleDenied(10);
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (phase >= 1364u || charged != cpu->master_cycles ||
        deadline <= cpu->master_cycles || deadline - cpu->master_cycles <= 128u)
        return Lufia2NativeIdleDenied(11);
    uint64_t room = 1364u - phase;
    const uint64_t beam_room = (g_snes->vPos < 225u && g_snes->hPos < 1024u
        ? 1024u : 1364u) - g_snes->hPos;
    if (beam_room < room) room = beam_room;
    const uint64_t deadline_room = deadline - cpu->master_cycles - 128u;
    if (deadline_room < room) room = deadline_room;
    uint64_t bulk_room = room;
    if (FramePollApuFlushEdgesEnabled()) {
        const uint64_t threshold = lufia2_frame_poll_idle_runtime.apu_flush_threshold();
        bulk_room = *lufia2_frame_poll_idle_runtime.apu_pending_master >= threshold ? 0u :
            threshold - *lufia2_frame_poll_idle_runtime.apu_pending_master;
        if (bulk_room > room) bulk_room = room;
    }
    const uint32_t pair_master = 4u * cpu_region_speed(entry) +
        cpu_region_speed(0x40u) + 6u;
    if (room <= pair_master) return Lufia2NativeIdleDenied(12);
    unsigned pairs = ((uint32_t)room - 1u) / pair_master;
    /* The dispatcher guarantees at least 16 remaining opcode slots. */
    if (pairs > 8u) pairs = 8u;
    const uint32_t master = pairs * pair_master;
    if (!snesrecomp_beam_eventless_step(g_snes->hPos, g_snes->vPos, master,
                                       true, false, g_snes->autoJoyRead))
        return Lufia2NativeIdleDenied(13);
    const unsigned bulk_pairs = bulk_room > pair_master ?
        (unsigned)((bulk_room - 1u) / pair_master) : 0u;
    if (pairs > bulk_pairs) {
        const uint32_t compare_master =
            2u * cpu_region_speed(entry) + cpu_region_speed(0x40u);
        const uint32_t branch_master = pair_master - compare_master;
        /* Preserve every original CMP/BEQ clock and APU-flush edge. The
         * observer-free, immutable LoROM/WRAM reads have only these final
         * latches at each opcode boundary. No SPC or DSP work is omitted. */
        cpu->_flag_C = cpu->_flag_Z = 1u;
        cpu->_flag_N = 0u;
        cpu_mirrors_to_p(cpu);
        unsigned opcode = 0u;
        const unsigned opcodes = pairs * 2u;
        while (opcode < opcodes) {
            unsigned chunk = opcodes - opcode;
            /* No beam/refresh edge is inside this certified interval.
             * End each aggregate at exactly the original opcode which
             * triggers an APU flush, with that opcode's bus/epoch latches.
             * Requery after a flush: transport backpressure may change the
             * host's flush threshold without changing guest execution. */
            if (FramePollApuFlushEdgesEnabled()) {
                const uint64_t threshold = lufia2_frame_poll_idle_runtime.apu_flush_threshold();
                const uint64_t need = threshold > *lufia2_frame_poll_idle_runtime.apu_pending_master ?
                    threshold - *lufia2_frame_poll_idle_runtime.apu_pending_master : 0u;
                const uint32_t first_master = opcode & 1u ?
                    branch_master : compare_master;
                chunk = Lufia2DecompFramePollEdgeChunk(need, pair_master, first_master, chunk);
            }
#if defined(LUFIA2_NATIVE_IDLE_DIAGNOSTICS)
            /* Diagnostic A/B: same jobs and binary, literal opcode clocks. */
            if (s_native_idle_reference_clock) chunk = 1u;
#endif
            const unsigned compares = (chunk + ((opcode & 1u) ? 0u : 1u)) / 2u;
            const unsigned branches = chunk - compares;
            const bool last_compare = !((opcode + chunk - 1u) & 1u);
            cpu->open_bus = last_compare ? *known : 0xfcu;
            cart->cpuBusAddress = last_compare ? 0x40u : entry + 3u;
            *lufia2_frame_poll_idle_runtime.continuous_read_epoch += compares;
            Lufia2DecompNmiAccountCycles(cpu, chunk * 3u,
                compares * compare_master + branches * branch_master);
            opcode += chunk;
        }
        s_frame_return_idle_opcodes += pairs * 2u;
        Lufia2DecompFrameReturnComplete(pairs * 2u, 0u);
        interp_bridge_pre_opcode_redirect(entry);
        Lufia2NativeIdleAccepted(15);
        return true;
    }
    /* One original pair supplies the exact final bus latches. Further reads
     * are the same immutable byte; preserve their continuous-read epochs. */
    (void)Lufia2DecompNmiReadByte(cpu, entry);
    (void)Lufia2DecompNmiReadByte(cpu, entry + 1u);
    (void)Lufia2DecompNmiReadByte(cpu, 0x40u);
    (void)Lufia2DecompNmiReadByte(cpu, entry + 2u);
    (void)Lufia2DecompNmiReadByte(cpu, entry + 3u);
    *lufia2_frame_poll_idle_runtime.continuous_read_epoch += pairs - 1u;
    cpu->_flag_C = cpu->_flag_Z = 1u;
    cpu->_flag_N = 0u;
    cpu_mirrors_to_p(cpu);
    Lufia2DecompNmiAccountCycles(cpu, pairs * 6u, master);
    s_frame_return_idle_opcodes += pairs * 2u;
    Lufia2DecompFrameReturnComplete(pairs * 2u, 0u);
    interp_bridge_pre_opcode_redirect(entry);
    Lufia2NativeIdleAccepted(14);
    return true;
#else
    (void)cpu; (void)entry;
    return false;
#endif
}
