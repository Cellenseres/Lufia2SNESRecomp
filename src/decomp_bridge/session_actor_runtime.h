#ifndef LUFIA2_SESSION_ACTOR_RUNTIME_H
#define LUFIA2_SESSION_ACTOR_RUNTIME_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunSessionActorSpan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t deadline);
int Lufia2DecompRunActorSlotCall(Interp816 *registers, uint32_t pc, uint8_t opcode);

#endif
