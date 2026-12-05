#ifndef LUFIA2_SPRITE_SLOT_OPERATIONS_H
#define LUFIA2_SPRITE_SLOT_OPERATIONS_H

#include "cpu_state.h"
#include "snes/interp816.h"

typedef struct SpriteSlotScanResult {
    unsigned cycles;
    unsigned instructions;
    bool progress;
} SpriteSlotScanResult;

SpriteSlotScanResult Lufia2DecompRunSpriteSlotScan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, unsigned remaining_steps, bool auto_quiescent,
    uint64_t dynamic_epoch);
int Lufia2DecompRunSpriteSlotAdvance(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunActorMenuClear(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode);

#endif
