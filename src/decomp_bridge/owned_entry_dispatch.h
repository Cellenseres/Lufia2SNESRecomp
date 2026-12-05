#ifndef LUFIA2_OWNED_ENTRY_DISPATCH_H
#define LUFIA2_OWNED_ENTRY_DISPATCH_H

#include "cpu_state.h"
#include "snes/interp816.h"

typedef enum OwnedEntryFlow {
    OWNED_ENTRY_FAILED = -1,
    OWNED_ENTRY_DECLINED,
    OWNED_ENTRY_CONTINUE,
    OWNED_ENTRY_DEADLINE,
} OwnedEntryFlow;

static inline bool Lufia2IsOwnedEntry(uint32_t pc) {
    return pc == 0x808035u || pc == 0x80ba39u || pc == 0x83e10fu;
}

bool Lufia2DecompOwnedEntryReady(CpuState *cpu, uint32_t entry);
OwnedEntryFlow Lufia2DecompRunOwnedEntry(Interp816 *registers, CpuState *cpu, uint32_t entry);

#endif
