#ifndef LUFIA2_GAME_SESSION_TIMING_H
#define LUFIA2_GAME_SESSION_TIMING_H

#include "fixed_span_opcode.h"

typedef struct GameSessionPhase {
    uint16_t pc;
    uint16_t branch;
    uint16_t return_pc;
    uint16_t first_opcode;
    uint8_t opcode_count;
    uint8_t byte_mode;
} GameSessionPhase;

extern const FixedSpanOpcode lufia2_game_session_opcodes[];
const GameSessionPhase *Lufia2FindGameSessionPhase(uint16_t pc);

#endif
