#if defined(LUFIA2_HAVE_NATIVE_FADE_WAIT)
#include "lufia2/text_print_steps.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
#include "lufia2/system.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
#include "lufia2/field.h"
#endif
#include "native_wait.h"

#include <string.h>
#include "common_rtl.h"
#include "cpu_state_adapter.h"
#include "frame_returns.h"
#include "native_frame_poll_idle.h"
#include "native_wait_runtime.h"
#include "nmi_resume.h"
#include "rom_code_guard.h"
#include "runtime_timing.h"
#include "snes/interp_bridge.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

extern Snes *g_snes;
extern unsigned long long g_interp_bridge_steps;
extern uint64_t g_interp_bridge_write_epoch;
extern int g_interp_apu_driving;

static uint64_t s_native_wait_stats[LUFIA2_NATIVE_WAIT_STAT_COUNT];
#if defined(LUFIA2_NATIVE_WAIT_REFERENCE)
static bool s_native_wait_single_step;

void Lufia2NativeWaitSetSingleStep(bool enabled) {
    s_native_wait_single_step = enabled;
}
#else
enum { s_native_wait_single_step = 0 };
#endif

typedef enum NativeWaitKind {
    NATIVE_WAIT_RECOVERY_FADE,
    NATIVE_WAIT_COUNTER,
    NATIVE_WAIT_SCENE_BRIGHTNESS,
    NATIVE_WAIT_SCENE_FADE,
    NATIVE_WAIT_BATTLE_RETURN_FADE
} NativeWaitKind;

typedef struct NativeWait {
    uint32_t first_pc;
    uint32_t poll_pc;
    uint16_t address;
    uint8_t read_bytes;
    NativeWaitKind kind;
    Lufia2ExecutionResult (*step)(const Lufia2Memory *, Lufia2CpuState *, uint32_t);
} NativeWait;

static bool NativeWaitIsScene(const NativeWait *wait) {
    return wait->kind == NATIVE_WAIT_SCENE_BRIGHTNESS || wait->kind == NATIVE_WAIT_SCENE_FADE ||
        wait->kind == NATIVE_WAIT_BATTLE_RETURN_FADE;
}

#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
static Lufia2ExecutionResult NativeSceneWaitStep(
    const Lufia2Memory *memory, Lufia2CpuState *cpu, uint32_t pc) {
    uint32_t next;
    switch (pc) {
    case 0x8eb2c0u:
        next = cpu->negative ? pc + 2u : pc - 3u;
        break;
    case 0x838441u:
    case 0x8eb2e9u:
        next = cpu->zero ? pc + 2u : pc - 3u;
        break;
    case 0x83843eu: {
        const uint8_t value = memory->read_byte(memory->context, 0x7e0581u);
        cpu->accumulator = (uint16_t)((cpu->accumulator & 0xff00u) | value);
        cpu->negative = (value & 0x80u) != 0u;
        cpu->zero = value == 0u;
        next = pc + 3u;
        break;
    }
    default:
        /* The iteration only reads memory in LDA. Resume at the branch. */
        (void)Lufia2FieldTransitionPollIteration(memory, cpu, pc);
        next = pc + 3u;
        break;
    }
    return (Lufia2ExecutionResult){.flow = LUFIA2_EXECUTION_BOUNDARY, .pc = next};
}
#endif

