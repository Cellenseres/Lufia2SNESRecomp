#ifndef LUFIA2_FIXED_SPAN_OPCODE_H
#define LUFIA2_FIXED_SPAN_OPCODE_H

#include <stdint.h>

typedef struct FixedSpanOpcode {
    uint16_t pc;
    uint8_t fetched;
    uint8_t cycles;
    uint8_t data_bytes;
} FixedSpanOpcode;

#endif
