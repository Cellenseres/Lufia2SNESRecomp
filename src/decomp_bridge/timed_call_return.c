#include "bridge_call_frame.h"
#include "code_fetch.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <stddef.h>

#include "frame_returns.h"
#include "snes/interp_bridge.h"

static uint8_t ReadTimedReturnByte(CpuState *cpu, uint32_t address,
                                  bool *progress) {
    bool changed = false;
    const uint8_t value = Lufia2DecompFrameReturnReadByte(cpu, address, &changed);
    *progress |= changed;
    return value;
}

static RecompReturn ReturnTimedCall(CpuState *cpu, const ActorBridgeFrame *frame,
    uint32_t source, bool long_return, bool *return_progress) {
    const uint16_t stack = cpu->S;
    bool progress = false;
    Lufia2FetchCode(cpu, source, 1u);
    const uint16_t low = ReadTimedReturnByte(cpu, ++cpu->S, &progress);
    const uint16_t high = ReadTimedReturnByte(cpu, ++cpu->S, &progress);
    const uint8_t bank = long_return ? ReadTimedReturnByte(cpu, ++cpu->S, &progress) : 0u;
    const unsigned frame_size = long_return ? 3u : 2u;
    Lufia2DecompFrameReturnAccountOpcode(cpu, 6u,
        cpu_region_speed(source) + frame_size * 8u + (5u - frame_size) * 6u, progress);
    if (return_progress)
        *return_progress = progress;
    if (long_return)
        cpu->PB = bank;
    const uint32_t target = (uint32_t)cpu->PB << 16 | (uint16_t)((high << 8 | low) + 1u);
    if (long_return && !frame)
        return interp_tier_dispatch_rewritten_return(cpu, target, source);
    return Lufia2BridgeResolveReturn(cpu, frame, (uint8_t)frame_size, source, stack, target);
}

RecompReturn Lufia2BridgeReturnTimedMenuCallWithProgress(CpuState *cpu, const ActorBridgeFrame *frame,
    uint32_t source, bool *return_progress) {
    return ReturnTimedCall(cpu, frame, source, false, return_progress);
}

RecompReturn Lufia2BridgeReturnTimedLongCallWithProgress(CpuState *cpu, const ActorBridgeFrame *frame,
    uint32_t source, bool *return_progress) {
    return ReturnTimedCall(cpu, frame, source, true, return_progress);
}

RecompReturn Lufia2BridgeReturnTimedMenuCall(CpuState *cpu, const ActorBridgeFrame *frame, uint32_t source) {
    return ReturnTimedCall(cpu, frame, source, false, NULL);
}

RecompReturn Lufia2BridgeReturnTimedLongCall(CpuState *cpu, const ActorBridgeFrame *frame, uint32_t source) {
    return ReturnTimedCall(cpu, frame, source, true, NULL);
}
#endif
