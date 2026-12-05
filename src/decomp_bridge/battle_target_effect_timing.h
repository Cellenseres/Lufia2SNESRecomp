#ifndef LUFIA2_BATTLE_TARGET_EFFECT_TIMING_H
#define LUFIA2_BATTLE_TARGET_EFFECT_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedTargetScripts(CpuState *cpu, bool listed);
RecompReturn Lufia2TimedClearTargetRecords(CpuState *cpu);

#endif
