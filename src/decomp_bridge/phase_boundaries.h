#ifndef LUFIA2_PHASE_BOUNDARIES_H
#define LUFIA2_PHASE_BOUNDARIES_H

#include "snes/interp816.h"

int Lufia2DecompRunSoundFrameBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunRequestBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunMenuInputBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunSelectTransitionBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);

#endif