static const NativeWait *NativeWaitAt(uint32_t pc) {
    static const NativeWait waits[] = {
#if defined(LUFIA2_HAVE_NATIVE_FADE_WAIT)
        {0x80a2f0u, 0x80a2f0u, 0x0581u, 3u, NATIVE_WAIT_RECOVERY_FADE, Lufia2TextRecoveryFadePollStep},
        {0x80a30au, 0x80a30au, 0x0581u, 3u, NATIVE_WAIT_RECOVERY_FADE, Lufia2TextRecoveryFadePollStep},
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_WAIT)
        {0x85ec94u, 0x85ec96u, 0x0040u, 2u, NATIVE_WAIT_COUNTER, Lufia2FrameWaitAdditionalStep},
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_WAITS)
        {0x83900cu, 0x83900eu, 0x0040u, 2u, NATIVE_WAIT_COUNTER, Lufia2FrameWaitCounterStep},
        {0x848d4du, 0x848d4fu, 0x0040u, 2u, NATIVE_WAIT_COUNTER, Lufia2FrameWaitCounterStep},
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
        {0x83843eu, 0x83843eu, 0x0581u, 3u, NATIVE_WAIT_BATTLE_RETURN_FADE, NativeSceneWaitStep},
        {0x8eb2bdu, 0x8eb2bdu, 0x0583u, 3u, NATIVE_WAIT_SCENE_BRIGHTNESS, NativeSceneWaitStep},
        {0x8eb2e6u, 0x8eb2e6u, 0x0581u, 3u, NATIVE_WAIT_SCENE_FADE, NativeSceneWaitStep},
#endif
    };
    for (unsigned i = 0u; i < sizeof waits / sizeof waits[0]; ++i) {
        const NativeWait *wait = &waits[i];
        if (pc == wait->first_pc || pc == wait->poll_pc ||
            pc == wait->poll_pc + wait->read_bytes)
            return wait;
    }
    return NULL;
}

#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
bool Lufia2NativeCounterWaitPc(uint32_t pc) {
    const NativeWait *wait = NativeWaitAt(pc);
    return wait && wait->kind == NATIVE_WAIT_COUNTER;
}
#endif

static bool NativeWaitAdmitted(const CpuState *cpu, uint32_t pc, const NativeWait *wait) {
    if (cpu != &g_cpu || !cpu->ram || !g_snes || g_snes->ram != cpu->ram ||
        !g_snes->cart || g_snes->cart->type != CART_LOROM || cpu->emulation ||
        !cpu->m_flag || cpu->PB != pc >> 16 || g_snes->inNmi ||
        g_snes->inIrq || lufia2_native_wait_runtime.admission_blocked())
        return false;
    if (wait->kind != NATIVE_WAIT_RECOVERY_FADE &&
        (lufia2_native_wait_runtime.trace_enabled() ||
         g_snes->cart->superfx || g_snes->cart->cx4 || g_snes->cart->sa1))
        return false;
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
    if (wait->kind == NATIVE_WAIT_COUNTER)
        return !cpu->D && Lufia2DecompFrameRangeAllows(wait->first_pc,
            wait->poll_pc + wait->read_bytes + 2u, Lufia2NativeCounterWaitHookOwned);
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
    if (NativeWaitIsScene(wait)) {
        const bool battle_fade = wait->kind == NATIVE_WAIT_BATTLE_RETURN_FADE;
        const uint8_t data_bank = battle_fade ? 0x7eu : 0x83u;
        if (battle_fade) {
            const uint8_t value = cpu->ram[wait->address];
            if (lufia2_native_wait_runtime.step_cap() <= 66 || pc != wait->poll_pc + wait->read_bytes ||
                (uint8_t)cpu->A != value ||
                cpu->_flag_N != ((value & 0x80u) != 0u) || cpu->_flag_Z != (value == 0u))
                return false;
        }
        return cpu->DB == data_bank && Lufia2DecompFrameRangeAllows(wait->first_pc,
            wait->poll_pc + wait->read_bytes + 2u, Lufia2NativeSceneWaitHookOwned);
    }
#endif
    return true;
}

static uint8_t NativeWaitRead(void *context, uint32_t address) {
    return Lufia2DecompNmiReadByte(context, address);
}

