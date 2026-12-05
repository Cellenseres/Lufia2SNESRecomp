#ifndef LUFIA2_NATIVE_SCHEDULER_H
#define LUFIA2_NATIVE_SCHEDULER_H

#include <stdint.h>

struct CpuState;
struct Interp816;

int Lufia2StepCompiledBoundary(struct Interp816 *registers);

int Lufia2RunNativeFrameBoundary(struct CpuState *cpu, uint32_t pc);
int Lufia2RunNativeInterruptBoundary(struct CpuState *cpu, uint32_t pc);

#endif
