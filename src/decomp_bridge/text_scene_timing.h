#ifndef LUFIA2_TEXT_SCENE_TIMING_H
#define LUFIA2_TEXT_SCENE_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedTextScene(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedTextFreeSlot(CpuState *cpu);

#endif
