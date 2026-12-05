#ifndef LUFIA2_FIELD_RETURN_RUNTIME_H
#define LUFIA2_FIELD_RETURN_RUNTIME_H

#include "direct_field_call.h"

bool Lufia2DecompRunDirectFieldReturn(CpuState *, uint32_t *, long *, int *);
void Lufia2DecompRunDirectFieldPreparation(CpuState *, uint32_t *, long *);
bool Lufia2DecompRunDirectFieldServices(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
bool Lufia2DecompRunDirectSchedulerWait(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
bool Lufia2DecompRunDirectFieldContinuation(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);

extern const DirectFieldReturnHost lufia2_field_return_runtime;

bool Lufia2FieldBridgeWriteWord(void *, uint32_t, uint32_t, uint16_t, bool);
int Lufia2FieldBridgeOwnerCrossed(uint16_t);
long Lufia2FieldBridgeStepCap(void);
int Lufia2FieldBridgeBounceEnabled(void);
int Lufia2FieldBridgeBounceTargetExcluded(uint32_t);

#endif
