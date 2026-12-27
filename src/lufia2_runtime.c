#if defined(LUFIA2_ENABLE_NATIVE_WAIT) || defined(LUFIA2_ENABLE_FRAME_WAIT_FASTFORWARD) || \
    defined(LUFIA2_ENABLE_ACTOR_EARLY_RETURN)
#include "patches/native_patches.h"
#endif
/* Lufia II frame and interrupt adapter. */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "lufia2_runtime.h"
#ifdef LUFIA2_HAVE_ACHIEVEMENTS
#include "achievements/client.h"
#endif
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "cpu_state.h"
#include "snes/snes.h"
#include "snes/ppu.h"
#include "snes/dma.h"
#include "snes/apu.h"
#include "snes/interp_bridge.h"
#if defined(LUFIA2_HAVE_NATIVE_SCHEDULER)
#include "decomp_bridge/native_scheduler.h"
#endif
#include "lufia2_msu_driver.h"
#if defined(LUFIA2_ENABLE_NATIVE_SPC)
#include "lufia2_spc_native.h"
#endif
#include "lufia2_log.h"
#if defined(LUFIA2_HAVE_APU_CLOCK_STATE)
#include "lufia2_apu_clock_state.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTINUATIONS)
#include "decomp_bridge/nmi_resume.h"
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "decomp_bridge/frame_returns.h"
#if defined(LUFIA2_HAVE_NATIVE_FADE_WAIT) || defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) || \
    defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
#include "decomp_bridge/native_wait.h"
#endif
#endif

/* Generated interrupt vectors. */
enum {
    LUFIA2_RESET_PC = 0x008000u,
    LUFIA2_NMI_PC   = 0x00862Du,
    LUFIA2_IRQ_PC   = 0x0086C0u,
};

/* Runner frame duration. */
#define LUFIA2_MASTER_CLOCKS_PER_FRAME 357368ull

extern uint8 g_ram[0x20000];
extern Ppu *g_ppu;
extern Dma *g_dma;
extern uint8 g_snesrecomp_last_hdmaen;
extern Snes *g_snes;
extern int snes_frame_counter;
extern bool g_fail;
extern void RtlApuLock(void);
extern void RtlApuUnlock(void);

static bool s_started;
static Lufia2NmiVideoObserver *s_nmi_video_observer;
static uint32_t s_resume_pc = LUFIA2_RESET_PC;
static bool s_last_boundary_was_wai;
static uint64_t s_boundaries;
static uint64_t s_nmis;
static uint64_t s_irqs;
static uint8_t s_line_regs[225][PPU_SAVESTATE_REGS_SIZE];
static uint16_t s_line_cgram[225][SNES_PPU_CGRAM_ENTRIES];
static bool s_line_regs_valid;
static uint32_t s_raster_memory_flags;
static bool s_loaded_execution_valid;
static bool s_loaded_msu_valid;

/* The common PPU snapshot omits the port latches used by later MMIO. */
typedef struct Lufia2PpuPortState {
    uint32_t magic;
    uint32_t version;
    int32_t mode7_start_x, mode7_start_y;
    uint16_t vram_pointer, vram_read_buffer;
    uint16_t h_count, v_count;
    uint8_t vram_increment_on_high, vram_remap_mode, vram_increment;
    uint8_t cgram_pointer, cgram_second_write, cgram_buffer;
    uint8_t scroll_previous, scroll_previous2, mode7_previous, mosaic_start_line;
    uint8_t h_count_second, v_count_second, counters_latched;
    uint8_t even_frame, frame_overscan, frame_interlace, time_over, range_over;
    uint8_t reserved[6];
} Lufia2PpuPortState;

_Static_assert(sizeof(Lufia2PpuPortState) == 48u, "PPU port state layout changed");

static Lufia2PpuPortState s_loaded_ppu_ports;
static bool s_loaded_ppu_ports_present;

enum { LUFIA2_PPU_PORT_MAGIC = 0x4c325050u, LUFIA2_PPU_PORT_VERSION = 1u };

