#ifndef LUFIA2_MENU_CURSOR_SPAN_SUPPORT_H
#define LUFIA2_MENU_CURSOR_SPAN_SUPPORT_H

#include <string.h>

#include "buffer_span_bus.h"
#include "frame_returns.h"
#include "native_span_bus.h"
#include "native_span_clock.h"
#include "snes/snes.h"

extern Snes *g_snes;

static inline bool MenuCursorReady(const Interp816 *registers, const CpuState *cpu,
    unsigned step_budget, bool byte_index, bool byte_accumulator, bool width_neutral,
    uint32_t pc, uint32_t end_pc) {
    return cpu && cpu->ram && g_snes && cpu->ram == g_snes->ram && !registers->e &&
        registers->xf == byte_index && (!byte_index || (registers->x <= 0xffu && registers->y <= 0xffu)) &&
        step_budget && !registers->waiting && !registers->stopped && !registers->irqWanted &&
        !registers->nmiWanted && (width_neutral || registers->mf == byte_accumulator) &&
        (pc + 1u >= end_pc || Lufia2DecompFrameRangeQuiet(pc + 1u, end_pc));
}

static inline const Cart *MenuCursorRom(const Interp816 *registers, uint32_t pc, uint8_t opcode,
    uint32_t entry, const char *bytes, unsigned size) {
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = pc - entry;
    if (!cart || offset < delta)
        return NULL;
    const unsigned first = offset - delta;
    return cart->romSize >= first + size && !memcmp(cart->rom + first, bytes, size) ? cart : NULL;
}

static inline int CompleteMenuCursorSpan(const NativeSpanState *span, long *step_count) {
    if (!span->instructions)
        return 0;
    *step_count = span->progress ? span->instructions - span->progress
                                  : *step_count + span->instructions - 1;
    return (int)span->cycles;
}

/* Calls, returns and the table jump start their own phase: the interpreter loop
 * takes its call and menu-return decisions from the first opcode of a span. */
int Lufia2DecompRunMenuCursorInputSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                              uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                              unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunMenuCursorSlideStartSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                   uint8_t opcode, uint64_t dynamic_epoch,
                                                   uint64_t write_epoch, unsigned step_budget,
                                                   long *step_count, const uint64_t *deadline);

#endif
