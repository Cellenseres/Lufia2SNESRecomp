#ifndef LUFIA2_BATTLE_DISPLAY_CONTINUATION_H
#define LUFIA2_BATTLE_DISPLAY_CONTINUATION_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"
#include "snes/interp816.h"

typedef bool (*BattleDisplayChild)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

typedef struct BattleDisplayChildren {
    BattleDisplayChild resume_effect;
    BattleDisplayChild run_effect_tail;
    BattleDisplayChild queue_rows;
    bool (*frame_upkeep)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, int *, uint16_t, uint32_t, uint8_t);
    int (*second_upload)(Interp816 *, uint32_t, uint8_t);
    bool (*counter_wait_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*effect_clear_owned)(uint32_t, InterpPreOpcodeHook);
} BattleDisplayChildren;

bool Lufia2ResumeBattleEffectDisplayCommand(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children);
bool Lufia2ResumeBattleDisplayMode(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children);
bool Lufia2RunBattleDisplayCleanupWait(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleDisplayChildren *children);

bool Lufia2ResumeBattleDisplaySpriteUpload(const BattleDisplayChildren *children, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleDisplayCleanup(const BattleDisplayChildren *children, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

typedef bool (*BattleDisplayWaitResume)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);

struct BattleEffectFrameHost;

typedef struct BattleDisplayWaitHost {
    BattleDisplayWaitResume resume_fade_frame;
    BattleDisplayWaitResume resume_target_frame;
    BattleDisplayChild resume_second_queue;
    BattleDisplayChild resume_command_draw;
    const struct BattleEffectFrameHost *actor_frame;
    bool (*resume_actor_prelude)(const struct BattleEffectFrameHost *, CpuState *, uint32_t *, long *,
        uint64_t *, uint64_t *, int *);
    BattleDisplayWaitResume resume_display_command;
} BattleDisplayWaitHost;

bool Lufia2RunBattleDisplayWaitRoutes(const BattleDisplayWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
