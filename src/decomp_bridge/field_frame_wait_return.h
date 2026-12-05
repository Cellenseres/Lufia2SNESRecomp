#ifndef LUFIA2_FIELD_FRAME_WAIT_RETURN_H
#define LUFIA2_FIELD_FRAME_WAIT_RETURN_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"
#include "world_frame_owner.h"

typedef bool (*FieldFrameWaitChild)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FieldFrameWaitHost {
    bool (*field_return_ready)(CpuState *);
    WorldFrameOwnerFlow (*run_world_owner)(CpuState *, uint32_t *, long *, long, int *);
    bool (*decision_owned)(uint32_t, InterpPreOpcodeHook);
    FieldFrameWaitChild cave_swirl;
    FieldFrameWaitChild menu_counter;
    FieldFrameWaitChild select_poll;
    FieldFrameWaitChild sprite_return;
    bool world_wait;
} FieldFrameWaitHost;

bool Lufia2RunCaveFrameTail(FieldFrameWaitChild swirl, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunFieldFrameWaitReturn(const FieldFrameWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
