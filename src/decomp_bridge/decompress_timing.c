#include "decompress_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_DECOMPRESS_STEPS) || defined(LUFIA2_HAVE_NATIVE_DECOMPRESS_REFERENCE_STEPS)
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/decompress_steps.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

static bool DecompressClockWindowSupported(const CpuState *cpu, uint32_t entry,
    unsigned budget, bool advance) {
    if (!g_snes || !budget)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
        (!advance || g_snes->hPos <= LUFIA2_HDMA_START_POSITION)
        ? LUFIA2_HDMA_START_POSITION : LUFIA2_SCANLINE_CLOCKS;
    if (budget < fence && Lufia2BridgeTimedStepWindowSupported(cpu, entry,
            0x1ffbu, true, fence - budget - 1u, budget))
        return true;
    return Lufia2BridgeOpcodeWindowSupported(cpu, entry, budget, 0x1ffbu, true, false);
}

static void BeginDecompressSpan(FixedSpanClock *span, CpuState *cpu,
    const FixedSpanOpcode *timing, unsigned count) {
    *span = (FixedSpanClock){.cpu = cpu, .bank = 0x800000u, .timing = timing, .count = count};
}

#if defined(LUFIA2_HAVE_NATIVE_DECOMPRESS_STEPS)
enum {
    DECOMPRESS_PHASE_BUDGET = 384u,
    DECOMPRESS_FLAG_BUDGET = 512u,
    DECOMPRESS_ADVANCE_BUDGET = 320u,
    DECOMPRESS_COPY_BYTE_BUDGET = 96u,
    DECOMPRESS_COPY_END_BUDGET = 192u
};

typedef struct DecompressClock {
    CpuState *cpu;
    FixedSpanClock span;
    FixedSpanOpcode timing[16];
    unsigned count, opcodes, progress_mask, stage;
    uint16_t mirror, next_destination, destination_end;
    bool symbol, source_wrap, negative;
    bool flagged, advance, reference, flags_done;
} DecompressClock;

bool Lufia2DecompressStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2DecompressStepHook &&
        (pc == 0x808eefu || pc == 0x808f93u ||
         pc == 0x808efau || pc == 0x808f9eu ||
         pc == 0x808f66u || pc == 0x80900au ||
         pc == 0x808f40u || pc == 0x808fe4u ||
         pc == 0x808f14u || pc == 0x808fb8u);
}

static bool DecompressAdvanceHookOwned(uint32_t pc,
    void (*hook)(CpuState *, uint32_t)) {
    return (pc == 0x808f14u || pc == 0x808fb8u) &&
        hook == Lufia2DecompressStepHook;
}

static bool DecompressHooksAllowed(const CpuState *cpu, uint32_t entry,
    uint32_t first, uint32_t mirror) {
    if (first == 0x808eefu)
        return Lufia2DecompFrameRangeQuiet(entry + 1u, entry + 11u) &&
            (cpu->Y != 0xffffu || Lufia2DecompFrameRangeQuiet(
                0x808f24u + mirror, 0x808f2bu + mirror));
    if (first == 0x808efau)
        return Lufia2DecompFrameRangeQuiet(entry + 1u, 0x808f10u + mirror);
    if (first == 0x808f66u)
        return Lufia2DecompFrameRangeQuiet(entry + 1u, entry + 9u);
    if (first == 0x808f40u)
        return Lufia2DecompFrameRangeQuiet(entry + 1u, entry + 4u) &&
            Lufia2DecompFrameRangeAllows(0x808f10u + mirror,
                0x808f32u + mirror, DecompressAdvanceHookOwned);
    return Lufia2DecompFrameRangeQuiet(entry + 1u, 0x808f32u + mirror);
}

static void DecompressClockAppend(DecompressClock *clock,
    uint16_t pc, uint8_t fetched, uint8_t cycles, uint8_t data_bytes) {
    assert(clock->count < sizeof clock->timing / sizeof *clock->timing);
    clock->timing[clock->count++] = (FixedSpanOpcode){
        (uint16_t)(pc + clock->mirror), fetched, cycles, data_bytes};
}

