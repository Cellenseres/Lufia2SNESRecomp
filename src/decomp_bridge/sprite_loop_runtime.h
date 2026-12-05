#ifndef LUFIA2_SPRITE_LOOP_RUNTIME_H
#define LUFIA2_SPRITE_LOOP_RUNTIME_H

#include "direct_continuation_runtime.h"

typedef int (*DirectSpanRunner)(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

typedef struct SpriteLoopRuntime {
    bool (*finish_wait)(CpuState *, uint32_t, long, long, int *);
    int (*owner_crossed)(uint16_t);
    bool (*run_span)(CpuState *, uint32_t *, uint8_t, unsigned, long, long *, long,
        uint64_t *, uint64_t *, DirectSpanRunner);
    bool (*run_occupied_roster_slot)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    DirectFieldCallFlow (*draw_slot)(CpuState *, uint32_t *, uint32_t, long *, long,
        uint64_t *, uint64_t *, int *);
} SpriteLoopRuntime;

bool Lufia2RunSpriteSlotLoop(const SpriteLoopRuntime *runtime, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunSpriteRosterLoop(const SpriteLoopRuntime *runtime, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
