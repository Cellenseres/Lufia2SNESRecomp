#ifndef LUFIA2_BATTLE_EFFECT_PRESENTATION_H
#define LUFIA2_BATTLE_EFFECT_PRESENTATION_H

#include "battle_actor_effects.h"
#include "battle_display_continuation.h"
#include "direct_continuation_runtime.h"

typedef bool (*BattleEffectHookOwner)(uint32_t, InterpPreOpcodeHook);

typedef struct BattleEffectPresentationHost {
    DirectAccountedSpan run_effect_caller;
    DirectAccountedSpan run_target_state;
    BattleEffectHookOwner owns_turn_support;
    BattleEffectHookOwner owns_multiply;
    BattleEffectHookOwner owns_turn_display;
    BattleEffectHookOwner owns_queue;
    BattleEffectHookOwner owns_counter_wait;
    BattleDisplayChild resume_effect;
    bool (*resume_upkeep)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *,
        uint16_t, uint32_t, uint8_t);
} BattleEffectPresentationHost;

bool Lufia2ResumeBattleRefreshTurn(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattlePartyTargetToggle(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleTargetRender(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleScriptTargetStatus(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2BattleRefreshTurnSite(uint32_t site);
bool Lufia2RunBattleRefreshTurnSpan(const BattleEffectPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t exit_site, uint32_t return_site);

typedef struct BattleEffectSchedulerHost {
    const BattleEffectPresentationHost *presentation;
    const BattleActorEffectsHost *actors;
    BattleDisplayChild resume_script_leaf;
    BattleDisplayChild resume_effect_command;
    BattleDisplayChild run_command_tail;
    bool (*resume_actor_frame_wait)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool resume_script_actor_commands;
} BattleEffectSchedulerHost;

bool Lufia2ResumeBattleActorScheduler(const BattleEffectSchedulerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleScriptScheduler(const BattleEffectSchedulerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

bool Lufia2RunBattleTargetToggle(const BattleEffectSchedulerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
