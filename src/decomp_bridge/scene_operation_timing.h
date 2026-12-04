#ifndef LUFIA2_SCENE_OPERATION_TIMING_H
#define LUFIA2_SCENE_OPERATION_TIMING_H

#include "cpu_state.h"

bool Lufia2TimedSceneOperationReady(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedSceneOperation(CpuState *cpu);

#endif
