#ifndef LUFIA2_BATTLE_QUEUE_TRANSFER_H
#define LUFIA2_BATTLE_QUEUE_TRANSFER_H

#include "battle_target_continuation.h"
#include "direct_rom_tail.h"

typedef struct BattleQueueTransferHost {
    bool (*owns_hook)(uint32_t, InterpPreOpcodeHook);
    bool (*run_tail)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *,
        int *, const DirectRomStep *, unsigned);
} BattleQueueTransferHost;

bool Lufia2RunBattleQueueSearch(bool (*owns_hook)(uint32_t, InterpPreOpcodeHook),
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
void Lufia2RunBattleQueueReturn(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch);
bool Lufia2RunBattleFirstUpload(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
int Lufia2RunBattleSecondUploadJsl(Interp816 *registers, uint32_t pc, uint8_t opcode);
bool Lufia2RunBattleQueueRows(const BattleQueueTransferHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);

typedef struct BattleQueueUploadHost {
    const BattleQueueTransferHost *queue;
    BattleTargetHookOwner owns_display_hook;
    BattleTargetStep resume_owner;
    BattleTargetUpkeep resume_upkeep;
    BattleTargetHookOwner owns_frame_decision;
    BattleTargetHookOwner owns_counter_wait;
    int (*frame_opcode)(Interp816 *, uint32_t, uint8_t);
} BattleQueueUploadHost;

bool Lufia2ResumeSecondBattleQueue(const BattleQueueUploadHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeTargetDisplayUpload(const BattleQueueUploadHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
