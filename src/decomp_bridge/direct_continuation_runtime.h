#ifndef LUFIA2_DIRECT_CONTINUATION_RUNTIME_H
#define LUFIA2_DIRECT_CONTINUATION_RUNTIME_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"
#include "snes/interp816.h"

typedef enum DirectFieldCallFlow {
    DIRECT_FIELD_CALL_DECLINED,
    DIRECT_FIELD_CALL_NEXT,
    DIRECT_FIELD_CALL_HANDOFF,
    DIRECT_FIELD_CALL_FINISHED,
} DirectFieldCallFlow;
typedef int (*DirectAccountedSpan)(Interp816 *, CpuState *, uint32_t, uint8_t,
    uint64_t, uint64_t, unsigned, long *);
typedef struct DirectContinuationRuntime {
    bool (*boundary_ready)(const CpuState *, uint32_t, unsigned, long, long);
    Interp816 (*make_registers)(CpuState *, uint32_t);
    void (*run_boundary)(CpuState *, Interp816 *, uint32_t, uint8_t, unsigned,
        long *, uint64_t *, uint64_t *, int (*)(Interp816 *, uint32_t, uint8_t));
    DirectFieldCallFlow (*run_call)(CpuState *, uint32_t *, uint32_t, uint8_t,
        long *, long, uint64_t *, uint64_t *, int *, int (*)(Interp816 *, uint32_t, uint8_t));
    bool (*run_hook)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *,
        bool (*)(uint32_t, InterpPreOpcodeHook));
    void (*run_accounted_span)(CpuState *, Interp816 *, uint32_t *, uint8_t,
        long *, long, uint64_t *, uint64_t *, DirectAccountedSpan);
    bool (*run_instructions)(CpuState *, uint32_t *, long *, long, uint64_t *,
        uint64_t *, int *, uint32_t, uint32_t);
    bool (*finish_wait)(CpuState *, uint32_t, long, long, int *);
    int (*owner_crossed)(uint16_t);
    long (*step_cap)(void);
    bool (*run_services)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool (*find_opcode)(const CpuState *, uint32_t, uint8_t *);
    int (*run_continuation)(Interp816 *, CpuState *, uint32_t,
        uint64_t, uint64_t, bool, unsigned, long *);
    bool (*read_accounted_opcode)(CpuState *, uint32_t, Interp816 *, uint8_t *);
} DirectContinuationRuntime;

extern const DirectContinuationRuntime lufia2_direct_continuation_runtime;

#endif
