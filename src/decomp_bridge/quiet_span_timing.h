#ifndef LUFIA2_QUIET_SPAN_TIMING_H
#define LUFIA2_QUIET_SPAN_TIMING_H

#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

enum { LUFIA2_QUIET_LEAF_CLOCK_ROOM = 512u };

static inline bool Lufia2QuietVblankWindowSupported(const CpuState *cpu, uint32_t entry,
    unsigned stack_limit, bool wide_accumulator, unsigned room) {
    return cpu->coprocessor_master_cycles == cpu->master_cycles &&
        cpu->master_cycles <= UINT64_MAX - room &&
        Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit, wide_accumulator,
            LUFIA2_SCANLINE_CLOCKS - 1u, room) &&
        g_snes->vPos >= 225u && g_snes->vPos < 262u &&
        (262u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos >= room;
}

static inline bool Lufia2QuietSpanSupported(const CpuState *cpu, uint32_t entry,
    uint32_t end, uint8_t frame_size, bool wide_accumulator, unsigned room) {
    if (cpu->x_flag || (cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        (cpu->host_return_valid && cpu->host_return_valid != frame_size) ||
        (!Lufia2DecompFrameReturnCpuReady() &&
         !Lufia2DecompFramePairedCallReady(cpu, entry)) ||
        !Lufia2QuietVblankWindowSupported(cpu, entry, 0x1fffu - frame_size,
            wide_accumulator, room) ||
        !Lufia2DecompFrameRangeQuiet(entry, end))
        return false;
    return Lufia2RuntimeRefreshAligned(cpu);
}

static inline bool Lufia2QuietLeafSupported(const CpuState *cpu, uint32_t entry,
    uint32_t end, uint8_t frame_size, bool wide_accumulator) {
    return Lufia2QuietSpanSupported(cpu, entry, end, frame_size, wide_accumulator,
        LUFIA2_QUIET_LEAF_CLOCK_ROOM);
}

#endif
