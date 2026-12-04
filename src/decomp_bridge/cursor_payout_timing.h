#ifndef LUFIA2_CURSOR_PAYOUT_TIMING_H
#define LUFIA2_CURSOR_PAYOUT_TIMING_H

#include "fixed_span_opcode.h"

typedef struct CursorPayoutOpcode {
    FixedSpanOpcode timing;
    uint16_t read_base;
    uint8_t read_index, advance_y;
} CursorPayoutOpcode;

enum {
    CP_PC_A000 = 0u,
    CP_PC_A00B = 5u,
    CP_PC_A012 = 9u,
    CP_PC_A014 = 10u,
    CP_PC_A01E = 16u,
    CP_PC_A026 = 21u,
    CP_PC_A028 = 22u,
    CP_PC_A029 = 23u,
    CP_PC_A02A = 24u,
    CP_PC_A03F = 36u,
    CP_PC_A070 = 59u,
    CP_PC_A09A = 79u,
    CP_PC_A0AE = 91u,
    CP_PC_A0C7 = 106u,
    CP_PC_A0C9 = 107u,
    CP_PC_A0D8 = 113u,
    CP_PC_A0D9 = 114u,
    CP_PC_A0DA = 115u,
    CP_PC_A0F4 = 130u,
    CP_PC_A105 = 139u,
    CP_PC_A107 = 140u,
    CP_PC_A110 = 144u,
    CP_PC_A111 = 145u,
    CP_PC_C7A6 = 146u,
    CP_PC_C7AF = 149u,
    CP_PC_C7B9 = 152u,
    CP_PC_C7C3 = 155u,
    CP_PC_C7CE = 160u,
    CP_PC_C7D4 = 162u,
    CP_PC_C7DA = 165u,
    CP_PC_C7DC = 166u,
    CP_PC_C7E2 = 168u,
    CP_PC_C7E4 = 169u,
    CP_PC_C7E7 = 170u,
    CP_PC_C7E9 = 171u,
    CP_PC_C7EE = 173u,
    CP_PC_C7F8 = 176u,
    CP_PC_C802 = 179u,
    CP_PC_C80B = 183u,
    CP_PC_C80E = 184u,
    CP_PC_C812 = 186u,
    CP_PC_C815 = 187u,
    CP_PC_C818 = 188u,
};


extern const CursorPayoutOpcode lufia2_cursor_payout_opcodes[];

#endif
