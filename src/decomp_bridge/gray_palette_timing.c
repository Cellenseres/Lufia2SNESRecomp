#include "gray_palette_timing.h"

#include "lufia2/battle.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_BATTLE_GRAY_BUFFER_API)
#include <string.h>

#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"

enum { GRAY_PALETTE_COLORS = 15u, GRAY_PALETTE_MAX_TAIL = 6u };

static const FixedSpanOpcode gray_palette_color[] = {
    {0xb54au, 2u, 3u, 0u},
    {0xb54cu, 2u, 3u, 1u},
    {0xb54eu, 2u, 2u, 0u},
    {0xb550u, 3u, 4u, 1u},
    {0xb553u, 2u, 2u, 0u},
    {0xb555u, 3u, 4u, 1u},
    {0xb558u, 2u, 3u, 0u},
    {0xb55au, 2u, 4u, 2u},
    {0xb55cu, 1u, 2u, 0u},
    {0xb55du, 1u, 2u, 0u},
    {0xb55eu, 1u, 2u, 0u},
    {0xb55fu, 1u, 2u, 0u},
    {0xb560u, 1u, 2u, 0u},
    {0xb561u, 2u, 3u, 0u},
    {0xb563u, 2u, 2u, 0u},
    {0xb565u, 3u, 5u, 2u},
    {0xb568u, 3u, 4u, 1u},
    {0xb56bu, 2u, 2u, 0u},
    {0xb56du, 3u, 4u, 1u},
    {0xb570u, 2u, 4u, 2u},
    {0xb572u, 2u, 3u, 0u},
    {0xb574u, 2u, 3u, 1u},
    {0xb576u, 1u, 2u, 0u},
    {0xb577u, 1u, 2u, 0u},
    {0xb578u, 2u, 2u, 0u},
    {0xb57au, 3u, 5u, 2u},
    {0xb57du, 3u, 4u, 1u},
    {0xb580u, 2u, 2u, 0u},
    {0xb582u, 3u, 4u, 1u},
    {0xb585u, 2u, 3u, 0u},
    {0xb587u, 1u, 2u, 0u},
    {0xb588u, 1u, 2u, 0u},
    {0xb589u, 2u, 4u, 2u},
    {0xb58bu, 3u, 5u, 2u},
    {0xb58eu, 2u, 3u, 0u},
    {0xb590u, 2u, 2u, 0u},
    {0xb592u, 1u, 3u, 0u},
    {0xb593u, 2u, 3u, 1u},
    {0xb595u, 2u, 3u, 1u},
    {0xb597u, 1u, 2u, 0u},
    {0xb598u, 1u, 2u, 0u},
    {0xb599u, 2u, 3u, 1u},
    {0xb59bu, 2u, 3u, 0u},
    {0xb59du, 1u, 2u, 0u},
    {0xb59eu, 1u, 2u, 0u},
    {0xb59fu, 1u, 2u, 0u},
    {0xb5a0u, 2u, 7u, 4u},
    {0xb5a2u, 1u, 6u, 2u},
};
static const FixedSpanOpcode write_buffer_begin[] = {
    {0xb308u, 1u, 2u, 0u},
    {0xb309u, 2u, 3u, 1u},
    {0xb30bu, 2u, 3u, 0u},
    {0xb30du, 1u, 3u, 0u},
    {0xb30eu, 1u, 2u, 0u},
    {0xb30fu, 1u, 2u, 0u},
    {0xb310u, 1u, 2u, 0u},
    {0xb311u, 1u, 2u, 0u},
    {0xb312u, 3u, 3u, 0u},
    {0xb315u, 2u, 4u, 2u},
    {0xb317u, 2u, 3u, 0u},
};
static const FixedSpanOpcode write_buffer_prefix[] = {
    {0xb319u, 1u, 2u, 0u},
    {0xb31au, 1u, 2u, 0u},
    {0xb31bu, 2u, 3u, 0u},
    {0xb31du, 4u, 6u, 2u},
    {0xb321u, 2u, 4u, 2u},
    {0xb323u, 3u, 6u, 2u},
};
static const FixedSpanOpcode write_buffer_after[] = {
    {0xb326u, 2u, 4u, 2u},
    {0xb328u, 3u, 7u, 2u},
    {0xb32bu, 2u, 3u, 0u},
    {0xb32du, 2u, 5u, 2u},
    {0xb32fu, 2u, 3u, 0u},
};
static const FixedSpanOpcode write_buffer_finish[] = {
    {0xb331u, 2u, 2u, 0u},
    {0xb333u, 2u, 3u, 1u},
};
static const FixedSpanOpcode to_buffer_begin[] = {
    {0xb336u, 1u, 2u, 0u},
    {0xb337u, 2u, 3u, 1u},
    {0xb339u, 2u, 3u, 0u},
    {0xb33bu, 1u, 3u, 0u},
    {0xb33cu, 1u, 2u, 0u},
    {0xb33du, 1u, 2u, 0u},
    {0xb33eu, 1u, 2u, 0u},
    {0xb33fu, 1u, 2u, 0u},
    {0xb340u, 3u, 3u, 0u},
    {0xb343u, 2u, 4u, 2u},
    {0xb345u, 2u, 3u, 0u},
};
static const FixedSpanOpcode to_buffer_prefix[] = {
    {0xb347u, 1u, 2u, 0u},
    {0xb348u, 1u, 2u, 0u},
    {0xb349u, 2u, 3u, 0u},
    {0xb34bu, 4u, 6u, 2u},
    {0xb34fu, 2u, 4u, 2u},
    {0xb351u, 3u, 6u, 2u},
};
static const FixedSpanOpcode to_buffer_after[] = {
    {0xb354u, 2u, 4u, 2u},
    {0xb356u, 3u, 3u, 0u},
    {0xb359u, 3u, 7u, 2u},
    {0xb35cu, 2u, 3u, 0u},
    {0xb35eu, 2u, 5u, 2u},
    {0xb360u, 2u, 3u, 0u},
};
static const FixedSpanOpcode to_buffer_finish[] = {
    {0xb362u, 2u, 2u, 0u},
    {0xb364u, 2u, 3u, 1u},
};
static const FixedSpanOpcode source_palette_begin[] = {
    {0xb367u, 1u, 2u, 0u},
    {0xb368u, 2u, 3u, 1u},
    {0xb36au, 2u, 3u, 0u},
    {0xb36cu, 1u, 3u, 0u},
    {0xb36du, 1u, 2u, 0u},
    {0xb36eu, 1u, 2u, 0u},
    {0xb36fu, 1u, 2u, 0u},
    {0xb370u, 1u, 2u, 0u},
    {0xb371u, 3u, 3u, 0u},
    {0xb374u, 2u, 4u, 2u},
    {0xb376u, 2u, 3u, 0u},
};
static const FixedSpanOpcode source_palette_prefix[] = {
    {0xb378u, 1u, 2u, 0u},
    {0xb379u, 1u, 2u, 0u},
    {0xb37au, 2u, 3u, 0u},
    {0xb37cu, 4u, 6u, 2u},
    {0xb380u, 2u, 4u, 2u},
    {0xb382u, 3u, 6u, 2u},
};
static const FixedSpanOpcode source_palette_after[] = {
    {0xb385u, 2u, 4u, 2u},
    {0xb387u, 4u, 6u, 2u},
    {0xb38bu, 2u, 3u, 0u},
    {0xb38du, 2u, 5u, 2u},
    {0xb38fu, 2u, 3u, 0u},
};
static const FixedSpanOpcode source_palette_finish[] = {
    {0xb391u, 2u, 2u, 0u},
    {0xb393u, 2u, 3u, 1u},
};