static void Lufia2SavePpuPorts(SaveLoadInfo *sli) {
    const Ppu *ppu = g_ppu;
    Lufia2PpuPortState state = {
        .magic = LUFIA2_PPU_PORT_MAGIC,
        .version = LUFIA2_PPU_PORT_VERSION,
        .mode7_start_x = ppu->m7startX, .mode7_start_y = ppu->m7startY,
        .vram_pointer = ppu->vramPointer, .vram_read_buffer = ppu->vramReadBuffer,
        .h_count = ppu->hCount, .v_count = ppu->vCount,
        .vram_increment_on_high = ppu->vramIncrementOnHigh,
        .vram_remap_mode = ppu->vramRemapMode, .vram_increment = ppu->vramIncrement,
        .cgram_pointer = ppu->cgramPointer, .cgram_second_write = ppu->cgramSecondWrite,
        .cgram_buffer = ppu->cgramBuffer,
        .scroll_previous = ppu->scrollPrev, .scroll_previous2 = ppu->scrollPrev2,
        .mode7_previous = ppu->m7prev, .mosaic_start_line = ppu->mosaicStartLine,
        .h_count_second = ppu->hCountSecond, .v_count_second = ppu->vCountSecond,
        .counters_latched = ppu->countersLatched,
        .even_frame = ppu->evenFrame, .frame_overscan = ppu->frameOverscan,
        .frame_interlace = ppu->frameInterlace,
        .time_over = ppu->timeOver, .range_over = ppu->rangeOver
    };
    sli->func(sli, &state, sizeof(state));
}

static bool Lufia2LoadPpuPorts(SaveLoadInfo *sli) {
    uint32_t magic;
    Lufia2PpuPortState state;
    s_loaded_ppu_ports_present = false;
    if (!sli->peek)
        return false;
    if (!sli->peek(sli, 0, &magic, sizeof(magic)) || magic != LUFIA2_PPU_PORT_MAGIC)
        return true;
    if (!sli->peek(sli, 0, &state, sizeof(state)) ||
        state.version != LUFIA2_PPU_PORT_VERSION || state.vram_remap_mode > 3u ||
        (state.vram_increment != 1u && state.vram_increment != 32u && state.vram_increment != 128u) ||
        state.vram_increment_on_high > 1u || state.cgram_second_write > 1u ||
        state.h_count_second > 1u || state.v_count_second > 1u || state.counters_latched > 1u ||
        state.even_frame > 1u || state.frame_overscan > 1u || state.frame_interlace > 1u ||
        state.time_over > 1u || state.range_over > 1u)
        return false;
    for (size_t i = 0; i < sizeof(state.reserved); ++i)
        if (state.reserved[i])
            return false;
    sli->func(sli, &state, sizeof(state));
    s_loaded_ppu_ports = state;
    s_loaded_ppu_ports_present = true;
    return true;
}

static void Lufia2ApplyPpuPorts(void) {
    if (s_loaded_ppu_ports_present) {
        const Lufia2PpuPortState *state = &s_loaded_ppu_ports;
        Ppu *ppu = g_ppu;
        ppu->m7startX = state->mode7_start_x;
        ppu->m7startY = state->mode7_start_y;
        ppu->vramPointer = state->vram_pointer;
        ppu->vramReadBuffer = state->vram_read_buffer;
        ppu->hCount = state->h_count;
        ppu->vCount = state->v_count;
        ppu->vramIncrementOnHigh = state->vram_increment_on_high;
        ppu->vramRemapMode = state->vram_remap_mode;
        ppu->vramIncrement = state->vram_increment;
        ppu->cgramPointer = state->cgram_pointer;
        ppu->cgramSecondWrite = state->cgram_second_write;
        ppu->cgramBuffer = state->cgram_buffer;
        ppu->scrollPrev = state->scroll_previous;
        ppu->scrollPrev2 = state->scroll_previous2;
        ppu->m7prev = state->mode7_previous;
        ppu->mosaicStartLine = state->mosaic_start_line;
        ppu->hCountSecond = state->h_count_second;
        ppu->vCountSecond = state->v_count_second;
        ppu->countersLatched = state->counters_latched;
        ppu->evenFrame = state->even_frame;
        ppu->frameOverscan = state->frame_overscan;
        ppu->frameInterlace = state->frame_interlace;
        ppu->timeOver = state->time_over;
        ppu->rangeOver = state->range_over;
    }
    s_loaded_ppu_ports_present = false;
}

