#ifndef LUFIA2_BATTLE_EFFECT_SLOT_FLOW_H
#define LUFIA2_BATTLE_EFFECT_SLOT_FLOW_H

#include "battle_display_continuation.h"
#include "direct_continuation_runtime.h"

typedef bool (*BattleEffectSlotOwnsHook)(uint32_t, InterpPreOpcodeHook);

typedef struct BattleEffectSlotsHost {
    BattleEffectSlotOwnsHook frame_return_owned;
    BattleEffectSlotOwnsHook begin_slot_owned;
    BattleEffectSlotOwnsHook dispatch_owned;
    bool (*command_matches)(const CpuState *, uint32_t);
    BattleDisplayChild resume_command;
    BattleDisplayChild run_command;
} BattleEffectSlotsHost;

bool Lufia2RunBattleEffectSlotHead(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleEffectSlots(const BattleEffectSlotsHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleSlotStart(const BattleEffectSlotsHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
