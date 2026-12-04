#ifndef LUFIA2_CARD_TABLE_ROUND_H
#define LUFIA2_CARD_TABLE_ROUND_H

#include "cpu_state.h"

typedef enum Lufia2CardTableRoundEntry {
    LUFIA2_CARD_TABLE_CONSUME_COMMAND,
    LUFIA2_CARD_TABLE_REFRESH_ROUND_NUMBER,
    LUFIA2_CARD_TABLE_ADVANCE_ROUND,
    LUFIA2_CARD_TABLE_CHOOSE_ROUND_COLUMN,
    LUFIA2_CARD_TABLE_ROUND_ENTRY_COUNT,
} Lufia2CardTableRoundEntry;

RecompReturn Lufia2TimedCardTableRound(CpuState *cpu, Lufia2CardTableRoundEntry root);

#endif