static void DecompressClockCollect(DecompressClock *clock) {
    assert(clock->opcodes + clock->count <= 16u);
    clock->progress_mask |= clock->span.progress_mask << clock->opcodes;
    clock->opcodes += clock->count;
    clock->count = 0u;
}

static void DecompressSymbolTail(DecompressClock *clock) {
    const bool at_end = clock->next_destination == clock->destination_end;
    DecompressClockAppend(clock, 0x8f04u, 2u, at_end ? 3u : 2u, 0u);
    if (!at_end) {
        DecompressClockAppend(clock, 0x8f06u, 1u, 2u, 0u);
        DecompressClockAppend(clock, 0x8f07u, 2u,
            clock->source_wrap ? 2u : 3u, 0u);
        if (clock->source_wrap) {
            DecompressClockAppend(clock, 0x8f09u, 3u, 3u, 0u);
            DecompressClockAppend(clock, 0x8f0cu, 2u, 5u, 2u);
            DecompressClockAppend(clock, 0x8f0eu, 2u, 3u, 0u);
        }
    }
}

static void DecompressFlagClockPrepare(DecompressClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count)
        return;
    DecompressClockCollect(clock);
    if (!clock->stage) {
        DecompressClockAppend(clock, 0x8f42u, 2u,
            clock->reference ? 2u : 3u, 0u);
        if (clock->reference) {
            clock->stage = 4u;
        } else {
            DecompressClockAppend(clock, 0x8f10u, 3u, 6u, 1u);
            DecompressClockAppend(clock, 0x8f13u, 1u, 2u, 0u);
            DecompressClockAppend(clock, 0x8f14u, 2u, 4u, 2u);
            clock->stage = 1u;
        }
    } else if (clock->stage == 1u) {
        const bool at_end = clock->next_destination == clock->destination_end;
        DecompressClockAppend(clock, 0x8f16u, 2u, at_end ? 3u : 2u, 0u);
        if (at_end) {
            clock->stage = 4u;
        } else {
            DecompressClockAppend(clock, 0x8f18u, 1u, 2u, 0u);
            DecompressClockAppend(clock, 0x8f19u, 2u,
                clock->source_wrap ? 3u : 2u, 0u);
            if (clock->source_wrap) {
                DecompressClockAppend(clock, 0x8f2bu, 3u, 3u, 0u);
                DecompressClockAppend(clock, 0x8f2eu, 2u, 5u, 2u);
                DecompressClockAppend(clock, 0x8f30u, 2u, 3u, 0u);
            }
            DecompressClockAppend(clock, 0x8f1bu, 2u, 5u, 2u);
            clock->stage = 2u;
        }
    } else if (clock->stage == 2u) {
        DecompressClockAppend(clock, 0x8f1du, 2u,
            clock->flags_done ? 2u : 3u, 0u);
        if (clock->flags_done)
            DecompressClockAppend(clock, 0x8f1fu, 2u, 3u, 0u);
        clock->stage = 4u;
    } else {
        clock->stage = 3u;
        return;
    }
    BeginDecompressSpan(&clock->span, clock->cpu, clock->timing, clock->count);
}

static void DecompressClockPrepare(DecompressClock *clock) {
    if (clock->flagged || clock->advance) {
        DecompressFlagClockPrepare(clock);
        return;
    }
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count)
        return;
    DecompressClockCollect(clock);
    if (!clock->symbol) {
        clock->stage = 3u;
        return;
    }
    if (!clock->stage) {
        DecompressClockAppend(clock, 0x8efcu, 2u,
            clock->negative ? 3u : 2u, 0u);
        if (!clock->negative) {
            DecompressClockAppend(clock, 0x8efeu, 3u, 6u, 1u);
            DecompressClockAppend(clock, 0x8f01u, 1u, 2u, 0u);
            DecompressClockAppend(clock, 0x8f02u, 2u, 4u, 2u);
        }
        clock->stage = 1u;
    } else if (clock->stage == 1u && !clock->negative) {
        DecompressSymbolTail(clock);
        clock->stage = 2u;
    } else {
        clock->stage = 3u;
        return;
    }
    BeginDecompressSpan(&clock->span, clock->cpu, clock->timing, clock->count);
}

