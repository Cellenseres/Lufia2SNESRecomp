#ifndef LUFIA2_SCENE_OPCODE_SPANS_H
#define LUFIA2_SCENE_OPCODE_SPANS_H

#include "snes/interp816.h"

int Lufia2DecompRunSceneLoopOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunWorldSceneGateOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);

#endif
