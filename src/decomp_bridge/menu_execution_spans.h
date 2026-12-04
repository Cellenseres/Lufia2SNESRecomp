#ifndef LUFIA2_MENU_EXECUTION_SPANS_H
#define LUFIA2_MENU_EXECUTION_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunMenuNameSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuEquipmentSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuVmControlSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuWindowCorner(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuWindowSide(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

#endif