static uint8_t DecompressClockRead(void *context, uint32_t address) {
    DecompressClock *clock = context;
    DecompressClockPrepare(clock);
    assert(clock->stage != 3u);
    BeginFixedSpanOpcode(&clock->span);
    const unsigned opcode = clock->span.index;
    const unsigned remaining = clock->span.remaining;
    const uint16_t pc = clock->span.timing[opcode].pc;
    const uint8_t value = FixedSpanRead(&clock->span, address);
    if (clock->flagged && !clock->stage && remaining == 2u)
        clock->reference = (value & 0x80u) != 0u;
    if ((clock->flagged || clock->advance) && clock->stage == 1u &&
        pc == (uint16_t)(0x8f14u + clock->mirror)) {
        if (remaining == 2u)
            clock->destination_end = value;
        else
            clock->destination_end |= (uint16_t)value << 8;
    }
    if ((clock->flagged || clock->advance) && clock->stage == 2u &&
        pc == (uint16_t)(0x8f1bu + clock->mirror) && remaining == 2u)
        clock->flags_done = value == 1u;
    if (clock->symbol && !clock->stage && !clock->span.remaining)
        clock->negative = (value & 0x80u) != 0u;
    if (clock->symbol && clock->stage == 1u && opcode == 3u) {
        if (remaining == 2u)
            clock->destination_end = value;
        else
            clock->destination_end |= (uint16_t)value << 8;
    }
    return value;
}

static void DecompressClockWrite(void *context, uint32_t address, uint8_t value) {
    DecompressClock *clock = context;
    DecompressClockPrepare(clock);
    assert(clock->stage != 3u);
    FixedSpanWrite(&clock->span, address, value);
}

static void DecompressControlTiming(DecompressClock *clock) {
    DecompressClockAppend(clock, 0x8eefu, 2u, 6u, 4u);
    DecompressClockAppend(clock, 0x8ef1u, 1u, 2u, 0u);
    DecompressClockAppend(clock, 0x8ef2u, 2u, clock->source_wrap ? 3u : 2u, 0u);
    if (clock->source_wrap) {
        DecompressClockAppend(clock, 0x8f24u, 3u, 3u, 0u);
        DecompressClockAppend(clock, 0x8f27u, 2u, 5u, 2u);
        DecompressClockAppend(clock, 0x8f29u, 2u, 3u, 0u);
    }
    DecompressClockAppend(clock, 0x8ef4u, 2u, 3u, 1u);
    DecompressClockAppend(clock, 0x8ef6u, 2u, 2u, 0u);
    DecompressClockAppend(clock, 0x8ef8u, 2u, 3u, 1u);
}

static void DecompressCopyTiming(DecompressClock *clock) {
    DecompressClockAppend(clock, 0x8f66u, 3u, 7u, 2u);
    if (!clock->cpu->A) {
        DecompressClockAppend(clock, 0x8f69u, 1u, 2u, 0u);
        DecompressClockAppend(clock, 0x8f6au, 1u, 5u, 2u);
        DecompressClockAppend(clock, 0x8f6bu, 2u, 3u, 0u);
        DecompressClockAppend(clock, 0x8f6du, 2u, 3u, 0u);
    }
}

