#ifndef LUFIA2_BATTLE_PARTY_COMMAND_TILES_H
#define LUFIA2_BATTLE_PARTY_COMMAND_TILES_H

#include "battle_display_continuation.h"
#include "snes/interp_bridge.h"

typedef bool (*PartyCommandTileOwned)(uint32_t, InterpPreOpcodeHook);

typedef struct PartyCommandTileHost {
    PartyCommandTileOwned tile_owned;
    PartyCommandTileOwned queue_owned;
    PartyCommandTileOwned turn_display_owned;
    BattleDisplayChild queue_search;
    void (*queue_return)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *);
    BattleDisplayChild first_upload;
    int (*second_upload_call)(Interp816 *, uint32_t, uint8_t);
    BattleDisplayChild resume_second_queue;
    BattleDisplayChild queue_rows;
} PartyCommandTileHost;

bool Lufia2RunPartyCommandTileStart(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunPartyCommandTileLoop(const PartyCommandTileHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
