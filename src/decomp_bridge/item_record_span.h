#ifndef LUFIA2_ITEM_RECORD_SPAN_H
#define LUFIA2_ITEM_RECORD_SPAN_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunItemRecord(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long room,
    long *tail_steps);

#endif
