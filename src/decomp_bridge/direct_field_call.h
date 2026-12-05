#ifndef LUFIA2_DIRECT_FIELD_CALL_H
#define LUFIA2_DIRECT_FIELD_CALL_H

#include "direct_continuation_runtime.h"

typedef struct DirectFieldCallHost {
    int (*target_excluded)(uint32_t);
    DirectFieldCallFlow (*dispatch)(CpuState *, uint32_t *, uint32_t, uint32_t, uint8_t,
        long *, long, uint64_t *, uint64_t *, int *);
} DirectFieldCallHost;

bool DirectFieldBoundaryReady(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap);
Interp816 DirectFieldRegisters(CpuState *cpu, uint32_t site);
void RunDirectFieldBoundary(CpuState *cpu, Interp816 *registers, uint32_t site,
    uint8_t opcode, unsigned expected_cycles, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t));
DirectFieldCallFlow RunDirectFieldCall(CpuState *cpu, uint32_t *pc,
    uint32_t target, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t));

DirectFieldCallFlow Lufia2RunDirectFieldCall(const DirectFieldCallHost *host, CpuState *cpu, uint32_t *pc,
    uint32_t target, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t));

#endif
