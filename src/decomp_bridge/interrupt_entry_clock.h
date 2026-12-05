#ifndef LUFIA2_INTERRUPT_ENTRY_CLOCK_H
#define LUFIA2_INTERRUPT_ENTRY_CLOCK_H

#include "cpu_state.h"

RecompReturn Lufia2BridgeInterruptEntry(CpuState *cpu, uint16_t address);

#endif