static bool DecompressClockSupported(const CpuState *cpu, uint32_t entry) {
    const uint32_t mirror = cpu->DB == 0x7fu ? 0xa4u : 0u;
    if (cpu->DB != 0x7eu && cpu->DB != 0x7fu)
        return false;
    const uint32_t first = entry - mirror;
    const bool copy = first == 0x808f66u;
    bool flagged = false, advance = false;
#if defined(LUFIA2_HAVE_NATIVE_DECOMPRESS_FLAG_STEPS)
    flagged = first == 0x808f40u;
    advance = first == 0x808f14u;
#endif
    const unsigned budget = copy
        ? (cpu->A ? DECOMPRESS_COPY_BYTE_BUDGET : DECOMPRESS_COPY_END_BUDGET)
        : flagged ? DECOMPRESS_FLAG_BUDGET
        : advance ? DECOMPRESS_ADVANCE_BUDGET : DECOMPRESS_PHASE_BUDGET;
    if ((!copy && !flagged && !advance &&
            first != 0x808eefu && first != 0x808efau) ||
        cpu->D || cpu->_flag_D || cpu->x_flag || cpu->m_flag != !copy ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->master_cycles > UINT64_MAX - budget ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    if (!cpu->ram || (!copy &&
        (cpu->ram[0x5du] || cpu->ram[0x5eu] ||
         cpu->ram[0x5fu] < 0x80u || cpu->ram[0x5fu] >= 0xd0u ||
         cpu->Y < 0x8000u)) ||
        ((first == 0x808efau || flagged) && cpu->X < 0x2000u))
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    if (refresh_phase >= 1364u || refresh_clock != cpu->master_cycles ||
        !g_snes || g_snes->vPos >= 262u)
        return false;
    if (!DecompressHooksAllowed(cpu, entry, first, mirror))
        return false;
    return DecompressClockWindowSupported(cpu, entry, budget, advance);
}

void Lufia2DecompressStepHook(CpuState *cpu, uint32_t entry) {
    if (!DecompressClockSupported(cpu, entry))
        return;
    DecompressClock clock = {0};
    clock.cpu = cpu;
    clock.mirror = cpu->DB == 0x7fu ? 0xa4u : 0u;
    clock.source_wrap = cpu->Y == 0xffffu;
    clock.next_destination = (uint16_t)(cpu->X + 1u);
    const uint32_t first = entry - clock.mirror;
#if defined(LUFIA2_HAVE_NATIVE_DECOMPRESS_FLAG_STEPS)
    clock.flagged = first == 0x808f40u;
    clock.advance = first == 0x808f14u;
#endif
    if (clock.flagged) {
        DecompressClockAppend(&clock, 0x8f40u, 2u, 5u, 2u);
    } else if (clock.advance) {
        clock.next_destination = cpu->X;
        clock.stage = 1u;
        DecompressClockAppend(&clock, 0x8f14u, 2u, 4u, 2u);
    } else if (first == 0x808eefu)
        DecompressControlTiming(&clock);
    else if (first == 0x808efau) {
        clock.symbol = true;
        DecompressClockAppend(&clock, 0x8efau, 2u, 6u, 4u);
    } else
        DecompressCopyTiming(&clock);
    BeginDecompressSpan(&clock.span, cpu, clock.timing, clock.count);
    const Lufia2Memory memory = {
        DecompressClockRead, DecompressClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
#if defined(LUFIA2_HAVE_NATIVE_DECOMPRESS_FLAG_STEPS)
    if (clock.flagged)
        result = Lufia2DecompressFlagStep(&memory, &state, entry);
    else if (clock.advance)
        result = Lufia2DecompressAdvanceStep(&memory, &state, entry);
    else
#endif
        result = first == 0x808eefu
            ? Lufia2DecompressControlStep(&memory, &state, entry)
            : clock.symbol ? Lufia2DecompressSymbolStep(&memory, &state, entry)
            : Lufia2DecompressCopyByteStep(&memory, &state, entry);
    assert(!clock.span.remaining);
    while (clock.stage != 3u) {
        DecompressClockPrepare(&clock);
        assert(!clock.span.remaining);
    }
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && clock.opcodes <= 16u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.opcodes, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_DECOMPRESS_REFERENCE_STEPS)
typedef enum DecompressReferencePhase {
    DECOMPRESS_REFERENCE_HEADER,
    DECOMPRESS_LONG_REFERENCE,
    DECOMPRESS_COPY_SETUP
} DecompressReferencePhase;

bool Lufia2DecompressReferenceHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2DecompressReferenceHook &&
        (pc == 0x808f44u || pc == 0x808fe8u ||
         pc == 0x808f6fu || pc == 0x809013u ||
         pc == 0x808f5cu || pc == 0x809000u);
}

static bool ReferenceHooksAllow(const CpuState *cpu,
    DecompressReferencePhase phase) {
    const uint32_t mirror = cpu->DB == 0x7fu ? 0xa4u : 0u;
    const uint32_t first = phase == DECOMPRESS_REFERENCE_HEADER ? 0x808f44u :
        phase == DECOMPRESS_LONG_REFERENCE ? 0x808f6fu : 0x808f5cu;
    const uint32_t end = phase == DECOMPRESS_REFERENCE_HEADER ? 0x808f5cu :
        phase == DECOMPRESS_LONG_REFERENCE ? 0x808f93u : 0x808f66u;
    if (!Lufia2DecompFrameRangeAllows(first + mirror, end + mirror,
            Lufia2DecompressReferenceHookOwned))
        return false;
    if (phase == DECOMPRESS_COPY_SETUP || cpu->Y != 0xffffu)
        return true;
    const uint32_t rollover =
        phase == DECOMPRESS_REFERENCE_HEADER ? 0x808f32u : 0x808f39u;
    return Lufia2DecompFrameRangeAllows(rollover + mirror,
        rollover + mirror + 7u, Lufia2DecompressReferenceHookOwned);
}

typedef struct DecompressReferenceClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[32];
    unsigned count, opcodes, progress_mask, stage;
    uint16_t mirror;
    DecompressReferencePhase phase;
    bool long_form;
} DecompressReferenceClock;

