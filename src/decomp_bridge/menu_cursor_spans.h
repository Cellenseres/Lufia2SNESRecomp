#ifndef LUFIA2_MENU_CURSOR_SPANS_H
#define LUFIA2_MENU_CURSOR_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunMenuCursorParentSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                               uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                               unsigned step_budget, long *step_count, const uint64_t *deadline);

#endif
