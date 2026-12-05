#ifndef LUFIA2_BATTLE_EFFECT_ROUTES_H
#define LUFIA2_BATTLE_EFFECT_ROUTES_H

#include "battle_script_frames.h"
#include "snes/interp_bridge.h"

typedef struct BattleEffectRouteHost {
    bool (*frame_return_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*setup_slot)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *);
    bool (*slot_command_matches)(const CpuState *, uint32_t);
    BattleScriptResume resume_slots;
    BattleScriptResume start_slot;
    BattleScriptResume frame_wait;
    bool (*resume_actor_commands)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *, bool);
    BattleDisplayChild command_tail;
    BattleDisplayChild resume_command;
    BattleDisplayChild resume_slot_command;
    BattleDisplayChild resume_yield;
    BattleDisplayChild resume_target_status;
    BattleDisplayChild resume_spawn;
    BattleDisplayChild resume_script_leaf;
} BattleEffectRouteHost;

bool Lufia2BattleEffectFrameReady(const CpuState *cpu, uint32_t site);
bool Lufia2ResumeBattleEffectRoutes(const BattleEffectRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
