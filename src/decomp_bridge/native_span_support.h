#ifndef LUFIA2_NATIVE_SPAN_SUPPORT_H
#define LUFIA2_NATIVE_SPAN_SUPPORT_H

#include <string.h>

#include "buffer_span_bus.h"
#include "frame_returns.h"
#include "native_span_bus.h"
#include "native_span_clock.h"
#include "snes/snes.h"
#include "rom_code_guard.h"

extern Snes *g_snes;

static inline bool NativeSpanReady(const Interp816 *registers, const CpuState *cpu,
    unsigned step_budget, bool byte_index, bool byte_accumulator, bool width_neutral,
    uint32_t pc, uint32_t end_pc) {
    return cpu && cpu->ram && g_snes && cpu->ram == g_snes->ram && !registers->e &&
        registers->xf == byte_index && (!byte_index || (registers->x <= 0xffu && registers->y <= 0xffu)) &&
        step_budget && !registers->waiting && !registers->stopped && !registers->irqWanted &&
        !registers->nmiWanted && (width_neutral || registers->mf == byte_accumulator) &&
        (pc + 1u >= end_pc || Lufia2DecompFrameRangeQuiet(pc + 1u, end_pc));
}

static inline const Cart *NativeSpanRom(const Interp816 *registers, uint32_t pc, uint8_t opcode,
    uint32_t entry, const char *bytes, unsigned size) {
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = pc - entry;
    if (!cart || offset < delta)
        return NULL;
    const unsigned first = offset - delta;
    return cart->romSize >= first + size && !Lufia2CodeDiffers(cart, first, bytes, size) ? cart : NULL;
}

static inline NativeSpanState BeginNativeSpan(const CpuState *cpu, unsigned step_budget) {
    return (NativeSpanState){
        .budget = BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline),
        .steps = step_budget,
    };
}

static inline int CompleteNativeSpan(const NativeSpanState *span, long *step_count) {
    if (!span->instructions)
        return 0;
    *step_count = span->progress ? span->instructions - span->progress
                                  : *step_count + span->instructions - 1;
    return (int)span->cycles;
}

static inline bool NativeSpanClockAllows(const NativeSpanState *span, const CpuState *cpu, unsigned cycles) {
    return NativeSpanStepAllowed(span, cpu, cycles, *lufia2_native_span_timing.deadline);
}

static inline void NativeSpanFinishNearReturn(NativeSpanState *span, Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint64_t *read_epoch, uint64_t *write_epoch) {
    if (!NativeSpanClockAllows(span, cpu, 6u) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        return;

    Lufia2SpanFetch(registers, pc, 1u, span->instructions != 0u);
    const uint16_t low = registers->read(registers->mem, ++registers->sp);
    const uint16_t high = registers->read(registers->mem, ++registers->sp);
    NativeSpanStep(span, registers, cpu, 6u, (uint16_t)((high << 8 | low) + 1u));
    NativeSpanSyncProgress(span, cpu, read_epoch, write_epoch);
}

#endif
