#ifndef LUFIA2_DIRECT_FIELD_CALL_H
#define LUFIA2_DIRECT_FIELD_CALL_H

#include "direct_continuation_runtime.h"

typedef bool (*FieldBoundaryHookOwned)(uint32_t, InterpPreOpcodeHook);

typedef struct DirectFieldAdmissionHost {
    const int *scheduler_depth;
    const int *redirect_valid;
    long (*step_cap)(void);
    int (*yield_bounce_enabled)(void);
    int (*target_excluded)(uint32_t);
    bool (*trace_enabled)(void);
    FieldBoundaryHookOwned (*owner_for_site)(uint32_t);
    const int *pc_trace;
    FieldBoundaryHookOwned battle_input_owned;
} DirectFieldAdmissionHost;

extern const DirectFieldAdmissionHost lufia2_field_admission_host;

bool Lufia2DirectFieldReturnReady(CpuState *cpu, uint32_t site, uint32_t target);
bool Lufia2DirectFieldBoundaryReadyWithHook(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap, FieldBoundaryHookOwned owns_hook);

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

typedef struct DirectFieldReturnHost {
    bool (*ready)(CpuState *, uint32_t, uint32_t);
    void (*sync_registers)(const CpuState *, Interp816 *);
    Interp816ReadWordHandler read_word;
    void (*run_return)(CpuState *, Interp816 *, uint32_t, uint32_t);
    bool (*dispatch)(CpuState *, uint32_t *, uint32_t, int *);
} DirectFieldReturnHost;

bool Lufia2RunDirectFieldReturn(const DirectFieldReturnHost *host, CpuState *cpu, uint32_t *pc, long *steps, int *result);

DirectFieldCallFlow Lufia2DispatchPairedFieldCall(CpuState *cpu, uint32_t *pc, uint32_t target,
    uint32_t return_pc, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2DispatchPairedFieldReturn(CpuState *cpu, uint32_t *pc, uint32_t target, int *result);

#endif
