#ifndef LUFIA2_RENDER_TIMING_SPANS_H
#define LUFIA2_RENDER_TIMING_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunOamHide(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch);

int Lufia2DecompRunMenuTileClear(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch);

int Lufia2DecompRunMenuTileBlock(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch);

int Lufia2DecompRunBattleOamHideBoundaries(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunFieldOamReset(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilePair(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilePair(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilePairAdvance(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilePairAdvance(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunGlyphBufferFill(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleBackgroundTileFill(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, long *extra_steps);

int RunBattleTileBlockRow(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTileBlockRow(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTileBlockColumn(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTileBlockColumn(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTileBlockBoundaries(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTileBlockBoundaries(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleSpriteEdges(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleSpriteFrameBegin(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleSpriteGroup(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleSpriteOverlayGroup(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleSpriteFrameExit(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSceneGlyphEntry(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSceneGlyphSelect(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSceneGlyphSetup(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSceneGlyphRow(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSceneGlyphReturn(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleGaugeFill(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattlePartyTilemapSlot(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattlePartyTilemapSlot(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattlePartyTilemapRecord(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattlePartyTilemapRecord(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattlePartyTilemapMultiply(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattlePartyTilemapMultiply(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattlePartyTilemapAttributes(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattlePartyTilemapAttributes(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilemapLayout(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilemapLayout(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilemapLayoutStyle(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilemapLayoutStyle(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilemapCount(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilemapCount(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilemapReturn(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilemapReturn(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilemapSetup(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilemapSetup(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilemapFixedStyle(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilemapFixedStyle(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleTilemapSelect(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleTilemapSelect(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteOverlayAssign(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteOverlayVisit(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleSpriteSelection(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleSpriteSelection(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleSingleSpriteStart(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleSingleSpriteStart(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattlePartyGridSetup(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattlePartyGridSetup(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

#endif
