#ifndef LUFIA2_MENU_CURSOR_SPAN_SUPPORT_H
#define LUFIA2_MENU_CURSOR_SPAN_SUPPORT_H

#include "native_span_support.h"

/* Calls, returns and the table jump start their own phase: the interpreter loop
 * takes its call and menu-return decisions from the first opcode of a span. */
int Lufia2DecompRunMenuCursorInputSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                              uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                              unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuCursorSlideStartSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                   uint8_t opcode, uint64_t dynamic_epoch,
                                                   uint64_t write_epoch, unsigned step_budget,
                                                   long *step_count, const uint64_t *deadline);

#endif
