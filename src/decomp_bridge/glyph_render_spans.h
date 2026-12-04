#ifndef LUFIA2_GLYPH_RENDER_SPANS_H
#define LUFIA2_GLYPH_RENDER_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunMenuGlyph(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long room, long *tail_steps);

int Lufia2DecompRunMenuGlyphVariant(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleGlyphSpan(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget,
    long *step_count);

int Lufia2DecompRunMenuStringPointer(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count);

#endif
