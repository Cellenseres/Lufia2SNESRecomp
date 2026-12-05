#ifndef LUFIA2_DIRECT_NMI_RUNTIME_H
#define LUFIA2_DIRECT_NMI_RUNTIME_H

#include "nmi_call_boundaries.h"
#include "snes/snes.h"

extern Snes *g_snes;

typedef struct DirectNmiRuntime {
    Interp816 (*make_registers)(CpuState *, uint32_t, bool);
    long (*step_cap)(void);
    uint8_t (*begin_opcode)(CpuState *, uint32_t);
    void (*finish_opcode)(CpuState *, Interp816 *, unsigned);
    void (*run_stack_opcode)(CpuState *, Interp816 *, uint32_t);
} DirectNmiRuntime;

extern const DirectNmiRuntime lufia2_direct_nmi_runtime;

static inline bool DirectNmiStackReady(const CpuState *cpu) {
    return g_snes && g_snes->inNmi && !g_snes->inIrq &&
        cpu->ram && cpu->ram == g_snes->ram && !cpu->emulation;
}

#endif
