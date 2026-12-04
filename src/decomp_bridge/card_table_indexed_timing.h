#ifndef LUFIA2_CARD_TABLE_INDEXED_TIMING_H
#define LUFIA2_CARD_TABLE_INDEXED_TIMING_H

#include "fixed_span_opcode.h"

typedef struct CardTableIndexedOpcode {
    FixedSpanOpcode timing;
    uint16_t read_base;
    uint8_t read_index;
    int8_t advance_x;
    int8_t advance_y;
} CardTableIndexedOpcode;

static inline FixedSpanOpcode Lufia2CardTableIndexedTiming(const CardTableIndexedOpcode *record,
                                                           uint16_t x, uint16_t y) {
    FixedSpanOpcode op = record->timing;
    if (record->read_index) {
        const uint16_t offset = record->read_index == 1u ? x : y;
        op.cycles = (uint8_t)(op.cycles +
                              ((record->read_base >> 8) != ((record->read_base + offset) >> 8)));
    }
    return op;
}

#endif
