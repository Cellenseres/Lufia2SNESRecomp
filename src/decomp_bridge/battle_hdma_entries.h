#ifndef LUFIA2_BATTLE_HDMA_ENTRIES_H
#define LUFIA2_BATTLE_HDMA_ENTRIES_H

#include "cpu_state.h"
#include "lufia2/decomp.h"
#include "snes/interp_bridge.h"

RecompReturn Lufia2RunBattleHdmaCommand(CpuState *cpu, uint32_t entry,
    Lufia2ExecutionResult (*run)(const Lufia2Memory *, Lufia2CpuState *, Lufia2PushedChildCall, void *),
    uint8_t frame_size, int data_bank);
RecompReturn Lufia2RunBattleHdmaBuilder(CpuState *cpu, uint32_t entry,
    Lufia2ExecutionResult (*run)(const Lufia2Memory *, Lufia2CpuState *));

#endif
