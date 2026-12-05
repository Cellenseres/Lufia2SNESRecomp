#ifndef LUFIA2_INVENTORY_SPAN_DISPATCH_H
#define LUFIA2_INVENTORY_SPAN_DISPATCH_H

#include "cpu_state.h"
#include "snes/interp816.h"

bool Lufia2DecompIsInventorySpritePc(uint32_t pc);
int Lufia2DecompRunInventorySpriteSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget,
    long *step_count);

#endif
