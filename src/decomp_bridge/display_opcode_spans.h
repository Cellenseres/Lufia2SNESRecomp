#ifndef LUFIA2_DISPLAY_OPCODE_SPANS_H
#define LUFIA2_DISPLAY_OPCODE_SPANS_H

#include "snes/interp816.h"

int Lufia2DecompRunBattleDisplayOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunGaugeDataOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunGaugeLabelOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunDisplayRegisterLoopOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);

#endif