static void ReferenceAppend(DecompressReferenceClock *clock,
    uint16_t pc, uint8_t fetched, uint8_t cycles, uint8_t data_bytes) {
    assert(clock->count < sizeof clock->timing / sizeof *clock->timing);
    clock->timing[clock->count++] = (FixedSpanOpcode){
        (uint16_t)(pc + clock->mirror), fetched, cycles, data_bytes};
}

static void ReferenceNext(DecompressReferenceClock *clock,
    uint16_t increment, uint16_t branch, uint16_t rollover, bool wraps) {
    ReferenceAppend(clock, increment, 1u, 2u, 0u);
    ReferenceAppend(clock, branch, 2u, wraps ? 3u : 2u, 0u);
    if (wraps) {
        ReferenceAppend(clock, rollover, 3u, 3u, 0u);
        ReferenceAppend(clock, (uint16_t)(rollover + 3u), 2u, 5u, 2u);
        ReferenceAppend(clock, (uint16_t)(rollover + 5u), 2u, 3u, 0u);
    }
}

static void ReferenceHeaderTiming(DecompressReferenceClock *clock, bool wraps) {
    ReferenceNext(clock, 0x8f44u, 0x8f45u, 0x8f32u, wraps);
    ReferenceAppend(clock, 0x8f47u, 1u, 3u, 0u);
    ReferenceAppend(clock, 0x8f48u, 2u, 6u, 4u);
    ReferenceAppend(clock, 0x8f4au, 2u, 2u, 0u);
}

