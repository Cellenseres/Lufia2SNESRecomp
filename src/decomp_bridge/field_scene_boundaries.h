#ifndef LUFIA2_FIELD_SCENE_BOUNDARIES_H
#define LUFIA2_FIELD_SCENE_BOUNDARIES_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunFieldFrameBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunFieldActorBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunSceneRebuildSpan(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode);

#endif
