#ifndef LUFIA2_BATTLE_EFFECT_OPCODES_H
#define LUFIA2_BATTLE_EFFECT_OPCODES_H

#include "snes/interp816.h"

int Lufia2DecompRunEffectCommandStep(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunEffectDirectCall(Interp816 *registers, uint32_t pc, uint8_t opcode);

#endif
