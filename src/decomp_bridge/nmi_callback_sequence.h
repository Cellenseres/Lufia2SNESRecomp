#ifndef LUFIA2_NMI_CALLBACK_SEQUENCE_H
#define LUFIA2_NMI_CALLBACK_SEQUENCE_H

#include "cpu_state.h"

int Lufia2DecompRunDirectNmiCallbacks(CpuState *cpu, uint32_t *pc, long *steps);

int Lufia2BridgeRunDirectNmiCall(CpuState *cpu, uint32_t *pc, long *steps, uint32_t target);
bool Lufia2BridgeRunDirectNmiOwnedHook(CpuState *cpu, uint32_t *pc, long *steps);
bool Lufia2BridgeRunDirectNmiBattleMessage(CpuState *cpu, uint32_t *pc, long *steps);
bool Lufia2BridgeRunDirectNmiReturn(CpuState *cpu, uint32_t *pc, long *steps);

#endif