static void ReferenceLongTiming(DecompressReferenceClock *clock, bool wraps) {
    ReferenceAppend(clock, 0x8f6fu, 2u, 6u, 4u);
    ReferenceAppend(clock, 0x8f71u, 1u, 4u, 2u);
    ReferenceAppend(clock, 0x8f72u, 1u, 2u, 0u);
    ReferenceNext(clock, 0x8f73u, 0x8f74u, 0x8f39u, wraps);
    ReferenceAppend(clock, 0x8f76u, 2u, 6u, 4u);
    ReferenceAppend(clock, 0x8f78u, 2u, 3u, 1u);
    ReferenceAppend(clock, 0x8f7au, 2u, 2u, 0u);
    ReferenceAppend(clock, 0x8f7cu, 1u, 2u, 0u);
    ReferenceAppend(clock, 0x8f7du, 1u, 2u, 0u);
    ReferenceAppend(clock, 0x8f7eu, 2u, 3u, 1u);
    ReferenceAppend(clock, 0x8f80u, 2u, 3u, 0u);
    ReferenceAppend(clock, 0x8f82u, 1u, 2u, 0u);
    for (uint16_t pc = 0x8f83u; pc <= 0x8f86u; ++pc)
        ReferenceAppend(clock, pc, 1u, 2u, 0u);
    ReferenceAppend(clock, 0x8f87u, 3u, 3u, 0u);
    ReferenceAppend(clock, 0x8f8au, 2u, 7u, 4u);
    ReferenceAppend(clock, 0x8f8cu, 1u, 2u, 0u);
    ReferenceAppend(clock, 0x8f8du, 2u, 7u, 4u);
    ReferenceAppend(clock, 0x8f8fu, 1u, 2u, 0u);
    ReferenceAppend(clock, 0x8f90u, 1u, 5u, 2u);
    ReferenceAppend(clock, 0x8f91u, 2u, 3u, 0u);
    clock->stage = 1u;
}

static void ReferenceSetupTiming(DecompressReferenceClock *clock) {
    ReferenceAppend(clock, 0x8f5cu, 2u, 4u, 2u);
    ReferenceAppend(clock, 0x8f5eu, 1u, 4u, 2u);
    ReferenceAppend(clock, 0x8f5fu, 1u, 2u, 0u);
    ReferenceAppend(clock, 0x8f60u, 1u, 2u, 0u);
    ReferenceAppend(clock, 0x8f61u, 2u, 4u, 2u);
    ReferenceAppend(clock, 0x8f63u, 1u, 2u, 0u);
    ReferenceAppend(clock, 0x8f64u, 2u, 4u, 2u);
    clock->stage = 1u;
}

static void ReferencePrepare(DecompressReferenceClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count)
        return;
    assert(clock->opcodes + clock->count <= 32u);
    clock->progress_mask |= clock->span.progress_mask << clock->opcodes;
    clock->opcodes += clock->count;
    clock->count = 0u;
    if (clock->stage) {
        clock->stage = 2u;
        return;
    }
    ReferenceAppend(clock, 0x8f4cu, 2u, clock->long_form ? 3u : 2u, 0u);
    if (!clock->long_form) {
        ReferenceAppend(clock, 0x8f4eu, 1u, 2u, 0u);
        ReferenceAppend(clock, 0x8f4fu, 2u, 3u, 1u);
        ReferenceAppend(clock, 0x8f51u, 2u, 6u, 4u);
        ReferenceAppend(clock, 0x8f53u, 2u, 3u, 0u);
        for (uint16_t pc = 0x8f55u; pc <= 0x8f58u; ++pc)
            ReferenceAppend(clock, pc, 1u, 2u, 0u);
        ReferenceAppend(clock, 0x8f59u, 3u, 3u, 0u);
    }
    clock->stage = 1u;
    BeginDecompressSpan(&clock->span, clock->span.cpu, clock->timing, clock->count);
}

