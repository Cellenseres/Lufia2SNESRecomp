#ifndef LUFIA2_CARD_TABLE_SEARCH_H
#define LUFIA2_CARD_TABLE_SEARCH_H

#include "cpu_state.h"

typedef enum Lufia2CardTableSearchEntry {
    LUFIA2_CARD_TABLE_CHOOSE_PREFERRED_SYMBOL,
    LUFIA2_CARD_TABLE_CHOOSE_SINGLE_MATCH,
    LUFIA2_CARD_TABLE_CHOOSE_DOUBLE_MATCH,
    LUFIA2_CARD_TABLE_SCAN_SEVENTH_SYMBOL,
    LUFIA2_CARD_TABLE_SEARCH_ENTRY_COUNT,
} Lufia2CardTableSearchEntry;

RecompReturn Lufia2TimedCardTableSearch(CpuState *cpu, Lufia2CardTableSearchEntry root);

#endif
