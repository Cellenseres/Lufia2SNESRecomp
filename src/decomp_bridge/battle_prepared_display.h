#ifndef LUFIA2_BATTLE_PREPARED_DISPLAY_H
#define LUFIA2_BATTLE_PREPARED_DISPLAY_H

#include "battle_display_continuation.h"
#include "map_graphics_continuation.h"

typedef struct BattlePreparedDisplayHost {
    BattleDisplayChild queue_rows;
    bool (*resume_upkeep)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *,
        int *, uint16_t, uint32_t, uint8_t);
    MapDecompressionContinuation resume_decompression;
    bool (*resume_sprites)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    BattleDisplayChild resume_sprite_records;
    bool (*fill_party_grid)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
} BattlePreparedDisplayHost;

bool Lufia2RunBattleCommandBoundary(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode, uint32_t target);
bool Lufia2ResumeBattleTilemapQueue(BattleDisplayChild queue_rows, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t target, uint32_t call_site);
bool Lufia2ResumeBattleDisplayCommand(const BattlePreparedDisplayHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattlePreparedCommand(const BattlePreparedDisplayHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
