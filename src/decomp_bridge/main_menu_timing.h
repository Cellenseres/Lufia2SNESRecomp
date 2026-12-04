#ifndef LUFIA2_MAIN_MENU_TIMING_H
#define LUFIA2_MAIN_MENU_TIMING_H

#include "fixed_span_opcode.h"

typedef enum MainMenuTimingKind {
    MAIN_MENU_LINEAR, MAIN_MENU_CONDITION, MAIN_MENU_CHILD,
    MAIN_MENU_INLINE, MAIN_MENU_DISPATCH, MAIN_MENU_RETURN
} MainMenuTimingKind;

typedef struct MainMenuTimingBlock {
    uint16_t pc, offset, count, final_pc, next, taken;
    uint8_t modes, kind;
} MainMenuTimingBlock;
extern const FixedSpanOpcode lufia2_main_menu_opcodes[];
const MainMenuTimingBlock *Lufia2MainMenuBlock(uint16_t pc);

#endif
