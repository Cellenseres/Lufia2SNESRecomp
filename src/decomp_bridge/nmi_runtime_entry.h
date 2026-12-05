#ifndef LUFIA2_NMI_RUNTIME_ENTRY_H
#define LUFIA2_NMI_RUNTIME_ENTRY_H

#include "snes/interp_bridge.h"
#include "snes/interp816.h"

long Lufia2DecompRunDirectNmiEntry(CpuState *cpu, uint32_t *pc);
bool Lufia2DecompDirectNmiContinuationAvailable(void);
bool Lufia2DecompResumeDirectNmiDisplay(Interp816 *registers, CpuState *cpu, long *steps);

typedef struct NmiEntryHost {
    CpuState *cpu;
    const int *scheduler_depth;
    const uint64_t *deadline;
    int *redirect_valid;
    const uint32_t *redirect_pc;
    int *batch_allowed;
    unsigned *poll_budget;
    int *interrupt_owner;
    int *bus_timing_active;
    uint64_t *bus_master;
    unsigned *bus_cycles;
    long (*step_cap)(void);
    int (*instruction_trace)(void);
    bool (*hook_has_owner)(uint32_t, int, unsigned, long);
    Interp816ReadHandler read;
    Interp816WriteHandler write;
    Interp816ReadWordHandler read_word;
    Interp816WriteWordHandler write_word;
    void (*record_opcode)(uint32_t, int, uint16_t, uint8_t);
    int (*target_excluded)(uint32_t);
    void (*record_call_gap)(CpuState *, uint32_t, uint32_t);
} NmiEntryHost;

extern const NmiEntryHost lufia2_nmi_entry_host;

#endif
