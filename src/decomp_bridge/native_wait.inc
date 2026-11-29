/* Native fade waits at $80:A2F0 and $80:A30A (party recovery). The guest PC,
 * registers and stack fully describe a paused wait, so a saved state resumes
 * here without extra data. Stepped opcodes use the interpreter's own bus and
 * clock accounting. */
#include "lufia2/text_print_steps.h"
#include "decomp_bridge/native_wait.h"

static uint64_t s_native_wait_stats[LUFIA2_NATIVE_WAIT_STAT_COUNT];
#if defined(LUFIA2_NATIVE_WAIT_REFERENCE)
static bool s_native_wait_single_step;

void Lufia2NativeWaitSetSingleStep(bool enabled) {
    s_native_wait_single_step = enabled;
}
#else
enum { s_native_wait_single_step = 0 };
#endif

static bool NativeFadeWaitPc(uint32_t pc) {
    switch (pc & 0xffffffu) {
    case 0x80a2f0u: case 0x80a2f3u: case 0x80a30au: case 0x80a30du:
        return true;
    default:
        return false;
    }
}

static bool NativeFadeWaitAdmitted(const CpuState *cpu, uint32_t pc) {
    return NativeFadeWaitPc(pc) && cpu == &g_cpu && cpu->ram && g_snes &&
        g_snes->ram == cpu->ram && g_snes->cart && g_snes->cart->type == CART_LOROM &&
        !cpu->emulation && cpu->m_flag && cpu->PB == 0x80u &&
        !g_snes->inNmi && !g_snes->inIrq && !s_interp_bus_timing_active &&
        s_lle_master_deadline && !Lufia2NativeObserversActive();
}

static uint8_t NativeFadeWaitRead(void *context, uint32_t address) {
    return bridge_bus_read(context, address);
}

static void NativeFadeWaitLoad(const CpuState *cpu, Lufia2CpuState *state) {
    memset(state, 0, sizeof *state);
    state->accumulator = cpu->A;
    state->x = cpu->X;
    state->y = cpu->Y;
    state->stack = cpu->S;
    state->direct_page = cpu->D;
    state->data_bank = cpu->DB;
    state->program_bank = cpu->PB;
    state->carry = cpu->_flag_C;
    state->negative = cpu->_flag_N;
    state->zero = cpu->_flag_Z;
    state->accumulator_is_8_bit = cpu->m_flag;
    state->index_is_8_bit = cpu->x_flag;
    state->overflow = cpu->_flag_V;
    state->decimal = cpu->_flag_D;
    state->irq_disable = cpu->_flag_I;
}

/* Bus order, cycles and post-opcode clock work match one interpreter step. */
static uint32_t NativeFadeWaitOpcode(CpuState *cpu, uint32_t pc) {
    const bool load = pc == 0x80a2f0u || pc == 0x80a30au;
    const uint32_t bank = pc & 0xff0000u;
    const uint64_t saved_bus_master = s_interp_bus_master;
    const unsigned saved_bus_cycles = s_interp_bus_cycles;
    s_interp_bus_master = 0;
    s_interp_bus_cycles = 0;
    s_interp_bus_timing_active = 1;
    cpu->coprocessor_master_cycles = cpu->master_cycles;
    for (unsigned byte = 0u; byte < (load ? 3u : 2u); ++byte)
        (void)bridge_bus_read(cpu, bank | (uint16_t)(pc + byte));
    const Lufia2Memory memory = {NativeFadeWaitRead, NULL, cpu, NULL, NULL};
    Lufia2CpuState state;
    NativeFadeWaitLoad(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2TextRecoveryFadePollStep(&memory, &state, pc);
    cpu->A = state.accumulator;
    cpu->_flag_N = state.negative;
    cpu->_flag_Z = state.zero;
    cpu_mirrors_to_p(cpu);
    const unsigned cycles = load ? 4u : (result.pc == pc - 3u ? 3u : 2u);
    s_interp_bus_timing_active = 0;
    const unsigned internal = cycles > s_interp_bus_cycles ? cycles - s_interp_bus_cycles : 0u;
    const uint64_t master = s_interp_bus_master + (uint64_t)internal * 6u;
    /* The native continuations this replaces leave the bus tally untouched. */
    s_interp_bus_master = saved_bus_master;
    s_interp_bus_cycles = saved_bus_cycles;
    g_interp_bridge_steps++;
    Lufia2DecompNmiAccountCycles(cpu, cycles, master);
    ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_OPCODES];
    return result.pc;
}

/* Pairs that reread an unchanged non-zero $0581 cannot change the guest
 * outside the clock, so they are accounted in bulk. The certificate matches
 * the frame-counter poll; chunks end at the original APU flush opcode, and
 * the padding keeps at least one real opcode before the run boundary. */
