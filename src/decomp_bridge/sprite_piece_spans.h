#ifndef LUFIA2_SPRITE_PIECE_SPANS_H
#define LUFIA2_SPRITE_PIECE_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int RunBattleSpriteTileRecord(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleSpriteTileRecord(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleSpriteTileAdvance(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleSpriteTileAdvance(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleSpriteTileFar(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleSpriteTileFar(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleSpriteTileSetup(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleSpriteTileSetup(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int RunBattleSpriteTileFinish(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunBattleSpriteTileFinish(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpritePieceOffsets(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch);

int Lufia2DecompRunSpritePiecePosition(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpritePieceTile(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch);

int Lufia2DecompRunSpritePieceHighWord(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch);

int Lufia2DecompRunSpritePieceFinish(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch, long room, long *tail_steps);

#endif
