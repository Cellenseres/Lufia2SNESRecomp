#ifndef LUFIA2_NMI_PROLOGUE_SEQUENCE_H
#define LUFIA2_NMI_PROLOGUE_SEQUENCE_H

#include "snes/interp_bridge.h"

long Lufia2RunDirectNmiPrologue(CpuState *cpu, uint32_t *pc,
    bool (*run_hook)(CpuState *, uint32_t *, InterpPreOpcodeHook));

#endif
