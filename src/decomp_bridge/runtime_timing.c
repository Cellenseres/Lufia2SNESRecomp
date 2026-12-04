#include "runtime_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "cpu_state_adapter.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"

extern Snes *g_snes;

bool Lufia2BridgeHdmaMayTransfer(void) {
    const Dma *dma = g_snes ? g_snes->dma : NULL;
    if (!dma || dma->hdmaPendingInit)
        return true;
    for (unsigned channel = 0u; channel < 8u; ++channel)
        if (dma->channel[channel].hdmaActive)
            return true;
    return false;
}

bool Lufia2RuntimeTimingWindowSupported(const CpuState *cpu, uint32_t entry, unsigned stack_limit,
                                        unsigned budget) {
    if (!g_snes || !g_snes->apu || !budget)
        return false;
    if (!Lufia2RuntimeRefreshAligned(cpu))
        return false;
    const bool beam_hdma =
        !g_snes->hdmaBeamOff && g_snes->vPos < 225u && Lufia2BridgeHdmaMayTransfer();
    const unsigned fence = beam_hdma ? LUFIA2_HDMA_START_POSITION : LUFIA2_SCANLINE_CLOCKS;
    if (budget >= fence)
        return false;
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit, true, fence - budget - 1u,
                                                budget);
}

bool Lufia2RuntimeSingleOpcodeSupported(const CpuState *cpu, uint32_t entry, unsigned budget,
                                        bool allow_active_scanline) {
    if (Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu, budget))
        return true;
    if (!g_snes || !g_snes->apu || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget)
        return false;
    if (!g_snes->hdmaBeamOff && (!allow_active_scanline || Lufia2BridgeHdmaMayTransfer()))
        return false;
    if (!Lufia2RuntimeRefreshAligned(cpu))
        return false;
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true,
                                                LUFIA2_SCANLINE_CLOCKS - 1u, 1u);
}

#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLL_RUNS) || defined(LUFIA2_HAVE_NATIVE_FRAME_POLL_RUNS)
typedef struct ActorPollRun {
    Lufia2TimedBus bus;
    Lufia2TimedOpcode poll;
    Lufia2TimedOpcode branch;
    uint32_t entry;
    bool opcode_fetch;
} ActorPollRun;

bool Lufia2RuntimePollRunSupported(const CpuState *cpu, uint32_t entry, unsigned last_position) {
    if (!g_snes || !g_snes->apu ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true, last_position, 128u))
        return false;
    if (last_position > 1240u && g_snes->hPos > 1240u) {
        uint64_t phase, charged;
        snes_refresh_state_get(&phase, &charged);
        if (cpu != &g_cpu || g_snes->vPos >= 262u || phase >= LUFIA2_SCANLINE_CLOCKS ||
            charged != cpu->master_cycles)
            return false;
    }
    if (!g_snes->hdmaBeamOff && g_snes->vPos < 225u && g_snes->hPos >= 896u &&
        Lufia2BridgeHdmaMayTransfer())
        return false;
    return true;
}

static void PollRunCheckpoint(void *context, Lufia2CpuState *state, uint32_t pc) {
    ActorPollRun *run = context;
    Lufia2TimedBus *bus = &run->bus;
    Lufia2TimedBusFinish(bus, pc);
    /* The admitted read/branch iteration changes semantic registers only
     * between its poll and branch checkpoints. At entry they were just loaded
     * or retired at the preceding branch; clock accounting changes no flags. */
    if (pc != run->entry || !bus->count)
        Lufia2BridgeStoreCpuState(bus->cpu, state);
    const Lufia2TimedOpcode *op = pc == run->entry ? &run->poll : &run->branch;
    bus->opcode = op;
    bus->word_start = op == &run->poll && !state->accumulator_is_8_bit ? op->fetched : 0u;
    bus->word_bank_wrap = false;
    bus->master = 0u;
    bus->transfers = 0u;
    bus->progress = false;
    bus->cycles = op->cycles;
    Lufia2TimedBusFetch(bus, pc, op->fetched, run->opcode_fetch);
}

bool Lufia2RuntimePollRun(CpuState *cpu, uint32_t entry, Lufia2PollIteration iteration,
                          unsigned fetched, bool opcode_fetch,
                          bool (*owned)(uint32_t, InterpPreOpcodeHook), unsigned last_position) {
    if (!Lufia2RuntimePollRunSupported(cpu, entry, last_position) ||
        (owned && !Lufia2DecompFrameRangeAllows(entry, entry + fetched + 2u, owned)))
        return false;
    ActorPollRun run = {0};
    run.entry = entry;
    run.opcode_fetch = opcode_fetch;
    run.bus.cpu = cpu;
    run.poll = (Lufia2TimedOpcode){(uint16_t)entry,
                                   (uint8_t)fetched,
                                   (uint8_t)(fetched + (cpu->m_flag ? 1u : 2u)),
                                   0u,
                                   0u,
                                   0u};
    run.branch = (Lufia2TimedOpcode){(uint16_t)(entry + fetched), 2u, 2u, 0u, 0u, 1u};
    const Lufia2Memory memory = {Lufia2TimedBusRead, NULL, &run.bus, PollRunCheckpoint, &run};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    uint32_t next = entry;
    do {
        const Lufia2ExecutionResult result = iteration(&memory, &state, entry);
        if (result.flow != LUFIA2_EXECUTION_BOUNDARY || !run.bus.opcode)
            break;
        Lufia2TimedBusFinish(&run.bus, result.pc);
        next = result.pc;
        /* The branch checkpoint already published these exact registers;
         * the semantic branch/return and its clock retirement do not edit them. */
    } while (next == entry && run.bus.count < 16u &&
             Lufia2RuntimePollRunSupported(cpu, entry, last_position));
    if (!run.bus.count)
        return false;
    Lufia2DecompFrameReturnComplete(run.bus.count, run.bus.progress_mask);
    interp_bridge_pre_opcode_redirect(next);
    return true;
}
#endif
#endif
