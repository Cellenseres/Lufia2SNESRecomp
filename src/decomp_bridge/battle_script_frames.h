#ifndef LUFIA2_BATTLE_SCRIPT_FRAMES_H
#define LUFIA2_BATTLE_SCRIPT_FRAMES_H

#include "battle_display_continuation.h"
#include "sprite_loop_runtime.h"

typedef bool (*BattleScriptResume)(CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);

typedef struct BattleScriptFrameHost {
    int (*command_opcode)(Interp816 *, uint32_t, uint8_t);
    bool (*dispatch_owned)(uint32_t, InterpPreOpcodeHook);
    BattleDisplayChild resume_dispatch;
    BattleDisplayChild resume_command;
    BattleDisplayChild resume_sprites;
    bool (*run_span)(CpuState *, uint32_t *, uint8_t, long *,
        uint64_t *, uint64_t *, DirectSpanRunner);
    DirectSpanRunner yield;
    DirectSpanRunner return_command;
    BattleScriptResume resume_slots;
    BattleScriptResume resume_slot_start;
} BattleScriptFrameHost;

bool Lufia2ResumeBattleScriptYield(const BattleScriptFrameHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int *result);
bool Lufia2ResumeBattleEffectCommand(const BattleScriptFrameHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int *result);
bool Lufia2RunBattleScriptSlotSetup(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch);

#endif
