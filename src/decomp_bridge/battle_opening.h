#ifndef LUFIA2_BATTLE_OPENING_H
#define LUFIA2_BATTLE_OPENING_H

#include "battle_command_continuation.h"

typedef struct BattleOpeningHost {
    bool (*frame_upkeep)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, int *, uint16_t, uint32_t, uint8_t);
    bool (*resume_sprites)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool (*refresh_turn)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, int *, uint16_t, uint32_t, uint32_t);
    bool (*command_queue)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*queue_rows)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*resume_decompression)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool (*background_boundary_ready)(const CpuState *, uint32_t, unsigned, long, long,
        bool (*)(uint32_t, InterpPreOpcodeHook));
    bool (*owns_background_hook)(uint32_t, InterpPreOpcodeHook);
} BattleOpeningHost;

bool Lufia2ResumeBattleSetupWait(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleSetupExit(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleOpeningFrame(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, uint16_t stack, uint32_t return_address);

bool Lufia2ResumeBattleBackgroundReturn(const BattleOpeningHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

bool Lufia2RunBattleOpeningScheduler(const BattleOpeningHost *host, const BattleCommandContinuation *command,
    uint32_t entry, CpuState *cpu, uint32_t *pc, long *steps, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);

#endif