/* Bus order, cycles and post-opcode clock work match one interpreter step. */
static uint32_t NativeWaitOpcode(CpuState *cpu, uint32_t pc, const NativeWait *wait) {
    const bool branch = pc == wait->poll_pc + wait->read_bytes;
    const uint32_t bank = pc & 0xff0000u;
    /* The scheduler's opcode probe performs this extra untimed fetch. */
    if (wait->kind == NATIVE_WAIT_BATTLE_RETURN_FADE)
        (void)Lufia2DecompNmiReadByte(cpu, pc);
    NativeWaitBusTiming bus;
    lufia2_native_wait_runtime.begin_opcode(cpu, &bus);
    for (unsigned byte = 0u; byte < (branch ? 2u : wait->read_bytes); ++byte)
        (void)Lufia2DecompNmiReadByte(cpu, bank | (uint16_t)(pc + byte));
    const Lufia2Memory memory = {NativeWaitRead, NULL, cpu, NULL, NULL};
    Lufia2CpuState state = {0};
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = wait->step(&memory, &state, pc);
    cpu->A = state.accumulator;
    cpu->_flag_C = state.carry;
    cpu->_flag_N = state.negative;
    cpu->_flag_Z = state.zero;
    cpu_mirrors_to_p(cpu);
    const unsigned cycles = branch ? (result.pc == wait->poll_pc ? 3u : 2u) :
        wait->read_bytes + 1u;
    lufia2_native_wait_runtime.finish_opcode(cpu, &bus, cycles);
    ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_OPCODES];
    return result.pc;
}

/* With a stable poll value and no IRQ or HDMA, whole pairs can share clock
 * accounting. Chunks preserve the APU flush edges, and the padding leaves
 * real opcodes at the deadline. */
