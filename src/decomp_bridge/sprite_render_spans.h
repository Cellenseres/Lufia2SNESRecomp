#ifndef LUFIA2_SPRITE_RENDER_SPANS_H
#define LUFIA2_SPRITE_RENDER_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunSpriteOamClearSpan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, bool auto_quiescent);

int Lufia2DecompRunSpritePlaneClear(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long room, long *tail_steps);

int Lufia2DecompRunSpriteOamClearBoundary(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteOamBuildBoundary(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteFrameCall(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteAnimateBoundary(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteAnimationFramePointer(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteAnimationMarker(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteAnimationFinish(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunSpriteAnimationSlotSeed(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

#endif