void Lufia2ResetRuntime(void) {
    s_started = false;
    s_resume_pc = LUFIA2_RESET_PC;
    s_last_boundary_was_wai = false;
    s_boundaries = 0;
    s_nmis = 0;
    s_irqs = 0;
    s_line_regs_valid = false;
    s_raster_memory_flags = 0;
    s_loaded_execution_valid = false;
    s_loaded_msu_valid = false;
    s_loaded_ppu_ports_present = false;
}

static void Lufia2BeginAudioClock(void) {
    RtlApuLock();
    Apu *apu = g_snes->apu;
    if (!apu->portTimeValid) {
        /* Fresh guest time starts before any port writes. */
        apu->portGuestAnchor = 0;
        apu->portTargetAnchor = apu->portClock;
        apu->portLastGuest = 0;
        apu->portLastTarget = apu->portClock;
        apu->portTimeValid = true;
    }
    RtlApuUnlock();
}

void Lufia2SetNmiVideoObserver(Lufia2NmiVideoObserver *observer) {
    s_nmi_video_observer = observer;
}

typedef struct Lufia2MovieMarkState {
    uint32_t magic;
    uint32_t version;
    Lufia2MovieMark mark;
} Lufia2MovieMarkState;

_Static_assert(sizeof(Lufia2MovieMarkState) == 24u, "movie mark layout changed");

enum { LUFIA2_MOVIE_MARK_MAGIC = 0x4c324d56u, LUFIA2_MOVIE_MARK_VERSION = 1u };

static Lufia2MovieMark s_movie_mark;
static Lufia2MovieMark s_loaded_movie_mark;

void Lufia2SetMovieMark(Lufia2MovieMark mark) {
    s_movie_mark = mark;
}

Lufia2MovieMark Lufia2LoadedMovieMark(void) {
    return s_loaded_movie_mark;
}

static void Lufia2SaveMovieMark(SaveLoadInfo *sli) {
    Lufia2MovieMarkState state = {
        LUFIA2_MOVIE_MARK_MAGIC, LUFIA2_MOVIE_MARK_VERSION, s_movie_mark
    };
    sli->func(sli, &state, sizeof(state));
}

static void Lufia2LoadMovieMark(SaveLoadInfo *sli) {
    Lufia2MovieMarkState state;
    s_loaded_movie_mark = (Lufia2MovieMark){0};
    if (!sli->peek || !sli->peek(sli, 0, &state, sizeof(state)) ||
        state.magic != LUFIA2_MOVIE_MARK_MAGIC ||
        state.version != LUFIA2_MOVIE_MARK_VERSION)
        return;
    sli->func(sli, &state, sizeof(state));
    s_loaded_movie_mark = state.mark;
}

void Lufia2SaveExecutionState(SaveLoadInfo *sli) {
    RtlSaveExecutionState(sli);
    Lufia2MsuSaveState(sli);
#if defined(LUFIA2_ENABLE_NATIVE_SPC)
    Lufia2SpcNativeSaveState(sli, g_snes->apu);
#endif
#if defined(LUFIA2_HAVE_APU_CLOCK_STATE)
    Lufia2ApuClockSaveState(sli);
#endif
    Lufia2SavePpuPorts(sli);
    Lufia2SaveMovieMark(sli);
#ifdef LUFIA2_HAVE_ACHIEVEMENTS
    Lufia2AchievementsSave(sli);
#endif
}

void Lufia2LoadExecutionState(SaveLoadInfo *sli, uint32_t version) {
    (void)version;
    s_loaded_execution_valid = RtlLoadExecutionState(sli);
    s_loaded_msu_valid = Lufia2MsuLoadState(sli);
#if defined(LUFIA2_ENABLE_NATIVE_SPC)
    Lufia2SpcNativeLoadState(sli, g_snes->apu);
#endif
#if defined(LUFIA2_HAVE_APU_CLOCK_STATE)
    s_loaded_execution_valid = Lufia2ApuClockLoadState(sli) && s_loaded_execution_valid;
#endif
    s_loaded_execution_valid = Lufia2LoadPpuPorts(sli) && s_loaded_execution_valid;
    Lufia2LoadMovieMark(sli);
#ifdef LUFIA2_HAVE_ACHIEVEMENTS
    Lufia2AchievementsLoad(sli);
#endif
}

