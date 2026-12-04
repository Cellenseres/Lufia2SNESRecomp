#ifndef LUFIA2_RENDER_SPRITE_SPANS_SPANS_H
#define LUFIA2_RENDER_SPRITE_SPANS_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunBattleSpriteControlSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunSpriteUploadSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldOamPairSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunGaugeReturnSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

#endif