static unsigned NativeWaitBulk(CpuState *cpu, uint32_t pc, const NativeWait *wait) {
#if defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY) && !defined(SNES_COSIM) && \
    !defined(SNESRECOMP_INTERP_PROFILE) && \
    (!defined(SNESRECOMP_REVERSE_DEBUG) || !SNESRECOMP_REVERSE_DEBUG)
    if (pc != wait->poll_pc)
        return 0u;
    const bool counter = wait->kind == NATIVE_WAIT_COUNTER;
    const bool scene = NativeWaitIsScene(wait);
    const bool brightness = wait->kind == NATIVE_WAIT_SCENE_BRIGHTNESS;
    const uint32_t data = counter ? wait->address : (uint32_t)cpu->DB << 16 | wait->address;
    const uint8_t value = cpu->ram[wait->address];
    if ((counter && (uint8_t)cpu->A != value) ||
        (!counter && ((cpu->DB & 0x7fu) >= 0x40u || (brightness ? value & 0x80u : !value))))
        return 0u;
    if (!lufia2_frame_poll_idle_runtime.recorded_value(data, value))
        return 0u;
    Snes *snes = g_snes;
    Cart *cart = snes->cart;
    if (!snes->apu || !snes->dma || snes->hIrqEnabled || snes->vIrqEnabled ||
        snes->beamMasterLast != cpu->master_cycles || snes->hPos >= 1364u ||
        snes->vPos >= 262u || snesrecomp_beam_hold_active() ||
        snes->dma->dmaBusy || snes->dma->dmaTimer || !FramePollChannelsIdle(snes) ||
        (snes->autoJoyRead && snes->vPos == 225u && !snes->hPos) ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return 0u;
    if (counter) {
        const uint32_t offset = ((pc & 0x7f0000u) >> 1) | (pc & 0x7fffu);
        if (!cart->rom || offset >= cart->romSize || cart->romSize - offset < 4u ||
            Lufia2CodeByteDiffers(cart, offset, 0xc5u) || Lufia2CodeByteDiffers(cart, offset + 1u, 0x40u) ||
            Lufia2CodeByteDiffers(cart, offset + 2u, 0xf0u) || Lufia2CodeByteDiffers(cart, offset + 3u, 0xfcu))
            return 0u;
    }
    if (scene) {
        const uint32_t offset = ((pc & 0x7f0000u) >> 1) | (pc & 0x7fffu);
        if (!cart->rom || offset >= cart->romSize || cart->romSize - offset < 5u ||
            Lufia2CodeByteDiffers(cart, offset, 0xadu) || Lufia2CodeByteDiffers(cart, offset + 1u, (uint8_t)wait->address) ||
            Lufia2CodeByteDiffers(cart, offset + 2u, wait->address >> 8) ||
            Lufia2CodeByteDiffers(cart, offset + 3u, (brightness ? 0x10u : 0xd0u)) ||
            Lufia2CodeByteDiffers(cart, offset + 4u, 0xfbu))
            return 0u;
    }
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return 0u;
    const unsigned read_cycles = wait->read_bytes + 1u;
    const uint32_t read_master = wait->read_bytes * cpu_region_speed(pc) + cpu_region_speed(data);
    const uint32_t branch_pc = pc + wait->read_bytes;
    const uint32_t branch_master = 2u * cpu_region_speed(branch_pc) + 6u;
    const uint32_t pair_master = read_master + branch_master;
    const uint32_t padded = pair_master + (40u * pair_master + 1363u) / 1364u;
    const uint64_t room = Lufia2DecompFrameReturnDeadline() - cpu->master_cycles;
    if (room <= 256u + 2u * (uint64_t)padded)
        return 0u;
    uint64_t pairs = (room - 256u) / padded - 1u;
    if (pairs > 0x8000u)
        pairs = 0x8000u;
    if (*lufia2_frame_poll_idle_runtime.continuous_read_epoch > UINT64_MAX - pairs)
        return 0u;
    const unsigned opcodes = (unsigned)pairs * 2u;
    if (counter) {
        cpu->_flag_C = cpu->_flag_Z = 1u;
        cpu->_flag_N = 0u;
        cpu_mirrors_to_p(cpu);
    } else if (scene) {
        cpu->A = (uint16_t)((cpu->A & 0xff00u) | value);
        cpu->_flag_Z = value == 0u;
        cpu->_flag_N = (value & 0x80u) != 0u;
        cpu_mirrors_to_p(cpu);
    }
    unsigned done = 0u;
    while (done < opcodes) {
        unsigned chunk = opcodes - done;
        if (rtl_apu_extended_frame_timing() ||
            !interp_bridge_use_absolute_apu_timeline(rtl_apu_frame_timeline_active(),
                                                     false, false)) {
            const uint64_t threshold = lufia2_frame_poll_idle_runtime.apu_flush_threshold();
            const uint64_t need = threshold > *lufia2_frame_poll_idle_runtime.apu_pending_master ?
                threshold - *lufia2_frame_poll_idle_runtime.apu_pending_master : 0u;
            chunk = Lufia2DecompFramePollEdgeChunk(need, pair_master,
                (done & 1u) ? branch_master : read_master, chunk);
        }
        const unsigned reads = (chunk + ((done & 1u) ? 0u : 1u)) / 2u;
        const unsigned branches = chunk - reads;
        if (counter || scene) {
            const bool last_read = (done + chunk) & 1u;
            cpu->open_bus = last_read ? value : (uint8_t)(pc - (branch_pc + 2u));
            cart->cpuBusAddress = last_read ? data : branch_pc + 1u;
        }
        *lufia2_frame_poll_idle_runtime.continuous_read_epoch += reads;
        g_interp_bridge_steps += chunk;
        Lufia2DecompNmiAccountCycles(cpu, reads * read_cycles + branches * 3u,
            (uint64_t)reads * read_master + (uint64_t)branches * branch_master);
        done += chunk;
    }
    s_native_wait_stats[LUFIA2_NATIVE_WAIT_OPCODES] += opcodes;
    ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_BULKS];
    return opcodes;
#else
    (void)cpu;
    (void)pc;
    (void)wait;
    return 0u;
#endif
}

/* Runs until the wait ends or the loop's own run boundary is reached. The
 * first opcode of a run is exempt from the IRQ boundary, as in the loop. */
