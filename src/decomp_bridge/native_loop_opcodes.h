#ifndef LUFIA2_NATIVE_LOOP_OPCODES_H
#define LUFIA2_NATIVE_LOOP_OPCODES_H

#include "snes/interp816.h"

int Lufia2DecompRunDivideFrameOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunBattleShiftLoopOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunActorLoopWidthOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunSoundTableLoopOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);

int Lufia2DecompRunSoundCpuReturnOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);

#endif
