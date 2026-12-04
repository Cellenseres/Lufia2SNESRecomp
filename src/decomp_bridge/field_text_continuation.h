#ifndef LUFIA2_FIELD_TEXT_CONTINUATION_H
#define LUFIA2_FIELD_TEXT_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef struct DirectFieldTextStep {
    uint32_t site;
    uint32_t operand;
    uint8_t opcode;
    uint8_t length;
    uint8_t cycles;
} DirectFieldTextStep;

int Lufia2RunDirectTextOpcode(Interp816 *registers, uint32_t site, uint8_t opcode);
int Lufia2RunDirectTextSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps);
bool Lufia2RunDirectTextStep(CpuState *cpu, const DirectFieldTextStep *step,
    uint32_t *pc, long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch);
DirectFieldCallFlow Lufia2RunDirectFieldText(CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeDirectFieldTextExpiry(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeDirectFieldTextCountdown(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
