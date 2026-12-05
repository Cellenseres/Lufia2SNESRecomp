#ifndef LUFIA2_FIELD_INSTRUCTION_CLOCK_H
#define LUFIA2_FIELD_INSTRUCTION_CLOCK_H

#include "direct_field_call.h"
#include "sprite_loop_runtime.h"

void Lufia2RecordFieldInstruction(const CpuState *cpu, uint32_t site, uint8_t opcode);
void Lufia2RunClockedFieldReturn(CpuState *cpu, Interp816 *registers, uint32_t site, uint32_t target);
typedef int (*DirectDeadlineSpan)(Interp816 *, CpuState *, uint32_t, uint8_t, uint64_t);

int Lufia2RunTimedFieldSpan(DirectDeadlineSpan run_span, Interp816 *registers, CpuState *cpu,
    uint32_t site, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *steps);
void Lufia2RunDirectAccountedSpan(CpuState *cpu, Interp816 *registers, uint32_t *pc, uint8_t opcode,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectAccountedSpan run_span);

typedef int (*DirectBudgetedSpanRunner)(Interp816 *, CpuState *, uint32_t, uint8_t, uint64_t, uint64_t,
    long, long *, bool);

bool Lufia2ReadDirectAccountedOpcode(CpuState *cpu, uint32_t pc, Interp816 *registers, uint8_t *opcode);
bool Lufia2RunDirectInstructions(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint32_t begin, uint32_t end);
bool RunDirectSpan(CpuState *cpu, uint32_t *pc, uint8_t opcode, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectSpanRunner span);
bool Lufia2RunDirectBudgetedSpan(CpuState *cpu, uint32_t *pc, uint8_t opcode, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectBudgetedSpanRunner span);
bool FinishDirectWait(CpuState *cpu, uint32_t pc, long steps, long step_cap, int *result);

#endif
