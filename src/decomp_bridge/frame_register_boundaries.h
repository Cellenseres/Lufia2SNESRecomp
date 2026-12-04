#ifndef LUFIA2_FRAME_REGISTER_BOUNDARIES_H
#define LUFIA2_FRAME_REGISTER_BOUNDARIES_H

#include "snes/interp816.h"

int Lufia2DecompRunFrameRegisterBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunFrameWaitBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);

#endif
