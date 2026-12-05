#ifndef LUFIA2_MENU_COMMAND_OPCODES_H
#define LUFIA2_MENU_COMMAND_OPCODES_H

#include "snes/interp816.h"

int Lufia2DecompRunMenuOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunBattleWidthOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunEffectSlotCursorOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode);

#endif
