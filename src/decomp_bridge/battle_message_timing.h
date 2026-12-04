#ifndef LUFIA2_BATTLE_MESSAGE_TIMING_H
#define LUFIA2_BATTLE_MESSAGE_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedMessageCopy(CpuState *cpu);
RecompReturn Lufia2TimedMessageFormat(CpuState *cpu);
RecompReturn Lufia2TimedFixedMessageWait(CpuState *cpu, uint32_t entry);

#endif
