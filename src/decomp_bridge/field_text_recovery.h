#ifndef LUFIA2_FIELD_TEXT_RECOVERY_H
#define LUFIA2_FIELD_TEXT_RECOVERY_H

#include "direct_continuation_runtime.h"

typedef struct FieldTextRecoveryHost {
    bool (*observers_active)(void);
    bool (*owns_recovery_wait)(uint32_t, InterpPreOpcodeHook);
    int (*run_wait_boundary)(Interp816 *, uint32_t, uint8_t);
    bool (*run_instructions)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *, uint32_t, uint32_t);
} FieldTextRecoveryHost;

bool Lufia2ResumeFieldTextRecovery(const FieldTextRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
