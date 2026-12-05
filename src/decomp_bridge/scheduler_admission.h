#ifndef LUFIA2_SCHEDULER_ADMISSION_H
#define LUFIA2_SCHEDULER_ADMISSION_H

#include "direct_field_call.h"

bool Lufia2SchedulerWaitHasHook(uint32_t pc, FieldBoundaryHookOwned owns);
bool Lufia2SchedulerObserversActive(void);
bool Lufia2SchedulerObserved(void);
bool Lufia2SchedulerInterruptsIdle(void);
bool Lufia2MenuWaitSchedulerReady(CpuState *cpu);
bool Lufia2MenuInputSchedulerReady(CpuState *cpu);
bool Lufia2FieldFrameReturnReady(CpuState *cpu);
bool Lufia2WorldFrameOwnerAvailable(void);
bool Lufia2WorldSchedulerWaitReady(void);
bool Lufia2BattleInputSchedulerReady(CpuState *cpu, uint32_t pc);
bool Lufia2FrameCounterSchedulerReady(CpuState *cpu, uint32_t poll);
bool Lufia2NameEntryCounterReady(CpuState *cpu);
bool Lufia2MapReloadDecompressionReady(void);

#endif
