#ifndef LUFIA2_NMI_CHILD_CALL_H
#define LUFIA2_NMI_CHILD_CALL_H

#include "cpu_state.h"

typedef struct NmiChildCallHost {
    bool (*scheduler_clear)(void);
    int (*target_excluded)(uint32_t);
    void (*record_gap)(CpuState *, uint32_t, uint32_t);
    int (*dispatch_child)(CpuState *, uint32_t *, long *, uint32_t, uint32_t, uint8_t, bool);
    bool use_child_boundaries;
} NmiChildCallHost;

extern const NmiChildCallHost lufia2_nmi_child_call_host;

int Lufia2BridgeRunDirectNmiCall(CpuState *cpu, uint32_t *pc, long *steps, uint32_t target);

#endif