void Lufia2ApplyExecutionState(uint32_t version) {
    (void)version;
#ifdef LUFIA2_HAVE_ACHIEVEMENTS
    Lufia2AchievementsApply(s_loaded_execution_valid && s_loaded_msu_valid);
#endif
    if (!s_loaded_execution_valid || !s_loaded_msu_valid) {
        fprintf(stderr,
            "[savestate] Lufia execution extension is missing or "
            "incompatible; refusing to resume a hybrid state.\n");
        s_loaded_execution_valid = false;
        s_loaded_msu_valid = false;
        g_fail = true;
        return;
    }

    RtlApplyExecutionState();
    Lufia2MsuApplyLoadedState();
#if defined(LUFIA2_HAVE_APU_CLOCK_STATE)
    Lufia2ApuClockApplyLoadedState();
#endif
    Lufia2ApplyPpuPorts();
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTINUATIONS) && !defined(LUFIA2_EXACT_TIMING)
    Lufia2DecompInstallNmiHooks();
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && !defined(LUFIA2_EXACT_TIMING)
    Lufia2DecompInstallFrameReturnHooks();
#endif
    s_resume_pc = interp_bridge_lle_resume_pc() & 0xFFFFFFu;
    s_started = true;
    s_last_boundary_was_wai = false;
    s_line_regs_valid = false;
    s_raster_memory_flags = 0;
    s_loaded_execution_valid = false;
    s_loaded_msu_valid = false;
}

const uint8_t *Lufia2LineRegisters(unsigned y) {
    return y < LUFIA2_PPU_VISIBLE_LINES ? s_line_regs[y + 1u] : NULL;
}

bool Lufia2PpuRasterHistory(const uint8_t **rows, size_t *stride) {
    if (rows)
        *rows = s_line_regs[1];
    if (stride)
        *stride = sizeof s_line_regs[0];
    return s_line_regs_valid;
}

uint32_t Lufia2SetPollClockReference(uint32_t enabled) {
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
    return Lufia2DecompFramePollReferenceClock(enabled);
#else
    (void)enabled;
    return 0u;
#endif
}

uint64_t Lufia2NativeIdleSteps(void) {
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
    return Lufia2DecompNativeIdleSteps();
#else
    return 0;
#endif
}

uint32_t Lufia2NativeIdleDiagnostics(uint64_t out[16],uint64_t contexts[16]) {
    if (!out || !contexts) return 0;
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
    return Lufia2DecompNativeIdleDiagnostics(out,contexts);
#else
    memset(out, 0, 16u * sizeof *out);
    memset(contexts, 0, 16u * sizeof *contexts);
    return 0;
#endif
}

uint32_t Lufia2ResumePc(void) {
    return s_resume_pc & 0xFFFFFFu;
}

uint32_t Lufia2PpuRasterMemoryFlags(void) {
    return s_raster_memory_flags;
}

const uint16_t *Lufia2PpuRasterCgram(void) {
    return s_line_regs_valid &&
        (s_raster_memory_flags & SNES_PPU_RASTER_MEMORY_CGRAM)
        ? s_line_cgram[1] : NULL;
}