static unsigned NativeFadeWaitBulk(CpuState *cpu, uint32_t pc) {
#if defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && \
    (!defined(SNESRECOMP_REVERSE_DEBUG) || !SNESRECOMP_REVERSE_DEBUG)
    if (pc != 0x80a2f0u && pc != 0x80a30au)
        return 0u;
    const uint32_t data = (uint32_t)cpu->DB << 16 | 0x0581u;
    const uint8_t value = cpu->ram[0x0581u];
    if ((cpu->DB & 0x7fu) >= 0x40u || !value)
        return 0u;
    const BridgeDynamicValue *known =
        &s_bridge_dynamic_values[(data ^ (data >> 8) ^ (data >> 16)) & 63u];
    if (!known->valid || known->address != data || known->value != value)
        return 0u;
    Snes *snes = g_snes;
    const Cart *cart = snes->cart;
    if (!snes->apu || !snes->dma || snes->hIrqEnabled || snes->vIrqEnabled ||
        snes->beamMasterLast != cpu->master_cycles || snes->hPos >= 1364u ||
        snes->vPos >= 262u || snesrecomp_beam_hold_active() ||
        snes->dma->dmaBusy || snes->dma->dmaTimer || !FramePollChannelsIdle(snes) ||
        (snes->autoJoyRead && snes->vPos == 225u && !snes->hPos) ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return 0u;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return 0u;
    const uint32_t load_master = 3u * cpu_region_speed(pc) + cpu_region_speed(data);
    const uint32_t branch_master = 2u * cpu_region_speed(pc + 3u) + 6u;
    const uint32_t pair_master = load_master + branch_master;
    const uint32_t padded = pair_master + (40u * pair_master + 1363u) / 1364u;
    const uint64_t room = s_lle_master_deadline - cpu->master_cycles;
    if (room <= 256u + 2u * (uint64_t)padded)
        return 0u;
    uint64_t pairs = (room - 256u) / padded - 1u;
    if (pairs > 0x8000u)
        pairs = 0x8000u;
    if (s_interp_continuous_read_epoch > UINT64_MAX - pairs)
        return 0u;
    const unsigned opcodes = (unsigned)pairs * 2u;
    unsigned done = 0u;
    while (done < opcodes) {
        unsigned chunk = opcodes - done;
        if (rtl_apu_extended_frame_timing() ||
            !interp_bridge_use_absolute_apu_timeline(rtl_apu_frame_timeline_active(),
                                                     false, false)) {
            const uint64_t threshold = bridge_bounce_flush_thresh();
            const uint64_t need = threshold > s_apu_pending_master ?
                threshold - s_apu_pending_master : 0u;
            chunk = Lufia2DecompFramePollEdgeChunk(need, pair_master,
                (done & 1u) ? branch_master : load_master, chunk);
        }
        const unsigned loads = (chunk + ((done & 1u) ? 0u : 1u)) / 2u;
        const unsigned branches = chunk - loads;
        s_interp_continuous_read_epoch += loads;
        g_interp_bridge_steps += chunk;
        Lufia2DecompNmiAccountCycles(cpu, loads * 4u + branches * 3u,
            (uint64_t)loads * load_master + (uint64_t)branches * branch_master);
        done += chunk;
    }
    s_native_wait_stats[LUFIA2_NATIVE_WAIT_OPCODES] += opcodes;
    ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_BULKS];
    return opcodes;
#else
    (void)cpu;
    (void)pc;
    return 0u;
#endif
}

/* Runs until the wait ends or the loop's own run boundary is reached. The
 * first opcode of a run is exempt from the IRQ boundary, as in the loop. */
static uint32_t NativeFadeWaitRun(CpuState *cpu, uint32_t pc, bool first_checked,
                                  unsigned *opcodes, bool *stopped) {
    *stopped = false;
    while (NativeFadeWaitPc(pc)) {
        if (first_checked || *opcodes) {
            if (cpu->master_cycles >= s_lle_master_deadline ||
                (*opcodes && g_snes->inIrq && !cpu->_flag_I)) {
                *stopped = true;
                return pc;
            }
        }
        first_checked = false;
        const unsigned bulk = s_native_wait_single_step ? 0u : NativeFadeWaitBulk(cpu, pc);
        if (bulk) {
            *opcodes += bulk;
            continue;
        }
        pc = NativeFadeWaitOpcode(cpu, pc);
        ++*opcodes;
    }
    return pc;
}

void Lufia2NativeFadeWaitHook(CpuState *cpu, uint32_t pc) {
    if (!NativeFadeWaitAdmitted(cpu, pc) || s_interp_bridge_depth != 1 ||
        s_interp_bounce_owner_depth != 0 || !s_frame_return_auto_quiescent ||
        s_frame_return_interrupt_blocked) {
        ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_REFUSED];
        return;
    }
    ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_HOOK_ENTRIES];
    unsigned opcodes = 0u;
    bool stopped;
    const uint32_t next = NativeFadeWaitRun(cpu, pc, false, &opcodes, &stopped);
    ++s_native_wait_stats[stopped ? LUFIA2_NATIVE_WAIT_STOPS : LUFIA2_NATIVE_WAIT_COMPLETIONS];
    Lufia2DecompFrameReturnComplete(opcodes, 0u);
    interp_bridge_pre_opcode_redirect(next);
}

int Lufia2NativeFadeWaitResume(CpuState *cpu, uint32_t pc, uint32_t *next) {
    *next = pc;
    if (!NativeFadeWaitPc(pc))
        return LUFIA2_NATIVE_WAIT_NOT_OWNED;
    if (!NativeFadeWaitAdmitted(cpu, pc) || s_interp_bridge_depth != 0) {
        ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_REFUSED];
        return LUFIA2_NATIVE_WAIT_NOT_OWNED;
    }
    ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_RESUMES];
    const int saved_apu_driving = g_interp_apu_driving;
    g_interp_apu_driving = 1;
    unsigned opcodes = 0u;
    bool stopped;
    *next = NativeFadeWaitRun(cpu, pc, true, &opcodes, &stopped);
    if (stopped) {
        s_lle_resume_pc24 = *next;
        bridge_apu_flush(cpu);
        ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_STOPS];
    } else {
        ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_COMPLETIONS];
    }
    g_interp_apu_driving = saved_apu_driving;
    return stopped ? LUFIA2_NATIVE_WAIT_STOPPED : LUFIA2_NATIVE_WAIT_COMPLETED;
}

void Lufia2NativeWaitStats(uint64_t out[LUFIA2_NATIVE_WAIT_STAT_COUNT]) {
    memcpy(out, s_native_wait_stats, sizeof s_native_wait_stats);
}
