#ifndef LUFIA2_BOOT_CONTROLLER_TIMING_H
#define LUFIA2_BOOT_CONTROLLER_TIMING_H

#include "cpu_state.h"

bool Lufia2DecompBootEntryReady(CpuState *cpu, uint32_t pc);
RecompReturn Lufia2TimedBootController(CpuState *cpu);

#endif