/* CGRAM has scanline history; other memory ports require fallback. */
static uint32_t Lufia2HdmaMemoryFlags(void) {
    static const uint8_t offsets[8][4] = {
        {0,0,0,0}, {0,1,0,1}, {0,0,0,0}, {0,0,1,1},
        {0,1,2,3}, {0,1,0,1}, {0,0,0,0}, {0,0,1,1},
    };
    static const uint8_t lengths[8] = {1,2,2,4,4,4,2,4};
    uint32_t flags = 0;

    for (unsigned ch = 0; ch < 8u; ch++) {
        unsigned mode;
        if (!(g_snesrecomp_last_hdmaen & (1u << ch)))
            continue;
        mode = g_dma->channel[ch].mode & 7u;
        for (unsigned j = 0; j < lengths[mode]; j++) {
            const unsigned reg =
                (g_dma->channel[ch].bAdr + offsets[mode][j]) & 255u;
            if (reg == 0x18u || reg == 0x19u)
                flags |= SNES_PPU_RASTER_MEMORY_VRAM;
            else if (reg == 0x21u || reg == 0x22u)
                flags |= SNES_PPU_RASTER_MEMORY_CGRAM;
            else if (reg == 0x04u)
                flags |= SNES_PPU_RASTER_MEMORY_OAM;
            /* OBSEL changes are captured in each row's qualified OBJ. */
            else if (!(reg == 0x00u || reg == 0x01u ||
                       (reg >= 0x0du && reg <= 0x14u) ||
                       (reg >= 0x1au && reg <= 0x20u) ||
                       (reg >= 0x23u && reg <= 0x32u)))
                flags |= SNES_PPU_RASTER_MEMORY_UNKNOWN;
        }
    }
    return flags;
}

uint32_t Lufia2PpuPendingRasterMemoryFlags(void) {
    uint32_t flags = Lufia2HdmaMemoryFlags();
    if (!g_snes || g_snes->vIrqEnabled || g_snes->hIrqEnabled)
        flags |= SNES_PPU_RASTER_MEMORY_UNKNOWN;
    return flags;
}
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
static uint64_t s_frame_return_deadline;

uint64_t Lufia2DecompFrameReturnDeadline(void) {
    return s_frame_return_deadline;
}
#endif

static bool Lufia2RunToBoundary(uint32_t entry_pc, uint64_t deadline) {

#if defined(LUFIA2_ENABLE_NATIVE_WAIT) || defined(LUFIA2_ENABLE_FRAME_WAIT_FASTFORWARD) || \
    defined(LUFIA2_ENABLE_ACTOR_EARLY_RETURN)
    Lufia2NativeWaitBegin();
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
    s_frame_return_deadline = deadline;
#endif
    interp_bridge_set_master_deadline(deadline);
    int ok = 1;
#if defined(LUFIA2_HAVE_NATIVE_FADE_WAIT) || defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT) || \
    defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
    const int native_wait = Lufia2NativeWaitResume(&g_cpu, entry_pc, &entry_pc);
    if (native_wait != LUFIA2_NATIVE_WAIT_STOPPED)
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCHEDULER)
        ok = Lufia2RunNativeFrameBoundary(&g_cpu, entry_pc);
#else
        ok = interp_bridge_run_until_quiescent(&g_cpu, entry_pc);
#endif
    interp_bridge_set_master_deadline(0);
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
    s_frame_return_deadline = 0;
#endif
#if defined(LUFIA2_ENABLE_NATIVE_WAIT) || defined(LUFIA2_ENABLE_FRAME_WAIT_FASTFORWARD) || \
    defined(LUFIA2_ENABLE_ACTOR_EARLY_RETURN)
    Lufia2NativeWaitEnd();
#endif

    if (!ok) {
        fprintf(stderr,
                "[lufia2] frame boundary run failed at/after $%06X "
                "(frame=%d, S=$%04X, M=%u, X=%u)\n",
                (unsigned)(entry_pc & 0xFFFFFFu),
                snes_frame_counter,
                g_cpu.S,
                (unsigned)(g_cpu.m_flag & 1),
                (unsigned)(g_cpu.x_flag & 1));
        g_fail = true;
        return false;
    }

    s_resume_pc = interp_bridge_lle_resume_pc() & 0xFFFFFFu;
    s_last_boundary_was_wai = interp_bridge_lle_took_wai() != 0;
    s_boundaries++;
    return true;
}

#if defined(LUFIA2_HAVE_NATIVE_RESET_ENTRY)
static bool s_warm_reset_active;

bool Lufia2DecompWarmResetActive(void) {
    return s_warm_reset_active;
}
#endif