static uint8_t ReferenceRead(void *context, uint32_t address) {
    DecompressReferenceClock *clock = context;
    ReferencePrepare(clock);
    assert(clock->stage != 2u);
    BeginFixedSpanOpcode(&clock->span);
    const uint16_t pc = clock->span.timing[clock->span.index].pc;
    const unsigned remaining = clock->span.remaining;
    const uint8_t value = FixedSpanRead(&clock->span, address);
    if (clock->phase == DECOMPRESS_REFERENCE_HEADER && !clock->stage &&
        pc == (uint16_t)(0x8f48u + clock->mirror) && remaining == 1u)
        clock->long_form = (value & 0x0fu) == 0u;
    return value;
}

static void ReferenceWrite(void *context, uint32_t address, uint8_t value) {
    DecompressReferenceClock *clock = context;
    ReferencePrepare(clock);
    assert(clock->stage != 2u);
    FixedSpanWrite(&clock->span, address, value);
}

static bool ReferenceClockSupported(const CpuState *cpu, uint32_t entry,
    DecompressReferencePhase *phase) {
    if (cpu->DB != 0x7eu && cpu->DB != 0x7fu)
        return false;
    const uint32_t first = entry - (cpu->DB == 0x7fu ? 0xa4u : 0u);
    if (first == 0x808f44u)
        *phase = DECOMPRESS_REFERENCE_HEADER;
    else if (first == 0x808f6fu)
        *phase = DECOMPRESS_LONG_REFERENCE;
    else if (first == 0x808f5cu)
        *phase = DECOMPRESS_COPY_SETUP;
    else
        return false;
    const bool setup = *phase == DECOMPRESS_COPY_SETUP;
    const unsigned budget = setup ? 256u :
        *phase == DECOMPRESS_LONG_REFERENCE ? 768u : 512u;
    if (cpu->D || cpu->_flag_D || cpu->x_flag || cpu->m_flag != !setup ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->master_cycles > UINT64_MAX - budget ||
        cpu->coprocessor_master_cycles != cpu->master_cycles || !cpu->ram)
        return false;
    if (!setup && (cpu->ram[0x5du] || cpu->ram[0x5eu] ||
        cpu->ram[0x5fu] < 0x80u || cpu->ram[0x5fu] >= 0xd0u ||
        cpu->Y < 0x8000u ||
        (cpu->Y == 0xffffu && cpu->ram[0x5fu] == 0xcfu)))
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    if (refresh_phase >= 1364u || refresh_clock != cpu->master_cycles ||
        !g_snes || g_snes->vPos >= 262u)
        return false;
    return DecompressClockWindowSupported(cpu, entry, budget, false) &&
        ReferenceHooksAllow(cpu, *phase);
}

void Lufia2DecompressReferenceHook(CpuState *cpu, uint32_t entry) {
    DecompressReferencePhase phase;
    if (!ReferenceClockSupported(cpu, entry, &phase))
        return;
    DecompressReferenceClock clock = {0};
    clock.phase = phase;
    clock.mirror = cpu->DB == 0x7fu ? 0xa4u : 0u;
    if (phase == DECOMPRESS_REFERENCE_HEADER)
        ReferenceHeaderTiming(&clock, cpu->Y == 0xffffu);
    else if (phase == DECOMPRESS_LONG_REFERENCE)
        ReferenceLongTiming(&clock, cpu->Y == 0xffffu);
    else
        ReferenceSetupTiming(&clock);
    BeginDecompressSpan(&clock.span, cpu, clock.timing, clock.count);
    const Lufia2Memory memory = {ReferenceRead, ReferenceWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = phase == DECOMPRESS_REFERENCE_HEADER
        ? Lufia2DecompressReferenceStep(&memory, &state, entry)
        : phase == DECOMPRESS_LONG_REFERENCE
        ? Lufia2DecompressLongReferenceStep(&memory, &state, entry)
        : Lufia2DecompressSetupCopyStep(&memory, &state, entry);
    assert(!clock.span.remaining);
    while (clock.stage != 2u) {
        ReferencePrepare(&clock);
        assert(!clock.span.remaining);
    }
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && clock.opcodes <= 27u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.opcodes, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif
