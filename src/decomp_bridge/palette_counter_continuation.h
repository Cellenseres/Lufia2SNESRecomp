#ifndef LUFIA2_PALETTE_COUNTER_CONTINUATION_H
#define LUFIA2_PALETTE_COUNTER_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef struct PaletteCounterHost {
    const DirectContinuationRuntime *timing;
    bool (*resume_decompression)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool (*frame_return)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*world_wait_hook)(uint32_t, InterpPreOpcodeHook);
    bool (*save_wait_hook)(uint32_t, InterpPreOpcodeHook);
} PaletteCounterHost;

bool Lufia2PaletteCounterCaller(const CpuState *cpu);
bool Lufia2PaletteGridCaller(const CpuState *cpu);
bool Lufia2PaletteRedrawWaitCaller(const CpuState *cpu);
int Lufia2RunPaletteCounterSpan(Interp816 *registers, CpuState *cpu, uint32_t site, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps);
bool Lufia2RunPaletteCounterChild(const PaletteCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumePaletteCounterCaller(const PaletteCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumePaletteUpload(const PaletteCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
