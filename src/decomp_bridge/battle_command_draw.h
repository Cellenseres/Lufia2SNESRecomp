#ifndef LUFIA2_BATTLE_COMMAND_DRAW_H
#define LUFIA2_BATTLE_COMMAND_DRAW_H

#include "battle_display_continuation.h"

typedef struct BattleCommandQueueHost {
    BattleDisplayChild queue_rows;
    void (*queue_return)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *);
    BattleDisplayChild first_upload;
    int (*second_upload)(Interp816 *, uint32_t, uint8_t);
    bool (*turn_display_owned)(uint32_t, InterpPreOpcodeHook);
} BattleCommandQueueHost;

typedef struct BattleCommandDrawHost {
    bool (*tile_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*loop_owned)(uint32_t, InterpPreOpcodeHook);
    BattleDisplayChild resume_queue;
    bool (*resume_upkeep)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, int *, uint16_t, uint32_t, uint8_t);
    bool (*counter_wait_owned)(uint32_t, InterpPreOpcodeHook);
} BattleCommandDrawHost;

bool Lufia2ResumeBattleCommandQueue(const BattleCommandQueueHost *host,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleCommandDraw(const BattleCommandDrawHost *host,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);

#endif