typedef struct GrayPalettePhasePlan {
    const FixedSpanOpcode *opcodes;
    unsigned count;
} GrayPalettePhasePlan;

typedef struct GrayPalettePlan {
    GrayPalettePhasePlan begin, prefix, after, finish;
    uint32_t entry, end;
    Lufia2ExecutionResult (*run)(const Lufia2Memory *, Lufia2CpuState *);
} GrayPalettePlan;

#define GRAY_PHASE(opcodes) {opcodes, sizeof opcodes / sizeof (opcodes)[0]}
static const GrayPalettePhasePlan color_plan = GRAY_PHASE(gray_palette_color);
static const GrayPalettePlan gray_palette_plans[LUFIA2_GRAY_PALETTE_OUTPUT_COUNT] = {
    [LUFIA2_GRAY_PALETTE_WRITE_BUFFER] = {
        .begin = GRAY_PHASE(write_buffer_begin),
        .prefix = GRAY_PHASE(write_buffer_prefix),
        .after = GRAY_PHASE(write_buffer_after),
        .finish = GRAY_PHASE(write_buffer_finish),
        .entry = 0x81b308u,
        .end = 0x81b336u,
        .run = Lufia2BattleWriteGrayPaletteBuffer,
    },
    [LUFIA2_GRAY_PALETTE_TO_BUFFER] = {
        .begin = GRAY_PHASE(to_buffer_begin),
        .prefix = GRAY_PHASE(to_buffer_prefix),
        .after = GRAY_PHASE(to_buffer_after),
        .finish = GRAY_PHASE(to_buffer_finish),
        .entry = 0x81b336u,
        .end = 0x81b367u,
        .run = Lufia2BattleGrayPaletteToBuffer,
    },
    [LUFIA2_GRAY_PALETTE_SOURCE] = {
        .begin = GRAY_PHASE(source_palette_begin),
        .prefix = GRAY_PHASE(source_palette_prefix),
        .after = GRAY_PHASE(source_palette_after),
        .finish = GRAY_PHASE(source_palette_finish),
        .entry = 0x81b367u,
        .end = 0x81b396u,
        .run = Lufia2BattleGraySourcePalette,
    },
};
#undef GRAY_PHASE

