#ifndef LUFIA2_NMI_CALL_BOUNDARIES_H
#define LUFIA2_NMI_CALL_BOUNDARIES_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompNmiRunCallBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode,
    int interrupt_owner, int auto_quiescent, int observed);
int Lufia2DecompRunNmiTilemapReadback(Interp816 *registers, uint32_t pc, uint8_t opcode);
bool Lufia2RunDirectNmiUploadRegister(CpuState *cpu, uint32_t *pc, long *steps);
bool Lufia2RunDirectNmiTilemapReadback(CpuState *cpu, uint32_t *pc, long *steps);

#endif
