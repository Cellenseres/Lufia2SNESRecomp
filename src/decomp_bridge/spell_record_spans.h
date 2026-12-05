#ifndef LUFIA2_SPELL_RECORD_SPANS_H
#define LUFIA2_SPELL_RECORD_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunSpellRecordCopy(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count);

int Lufia2DecompRunSpellRecordFrame(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count);

#endif
