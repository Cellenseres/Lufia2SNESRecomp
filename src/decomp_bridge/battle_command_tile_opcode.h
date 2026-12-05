#ifndef LUFIA2_BATTLE_COMMAND_TILE_OPCODE_H
#define LUFIA2_BATTLE_COMMAND_TILE_OPCODE_H

#include "snes/interp816.h"

int Lufia2DecompRunCommandTileCall(Interp816 *registers, uint8_t opcode);

#endif
