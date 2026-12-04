#ifndef LUFIA2_FIELD_ATTRIBUTE_SPANS_H
#define LUFIA2_FIELD_ATTRIBUTE_SPANS_H

#include "native_span_support.h"

int Lufia2DecompRunFieldBuildAttributesSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                   uint8_t opcode, uint64_t dynamic_epoch,
                                                   uint64_t write_epoch, unsigned step_budget,
                                                   long *step_count, const uint64_t *deadline);

int Lufia2DecompRunFieldAttribute(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch, long room, long *tail_steps);

#endif