typedef enum GrayPalettePhase {
    GRAY_BEGIN, GRAY_PREFIX, GRAY_COLOR, GRAY_AFTER, GRAY_FINISH, GRAY_DONE
} GrayPalettePhase;

typedef struct GrayPaletteClock {
    FixedSpanClock span;
    const GrayPalettePlan *plan;
    GrayPalettePhase phase;
    unsigned remaining;
    FixedSpanOpcode last_color_tail[GRAY_PALETTE_MAX_TAIL];
} GrayPaletteClock;

static void SelectGrayPalettePhase(GrayPaletteClock *clock, GrayPalettePhasePlan plan) {
    clock->span.timing = plan.opcodes;
    clock->span.count = plan.count;
    clock->span.index = 0u;
}

static void AdvanceGrayPalette(GrayPaletteClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index < clock->span.count || clock->phase == GRAY_DONE)
            return;
        GrayPalettePhasePlan next;
        if (clock->phase == GRAY_BEGIN || clock->phase == GRAY_AFTER) {
            if (clock->phase == GRAY_AFTER && !--clock->remaining) {
                clock->phase = GRAY_FINISH;
                next = clock->plan->finish;
            } else {
                clock->phase = GRAY_PREFIX;
                next = clock->plan->prefix;
            }
        } else if (clock->phase == GRAY_PREFIX) {
            clock->phase = GRAY_COLOR;
            next = color_plan;
        } else if (clock->phase == GRAY_COLOR) {
            clock->phase = GRAY_AFTER;
            next = clock->plan->after;
            if (clock->remaining == 1u)
                next.opcodes = clock->last_color_tail;
        } else {
            clock->phase = GRAY_DONE;
            return;
        }
        SelectGrayPalettePhase(clock, next);
    }
}

static uint8_t GrayPaletteRead(void *context, uint32_t address) {
    GrayPaletteClock *clock = context;
    AdvanceGrayPalette(clock);
    return FixedSpanRead(&clock->span, address);
}

static void GrayPaletteWrite(void *context, uint32_t address, uint8_t value) {
    GrayPaletteClock *clock = context;
    AdvanceGrayPalette(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static bool GrayPaletteClockSupported(const CpuState *cpu, uint32_t entry,
    uint32_t end) {
    const unsigned budget = 32768u;
    if (cpu->D || cpu->_flag_D || cpu->x_flag || cpu->host_return_valid != 3u ||
        cpu->S < 0x1f20u || (cpu->DB & 0x7fu) >= 0x40u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false, LUFIA2_SCANLINE_CLOCKS - 1u, budget) ||
        cpu->ram[0x11] >= 16u || !Lufia2DecompFrameRangeQuiet(entry, end) ||
        !Lufia2DecompFrameRangeQuiet(0x81b54au, 0x81b5a3u))
        return false;
    return (g_snes->vPos >= 225u || g_snes->hdmaBeamOff) &&
        Lufia2ClocksUntilBlankEdge() > budget && Lufia2RuntimeRefreshAligned(cpu);
}

bool Lufia2TryTimedGrayPalette(CpuState *cpu, Lufia2GrayPaletteOutput output,
    RecompReturn *returned) {
    if ((unsigned)output >= LUFIA2_GRAY_PALETTE_OUTPUT_COUNT)
        return false;
    const GrayPalettePlan *plan = &gray_palette_plans[output];
    if (!GrayPaletteClockSupported(cpu, plan->entry, plan->end))
        return false;
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    GrayPaletteClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x810000u;
    clock.plan = plan;
    clock.remaining = GRAY_PALETTE_COLORS;
    assert(plan->after.count && plan->after.count <= GRAY_PALETTE_MAX_TAIL);
    memcpy(clock.last_color_tail, plan->after.opcodes,
        plan->after.count * sizeof clock.last_color_tail[0]);
    /* The final loop branch falls through. */
    --clock.last_color_tail[plan->after.count - 1u].cycles;
    SelectGrayPalettePhase(&clock, plan->begin);

    const Lufia2Memory memory = {GrayPaletteRead, GrayPaletteWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = plan->run(&memory, &state);
    AdvanceGrayPalette(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && clock.phase == GRAY_DONE);
    assert(!clock.span.remaining && clock.span.index == clock.span.count);
    Lufia2BridgeStoreCpuState(cpu, &state);
    *returned = Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
    return true;
}
#endif
