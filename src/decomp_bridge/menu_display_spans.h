#ifndef LUFIA2_MENU_DISPLAY_SPANS_H
#define LUFIA2_MENU_DISPLAY_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunMenuSelectionRowsSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuPortraitSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuInlineVideoSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuIndexTailSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuWindowParentSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuImageSetSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuItemPositionSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuPointerSummarySpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuStyleBlockSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

#endif
