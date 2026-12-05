#ifndef LUFIA2_BUFFER_SPANS_H
#define LUFIA2_BUFFER_SPANS_H

#include "cpu_state.h"
#include "interp816.h"

int Lufia2DecompRunSaveBufferSpan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t deadline);
int Lufia2DecompRunMenuBufferSpan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t deadline);
int Lufia2DecompRunCursorPixelSpan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t deadline,
    void (*account_instruction)(CpuState *, unsigned));

#endif