static uint32_t NativeWaitRun(CpuState *cpu, uint32_t pc, const NativeWait *wait,
                              bool first_checked, unsigned *opcodes, unsigned *last_progress,
                              bool *stopped) {
    const uint32_t exit = wait->poll_pc + wait->read_bytes + 2u;
    const bool battle_fade = wait->kind == NATIVE_WAIT_BATTLE_RETURN_FADE;
    const uint64_t writes = g_interp_bridge_write_epoch;
    const uint64_t reads = *lufia2_frame_poll_idle_runtime.continuous_read_epoch;
    *stopped = false;
    for (;;) {
        if ((first_checked || *opcodes) &&
            (cpu->master_cycles >= Lufia2DecompFrameReturnDeadline() ||
             (*opcodes && g_snes->inIrq && !cpu->_flag_I))) {
            *stopped = true;
            return pc;
        }
        if (pc == exit)
            return pc;
        /* The stable fade poll reaches the scheduler's repeated-state
         * boundary after 33 complete pairs. */
        if (battle_fade && *opcodes == 66u && pc == exit - 2u &&
            !*last_progress && writes == g_interp_bridge_write_epoch &&
            reads == *lufia2_frame_poll_idle_runtime.continuous_read_epoch) {
            lufia2_native_wait_runtime.yield_quiescent();
            *stopped = true;
            return pc;
        }
        first_checked = false;
        const unsigned bulk = s_native_wait_single_step ? 0u : NativeWaitBulk(cpu, pc, wait);
        if (bulk) {
            *opcodes += bulk;
            continue;
        }
        const uint64_t before = *lufia2_native_wait_runtime.dynamic_progress_epoch;
        pc = NativeWaitOpcode(cpu, pc, wait);
        ++*opcodes;
        if (*lufia2_native_wait_runtime.dynamic_progress_epoch != before) {
            *last_progress = *opcodes;
            if (wait->kind != NATIVE_WAIT_RECOVERY_FADE)
                lufia2_native_wait_runtime.flush_apu(cpu);
        }
    }
}

bool Lufia2NativeWaitTryHook(CpuState *cpu, uint32_t pc) {
    const NativeWait *wait = NativeWaitAt(pc);
    if (!wait || !NativeWaitAdmitted(cpu, pc, wait) || !lufia2_native_wait_runtime.hook_window_ready()) {
        ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_REFUSED];
        return false;
    }
    ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_HOOK_ENTRIES];
    unsigned opcodes = 0u, last_progress = 0u;
    bool stopped;
    const uint32_t next = NativeWaitRun(cpu, pc, wait, false, &opcodes, &last_progress, &stopped);
    ++s_native_wait_stats[stopped ? LUFIA2_NATIVE_WAIT_STOPS : LUFIA2_NATIVE_WAIT_COMPLETIONS];
    Lufia2DecompFrameReturnCompleteSpan(opcodes, last_progress);
    interp_bridge_pre_opcode_redirect(next);
    return true;
}

#if defined(LUFIA2_HAVE_NATIVE_FADE_WAIT)
void Lufia2NativeFadeWaitHook(CpuState *cpu, uint32_t pc) {
    Lufia2NativeWaitTryHook(cpu, pc);
}
#endif

int Lufia2NativeWaitResume(CpuState *cpu, uint32_t pc, uint32_t *next) {
    *next = pc;
    const NativeWait *wait = NativeWaitAt(pc);
    if (!wait)
        return LUFIA2_NATIVE_WAIT_NOT_OWNED;
    if (!NativeWaitAdmitted(cpu, pc, wait) || !lufia2_native_wait_runtime.resume_ready()) {
        ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_REFUSED];
        return LUFIA2_NATIVE_WAIT_NOT_OWNED;
    }
    ++s_native_wait_stats[LUFIA2_NATIVE_WAIT_RESUMES];
    const int saved_apu_driving = g_interp_apu_driving;
    g_interp_apu_driving = 1;
    unsigned opcodes = 0u, last_progress = 0u;
    bool stopped;
    *next = NativeWaitRun(cpu, pc, wait, true, &opcodes, &last_progress, &stopped);
    if (stopped) {
        lufia2_native_wait_runtime.resume_stopped(cpu, *next);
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
