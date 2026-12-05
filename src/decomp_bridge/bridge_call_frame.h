#ifndef LUFIA2_BRIDGE_CALL_FRAME_H
#define LUFIA2_BRIDGE_CALL_FRAME_H

#include "cpu_state.h"

typedef struct ActorBridgeFrame {
    uint16_t entry_s;
    uint8_t hrv;
    uint32_t host_return_pc24;
} ActorBridgeFrame;

typedef struct ActorPushedCall {
    CpuState *cpu;
    ActorBridgeFrame frame;
    RecompReturn unwound;
} ActorPushedCall;

struct Lufia2CpuState;
uint32_t Lufia2BridgePushedReturnPc(uint32_t site, uint8_t frame_size);
uint8_t Lufia2BridgePushedChild(void *context, struct Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size);

uint8_t Lufia2BridgeEffectEngineChild(void *context, struct Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size);

RecompReturn Lufia2BridgeReturnTimedMenuCall(CpuState *cpu, const ActorBridgeFrame *frame, uint32_t source);
RecompReturn Lufia2BridgeReturnTimedMenuCallWithProgress(CpuState *cpu, const ActorBridgeFrame *frame,
    uint32_t source, bool *progress);
RecompReturn Lufia2BridgeReturnTimedLongCallWithProgress(CpuState *cpu, const ActorBridgeFrame *frame,
    uint32_t source, bool *progress);
RecompReturn Lufia2BridgeReturnTimedLongCall(CpuState *cpu, const ActorBridgeFrame *frame, uint32_t source);
RecompReturn Lufia2BridgeFallback(CpuState *cpu, const ActorBridgeFrame *frame, uint32_t entry);
ActorBridgeFrame Lufia2BridgeEnterFrame(CpuState *cpu);
RecompReturn Lufia2BridgeReturnFrame(CpuState *cpu, const ActorBridgeFrame *frame,
    uint8_t frame_size, uint32_t source_pc);
RecompReturn Lufia2BridgeResolveReturn(CpuState *cpu, const ActorBridgeFrame *frame,
    uint8_t frame_size, uint32_t source_pc, uint16_t return_stack, uint32_t return_pc);

#endif
