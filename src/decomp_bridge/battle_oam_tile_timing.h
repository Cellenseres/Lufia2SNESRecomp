#ifndef LUFIA2_BATTLE_OAM_TILE_TIMING_H
#define LUFIA2_BATTLE_OAM_TILE_TIMING_H

#include "cpu_state.h"
#include "frame_returns.h"

typedef struct BattleLeafCost {
    unsigned cycles;
    unsigned rom_bytes;
    unsigned ram_bytes;
} BattleLeafCost;

static inline uint64_t BattleLeafMaster(uint32_t entry, BattleLeafCost cost) {
    const unsigned internal = cost.cycles - cost.rom_bytes - cost.ram_bytes;
    return (uint64_t)cost.rom_bytes * cpu_region_speed(entry) +
        (uint64_t)cost.ram_bytes * 8u + (uint64_t)internal * 6u;
}

static inline unsigned BattleLeafClockRoom(uint32_t entry, BattleLeafCost cost) {
    const uint64_t master = BattleLeafMaster(entry, cost);
    return (unsigned)(master + 40u * (master / 1324u + 2u));
}

static inline void AccountBattleLeafBeforeReturn(CpuState *cpu, uint32_t entry,
    BattleLeafCost cost, unsigned return_stack_bytes) {
    cost.cycles -= 6u;
    --cost.rom_bytes;
    cost.ram_bytes -= return_stack_bytes;
    Lufia2DecompFrameReturnAccountOpcode(cpu, cost.cycles, BattleLeafMaster(entry, cost), true);
}


BattleLeafCost Lufia2BattleOamCost(unsigned count, unsigned alignment);
RecompReturn Lufia2TimedBattleLeaf(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedBattleSprites(CpuState *cpu, bool parent);
RecompReturn Lufia2TimedActionWork(CpuState *cpu, unsigned kind);
RecompReturn Lufia2TimedActionRecord(CpuState *cpu, unsigned kind);
RecompReturn Lufia2TimedFixedOamClear(CpuState *cpu);
RecompReturn Lufia2TimedFixedOamAppend(CpuState *cpu);
RecompReturn Lufia2TimedFixedTileBlock(CpuState *cpu);

#endif
