#ifndef LUFIA2_RENDER_TRANSFER_SPANS_H
#define LUFIA2_RENDER_TRANSFER_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunForwardBlockMove(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long room, long *tail_steps);
int Lufia2DecompRunBackwardByteCopy(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);
int Lufia2DecompRunSpriteOamRotateSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, bool auto_quiescent);

#endif