static bool Lufia2RunInterrupt(uint32_t vector_pc) {
    /* Preserve the guest resume PC across the interrupt. */
    cpu_push_interrupt_frame_at(&g_cpu, s_resume_pc);
#if defined(LUFIA2_ENABLE_NATIVE_WAIT) || defined(LUFIA2_ENABLE_FRAME_WAIT_FASTFORWARD) || \
    defined(LUFIA2_ENABLE_ACTOR_EARLY_RETURN)
    Lufia2ChargeInterruptEntry(&g_cpu, s_resume_pc);
#endif

#if defined(LUFIA2_HAVE_NATIVE_SCHEDULER)
    const int result = Lufia2RunNativeInterruptBoundary(&g_cpu, vector_pc);
#else
    const int result = interp_bridge_run_interrupt(&g_cpu, vector_pc);
#endif
#if defined(LUFIA2_HAVE_NATIVE_RESET_ENTRY)
    if (result == LUFIA2_INTERRUPT_RESET_HANDOFF) {
#ifdef LUFIA2_HAVE_ACHIEVEMENTS
        Lufia2AchievementsReset();
#endif
        s_resume_pc = LUFIA2_RESET_PC;
        s_last_boundary_was_wai = false;
        s_warm_reset_active = true;
        return true;
    }
#endif
    if (!result) {
        fprintf(stderr,
                "[lufia2] interrupt bridge failed: vector=$%06X "
                "resume=$%06X frame=%d\n",
                (unsigned)vector_pc,
                (unsigned)s_resume_pc,
                snes_frame_counter);
        g_fail = true;
        return false;
    }
    return true;
}

void Lufia2RunOneFrame(void) {
    /* NMI execution consumes this iteration's CPU budget too. */
    const uint64_t deadline =
        g_cpu.master_cycles + LUFIA2_MASTER_CLOCKS_PER_FRAME;

    if (!s_started) {
        /* Start from the ROM reset vector through the LLE scheduler. */
        const uint64_t master_cycles = g_cpu.master_cycles;
        const uint64_t cpu_cycles = g_cpu.cycles;
        cpu_state_init(&g_cpu, g_ram);
        g_cpu.master_cycles = master_cycles;
        g_cpu.coprocessor_master_cycles = master_cycles;
        g_cpu.cycles = cpu_cycles;
        Lufia2BeginAudioClock();
        s_started = true;
#if defined(LUFIA2_ENABLE_NATIVE_WAIT) || defined(LUFIA2_ENABLE_FRAME_WAIT_FASTFORWARD) || \
    defined(LUFIA2_ENABLE_ACTOR_EARLY_RETURN)
        Lufia2NativePatchesInit();
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTINUATIONS) && !defined(LUFIA2_EXACT_TIMING)
        Lufia2DecompInstallNmiHooks();
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && !defined(LUFIA2_EXACT_TIMING)
    Lufia2DecompInstallFrameReturnHooks();
#endif

        LUFIA2_LOG(
                "[lufia2] starting hybrid LLE/AOT boot at $%06X\n",
                LUFIA2_RESET_PC);

        (void)Lufia2RunToBoundary(LUFIA2_RESET_PC, deadline);
        return;
    }

    if (g_snes && g_snes->nmiEnabled) {
        g_snes->inNmi = true;  /* makes $4210/RDNMI report the pending NMI */
        if (!Lufia2RunInterrupt(LUFIA2_NMI_PC))
            return;
        s_nmis++;
#if defined(LUFIA2_HAVE_NATIVE_RESET_ENTRY)
        if (s_warm_reset_active) {
            (void)Lufia2RunToBoundary(s_resume_pc, deadline);
            s_warm_reset_active = false;
            return;
        }
#endif
        if (s_nmi_video_observer) s_nmi_video_observer(g_ppu);
    }

    (void)Lufia2RunToBoundary(s_resume_pc, deadline);
}

#if defined(LUFIA2_NATIVE_PPU_TIMELINE)
#include "lufia2_ppu_timeline.h"
static void Lufia2PpuTimelineIrq(void *context) {
    (void)context;
    if (Lufia2RunInterrupt(LUFIA2_IRQ_PC)) ++s_irqs;
}
#endif

