#ifndef LUFIA2_FIELD_FRAME_WAIT_RETURN_H
#define LUFIA2_FIELD_FRAME_WAIT_RETURN_H

#include "cpu_state.h"
#include "frame_counter_wait.h"
#include "snes/interp_bridge.h"
#include "snes/interp816.h"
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

typedef WorldFrameOwnerFlow (*FieldWorldFrameOwner)(CpuState *, Interp816 *, uint32_t *, long *, bool, bool, int *);

struct FieldMapRouteHost;
struct BattleInputRouteHost;
struct BattleEffectRouteHost;

typedef bool (*FieldSchedulerChild)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);

typedef struct FieldSchedulerWaitHost {
    const struct FieldMapRouteHost *field_map;
    const struct BattleInputRouteHost *battle_input;
    const struct BattleEffectRouteHost *battle_effect;
    FieldSchedulerChild resume_text_recovery;
    FieldSchedulerChild resume_battle_input;
    FieldFrameWaitChild resume_sprite_frame;
    const FrameCounterWaitHost *counter_wait;
    FieldFrameWaitChild cave_swirl;
    FieldFrameWaitChild frame_return;
    FieldFrameWaitChild menu_input;
    FieldFrameWaitChild menu_wait;
    bool (*world_ready)(void);
    FieldWorldFrameOwner run_world_owner;
    int (*run_world_boundary)(Interp816 *, uint32_t, uint8_t);
} FieldSchedulerWaitHost;

WorldFrameOwnerFlow Lufia2RunWorldFrameOwnerBounded(FieldWorldFrameOwner run_owner, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, int *result);
bool Lufia2RunFieldSchedulerWait(const FieldSchedulerWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
