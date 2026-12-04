#ifndef LUFIA2_FIELD_TEXT_CONTINUATION_H
#define LUFIA2_FIELD_TEXT_CONTINUATION_H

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
typedef struct DirectFieldTextStep {
    uint32_t site;
    uint32_t operand;
    uint8_t opcode;
    uint8_t length;
    uint8_t cycles;
} DirectFieldTextStep;

typedef struct FieldTextRuntime {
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
} FieldTextRuntime;

extern const FieldTextRuntime lufia2_field_text_runtime;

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
