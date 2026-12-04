#ifndef LUFIA2_FIELD_GRAPHICS_SPANS_H
#define LUFIA2_FIELD_GRAPHICS_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunFieldAttributesSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldOamParentSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldRestoreSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldOamSquareSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldEventSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldLocate(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldSortVisibleSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldMetatile(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long room,
    long *tail_steps);

#endif
