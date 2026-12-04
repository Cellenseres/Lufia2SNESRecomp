#ifndef LUFIA2_BRIDGE_CALL_FRAME_H
#define LUFIA2_BRIDGE_CALL_FRAME_H

#include "cpu_state.h"

typedef struct ActorBridgeFrame {
    uint16_t entry_s;
    uint8_t hrv;
    uint32_t host_return_pc24;
} ActorBridgeFrame;

ActorBridgeFrame Lufia2BridgeEnterFrame(CpuState *cpu);
RecompReturn Lufia2BridgeResolveReturn(CpuState *cpu, const ActorBridgeFrame *frame,
    uint8_t frame_size, uint32_t source_pc, uint16_t return_stack, uint32_t return_pc);

#endif
