#include "native_call_owner.h"

#include <assert.h>

#include "frame_paired_calls.h"
#include "frame_return_host.h"
#include "native_call_owner_context.h"

extern uint64_t g_interp_bridge_write_epoch;

bool Lufia2DecompCallOwnerHasBudget(const CpuState *cpu, unsigned count) {
    const NativeCallOwnerContext *owner = lufia2_native_call_owner;
    return cpu == owner->cpu && owner->steps &&
        owner->step_cap >= *owner->steps &&
        owner->step_cap - *owner->steps >= (long)count;
}

void Lufia2DecompCallOwnerAccountPrefix(
    const CpuState *cpu, unsigned count, unsigned progress_mask) {
    const NativeCallOwnerContext *owner = lufia2_native_call_owner;
    assert(cpu == owner->cpu && count <= 32u);
    if (!count)
        return;
    long *steps = owner->steps;
    *steps += (long)count;
    if (*lufia2_paired_call_host.auto_quiescent) {
        for (unsigned opcode = 0u; opcode < count && progress_mask;
                ++opcode, progress_mask >>= 1u)
            if (progress_mask & 1u)
                *steps = (long)(count - opcode - 1u);
        *owner->write_epoch = g_interp_bridge_write_epoch;
        *owner->dynamic_epoch = *lufia2_frame_return_host.dynamic_progress_epoch;
    }
}

uint8_t Lufia2DecompCallOwnerInvokeChild(CpuState *cpu, void *context,
    Lufia2CpuState *state, uint32_t target, uint32_t site, uint8_t frame_size,
    Lufia2PushedChildCall child) {
    const NativeCallOwnerContext *owner = lufia2_native_call_owner;
    assert(cpu == owner->cpu && child);
    const bool tracked = FramePairedCallTracks(target);
    if (!tracked)
        return child(context, state, target, site, frame_size);
    FramePairedCallContext *paired = lufia2_paired_call_host.context;
    const FramePairedCallContext previous = *paired;
    const uint32_t previous_return = *lufia2_paired_call_host.return_pc;
    const long room = owner->step_cap - *owner->steps;
    *paired = (FramePairedCallContext){cpu, target & 0x7fffffu,
        FramePairedCallBlocked(target, false, *lufia2_paired_call_host.auto_quiescent,
            g_interp_bridge_pc_hook || lufia2_frame_return_host.observers_active(), room),
        owner->steps, owner->write_epoch,
        owner->dynamic_epoch};
    *lufia2_paired_call_host.return_pc = site + (uint32_t)frame_size + 1u;
    const uint8_t returned = child(context, state, target, site, frame_size);
    if (*lufia2_paired_call_host.auto_quiescent && FramePairedBattleCall(target)) {
        *owner->write_epoch = g_interp_bridge_write_epoch;
        *owner->dynamic_epoch = *lufia2_frame_return_host.dynamic_progress_epoch;
    }
    *paired = previous;
    *lufia2_paired_call_host.return_pc = previous_return;
    return returned;
}