void Lufia2DrawPpuFrame(void) {
    if (!g_ppu || !g_dma || !g_snes)
        return;

#if defined(LUFIA2_NATIVE_PPU_TIMELINE)
    s_raster_memory_flags = Lufia2PpuPendingRasterMemoryFlags();
    const Lufia2PpuTimeline timeline = {
        &s_line_regs[0][0], sizeof s_line_regs[0],
        (s_raster_memory_flags & SNES_PPU_RASTER_MEMORY_CGRAM) ? &s_line_cgram[0][0] : NULL,
        sizeof s_line_cgram[0], Lufia2PpuTimelineIrq, NULL};
    s_line_regs_valid = Lufia2PpuTimelineDraw(g_ppu, g_dma, g_snes,
                                            g_snesrecomp_last_hdmaen, &timeline);
#else
    /* This host walks the HDMA tables per line; without this the core's beam
       runs them too. Per frame, because a reset zeroes the field. */
#if defined(LUFIA2_HAVE_HDMA_BEAM_SWITCH)
    snes_set_hdma_beam_enabled(g_snes, false);
#endif

    s_raster_memory_flags = Lufia2PpuPendingRasterMemoryFlags();

    /* Drive all HDMA channels. */
    SimpleHdma hdma[8];

    dma_startDma(g_dma, g_snesrecomp_last_hdmaen, true);
#if defined(LUFIA2_HAVE_HDMA_BEAM_SWITCH)
    /* The priming slot is spent on the core's beam timeline, which this
       host does not run; unpaid it shifts the replay one line. */
    dma_hdma_pending_init_set(g_dma, 0);
#endif
    for (int ch = 0; ch < 8; ch++)
        SimpleHdma_Init(&hdma[ch], &g_dma->channel[ch]);

    int trigger = g_snes->vIrqEnabled ? (int)g_snes->vTimer + 1 : -1;

    for (int line = 0; line <= 224; line++) {
        memcpy(s_line_regs[line], &g_ppu->inidisp,
               PPU_SAVESTATE_REGS_SIZE);
        if (s_raster_memory_flags & SNES_PPU_RASTER_MEMORY_CGRAM)
            memcpy(s_line_cgram[line], g_ppu->cgram,
                   sizeof s_line_cgram[line]);
        ppu_runLine(g_ppu, line);

        for (int ch = 0; ch < 8; ch++)
            SimpleHdma_DoLine(&hdma[ch]);

        /* H-only IRQ timing is not modeled yet. */
        if (line == trigger) {
            g_snes->inIrq = true;
            if (Lufia2RunInterrupt(LUFIA2_IRQ_PC))
                s_irqs++;

            trigger = g_snes->vIrqEnabled
                    ? (int)g_snes->vTimer + 1
                    : -1;
        }
    }
    s_line_regs_valid = true;
#endif
}

void Lufia2PrintDiagnostics(void) {
    long tier_hits = interp_tier_hit_count();

    LUFIA2_LOG(
            "[lufia2] f=%d resume=$%06X %s "
            "A=%04X X=%04X Y=%04X S=%04X D=%04X "
            "PB=%02X DB=%02X M=%u Xf=%u "
            "NMI=%llu IRQ=%llu boundaries=%llu tier2=%ld "
            "NMIen=%u VIrq=%u HIrq=%u\n",
            snes_frame_counter,
            (unsigned)s_resume_pc,
            s_last_boundary_was_wai ? "WAI" : "QUIET",
            g_cpu.A, g_cpu.X, g_cpu.Y, g_cpu.S, g_cpu.D,
            g_cpu.PB, g_cpu.DB,
            (unsigned)(g_cpu.m_flag & 1),
            (unsigned)(g_cpu.x_flag & 1),
            (unsigned long long)s_nmis,
            (unsigned long long)s_irqs,
            (unsigned long long)s_boundaries,
            tier_hits,
            g_snes ? (unsigned)g_snes->nmiEnabled : 0,
            g_snes ? (unsigned)g_snes->vIrqEnabled : 0,
            g_snes ? (unsigned)g_snes->hIrqEnabled : 0);
}
