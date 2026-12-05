#include "field_paired_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && \
    (defined(LUFIA2_HAVE_NATIVE_FIELD_STAIR_CLOCK) || defined(LUFIA2_HAVE_NATIVE_FIELD_RECTANGLE_CLOCK))
#include "paired_span_clock.h"
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"
#include "lufia2/field.h"

extern int g_interp_apu_driving;

/* The owning loop also retires the original JSR. */
enum { FIELD_RECTANGLE_BODY_MAX_OPCODES = LUFIA2_FIELD_RECTANGLE_OPCODE_BUDGET - 2u };

typedef struct FieldRectanglePlan {
    FixedSpanOpcode opcodes[FIELD_RECTANGLE_BODY_MAX_OPCODES];
    unsigned count;
} FieldRectanglePlan;

static bool AppendFieldRectangleOpcode(FieldRectanglePlan *plan, uint16_t pc,
    uint8_t fetched, uint8_t cycles, uint8_t data) {
    if (plan->count == FIELD_RECTANGLE_BODY_MAX_OPCODES)
        return false;
    plan->opcodes[plan->count++] = (FixedSpanOpcode){pc, fetched, cycles, data};
    return true;
}

#define RECTANGLE_OPCODE(pc, fetched, cycles, data) \
    do { if (!AppendFieldRectangleOpcode(plan, pc, fetched, cycles, data)) return false; } while (0)

static bool PlanFieldRectangleSearch(const uint8_t *ram, FieldRectanglePlan *plan,
    unsigned header, unsigned stride, unsigned *rectangle, bool *hit) {
    RECTANGLE_OPCODE(0xb882u, 2u, 3u, 0u);
    RECTANGLE_OPCODE(0xb884u, 2u, 4u, 2u);
    RECTANGLE_OPCODE(0xb886u, 4u, 6u, 2u);
    RECTANGLE_OPCODE(0xb88au, 1u, 2u, 0u);
    unsigned index = ram[0xf000u + header] | (unsigned)ram[0xf001u + header] << 8;
    for (;;) {
        /* Keep geometry separate from scratch, stack and control writes. */
        if (index > 0x0ff0u)
            return false;
        const uint8_t *bounds = ram + 0xf000u + index;
        const bool end = bounds[0] == 0xffu;
        RECTANGLE_OPCODE(0xb88bu, 2u, 3u, 0u);
        RECTANGLE_OPCODE(0xb88du, 4u, 5u, 1u);
        RECTANGLE_OPCODE(0xb891u, 2u, 2u, 0u);
        RECTANGLE_OPCODE(0xb893u, 1u, 2u, 0u);
        RECTANGLE_OPCODE(0xb894u, 2u, end ? 3u : 2u, 0u);
        if (end) {
            *hit = false;
            break;
        }
        RECTANGLE_OPCODE(0xb896u, 2u, 3u, 1u);
        static const uint16_t compares[] = {0xb898u, 0xb89eu, 0xb8a6u, 0xb8acu};
        static const uint16_t branches[] = {0xb89cu, 0xb8a2u, 0xb8aau, 0xb8b0u};
        static const uint8_t edges[] = {1u, 3u, 2u, 4u};
        bool inside = true;
        for (unsigned edge = 0u; edge < 4u; ++edge) {
            if (edge == 2u)
                RECTANGLE_OPCODE(0xb8a4u, 2u, 3u, 1u);
            const unsigned probe = ram[edge < 2u ? 0x8fu : 0x91u];
            const bool outside = edge & 1u ? probe >= bounds[edges[edge]] :
                probe < bounds[edges[edge]];
            RECTANGLE_OPCODE(compares[edge], 4u, 5u, 1u);
            RECTANGLE_OPCODE(branches[edge], 2u, outside ? 3u : 2u, 0u);
            if (outside) {
                inside = false;
                break;
            }
        }
        if (inside) {
            RECTANGLE_OPCODE(0xb8b2u, 1u, 2u, 0u);
            RECTANGLE_OPCODE(0xb8b3u, 2u, 3u, 0u);
            *hit = true;
            break;
        }
        RECTANGLE_OPCODE(0xb8b5u, 2u, 3u, 0u);
        RECTANGLE_OPCODE(0xb8b7u, 1u, 2u, 0u);
        RECTANGLE_OPCODE(0xb8b8u, 1u, 2u, 0u);
        RECTANGLE_OPCODE(0xb8b9u, 2u, 4u, 2u);
        RECTANGLE_OPCODE(0xb8bbu, 1u, 2u, 0u);
        RECTANGLE_OPCODE(0xb8bcu, 2u, 3u, 0u);
        index += stride;
    }
    *rectangle = index;
    RECTANGLE_OPCODE(0xb8beu, 1u, 6u, 2u);
    return true;
}

static unsigned FieldRectangleClockReserve(const FieldRectanglePlan *plan) {
    unsigned master = 42u;
    for (unsigned opcode = 0u; opcode < plan->count; ++opcode) {
        const FixedSpanOpcode *timing = plan->opcodes + opcode;
        const unsigned bus = timing->fetched + timing->data_bytes;
        master += 8u * bus + 6u * (timing->cycles - bus);
    }
    return master + 80u * (master / 1284u + 2u);
}

static bool FieldRectangleRegistersSupported(const CpuState *cpu, uint32_t entry,
    unsigned stack_limit, unsigned maximum_index_width, unsigned reserve) {
    return cpu == &g_cpu && cpu->ram && !cpu->emulation && !cpu->D && !cpu->_flag_D &&
        cpu->PB == 0x83u && cpu->DB == 0x7eu && cpu->m_flag == 1u &&
        cpu->x_flag <= maximum_index_width && cpu->host_return_valid == 2u &&
        cpu->S >= 0x1f20u && cpu->S <= stack_limit && !g_interp_apu_driving &&
        cpu->coprocessor_master_cycles == cpu->master_cycles && cpu->master_cycles <= UINT64_MAX - reserve &&
        Lufia2DecompFramePairedCallReady(cpu, entry);
}

static bool FieldRectangleBusSupported(const CpuState *cpu, uint32_t entry,
    unsigned stack_limit, unsigned reserve) {
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit,
               false, LUFIA2_SCANLINE_CLOCKS - 1u, reserve) &&
        g_snes->apu && g_snes->hdmaBeamOff && !g_snes->dma->hdmaPendingInit &&
        g_snes->vPos < 262u && g_snes->cart && g_snes->cart->rom &&
        g_snes->cart->type == CART_LOROM && g_snes->cart->romSize > 0x1b8beu;
}

#if defined(LUFIA2_HAVE_NATIVE_FIELD_RECTANGLE_CLOCK)
static bool PlanFieldRectangleClocks(const CpuState *cpu, uint32_t entry,
    FieldRectanglePlan *plan) {
    unsigned rectangle;
    bool hit;
    plan->count = 0u;
    if (entry == 0x83b882u) {
        if (!PlanFieldRectangleSearch(cpu->ram, plan, cpu->X, cpu->Y, &rectangle, &hit))
            return false;
        --plan->count;
        return true;
    }
    if (entry == 0x83b711u) {
        RECTANGLE_OPCODE(0xb711u, 3u, 3u, 0u);
        RECTANGLE_OPCODE(0xb714u, 3u, 3u, 0u);
        RECTANGLE_OPCODE(0xb717u, 3u, 6u, 2u);
        if (!PlanFieldRectangleSearch(cpu->ram, plan, 12u, 5u, &rectangle, &hit))
            return false;
        RECTANGLE_OPCODE(0xb71au, 2u, hit ? 2u : 3u, 0u);
        if (hit) {
            RECTANGLE_OPCODE(0xb71cu, 3u, 5u, 1u);
            RECTANGLE_OPCODE(0xb71fu, 3u, 3u, 0u);
        }
        return true;
    }
    RECTANGLE_OPCODE(0xb747u, 2u, 3u, 0u);
    RECTANGLE_OPCODE(0xb749u, 3u, 3u, 0u);
    RECTANGLE_OPCODE(0xb74cu, 3u, 3u, 0u);
    RECTANGLE_OPCODE(0xb74fu, 3u, 6u, 2u);
    if (!PlanFieldRectangleSearch(cpu->ram, plan, 6u, 9u, &rectangle, &hit))
        return false;
    RECTANGLE_OPCODE(0xb752u, 2u, hit ? 2u : 3u, 0u);
    if (!hit)
        return true;
    RECTANGLE_OPCODE(0xb754u, 3u, 5u, 1u);
    RECTANGLE_OPCODE(0xb757u, 2u, 2u, 0u);
    RECTANGLE_OPCODE(0xb759u, 2u, 2u, 0u);
    const bool directional = (cpu->ram[0xf005u + rectangle] & 15u) == 2u;
    RECTANGLE_OPCODE(0xb75bu, 2u, directional ? 2u : 3u, 0u);
    if (directional) {
        RECTANGLE_OPCODE(0xb75du, 3u, 4u, 1u);
        RECTANGLE_OPCODE(0xb760u, 2u, 2u, 0u);
        const bool facing = cpu->ram[0x692u] == 4u;
        RECTANGLE_OPCODE(0xb762u, 2u, facing ? 2u : 3u, 0u);
        if (!facing)
            return true;
        RECTANGLE_OPCODE(0xb764u, 2u, 2u, 0u);
        RECTANGLE_OPCODE(0xb766u, 3u, 6u, 2u);
    }
    return true;
}

static bool FieldRectangleCallerSupported(const CpuState *cpu, uint32_t entry, uint32_t rpc) {
    if (entry == 0x83b711u)
        return rpc == 0x83827du;
    if (entry == 0x83b747u)
        return rpc == 0x83826bu;
    if (entry != 0x83b882u)
        return false;
    return (rpc == 0x83b677u && cpu->X == 2u && cpu->Y == 15u) ||
        (rpc == 0x83b682u && cpu->X == 10u && cpu->Y == 5u) ||
        (rpc == 0x83b71au && cpu->X == 12u && cpu->Y == 5u) ||
        (rpc == 0x83b752u && cpu->X == 6u && cpu->Y == 9u);
}

static bool FieldRectangleClockSupported(const CpuState *cpu, uint32_t entry, unsigned reserve) {
    const unsigned stack_limit = entry == 0x83b882u ? 0x1ffcu : 0x1ffdu;
    const unsigned maximum_index_width = entry == 0x83b747u ? 1u : 0u;
    if (!FieldRectangleRegistersSupported(cpu, entry, stack_limit, maximum_index_width, reserve))
        return false;
    const uint32_t rpc = Lufia2DecompFramePairedReturnPc(cpu, entry);
    if (!FieldRectangleCallerSupported(cpu, entry, rpc) ||
        (cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8) !=
            (uint16_t)(rpc - 1u) ||
        !FieldRectangleBusSupported(cpu, entry, stack_limit, reserve) ||
        !Lufia2DecompFrameRangeQuiet(0x83b882u, 0x83b8bfu))
        return false;
    if (entry == 0x83b711u &&
        (!Lufia2DecompFrameRangeQuiet(0x83b711u, 0x83b722u) ||
         !Lufia2DecompFrameRangeQuiet(0x83b726u, 0x83b727u)))
        return false;
    if (entry == 0x83b747u &&
        (!Lufia2DecompFrameRangeQuiet(0x83b747u, 0x83b769u) ||
         !Lufia2DecompFrameRangeQuiet(0x83b76du, 0x83b76eu)))
        return false;
    return Lufia2ClocksUntilBlankEdge() >= reserve && Lufia2RuntimeRefreshAligned(cpu);
}

RecompReturn Lufia2TimedFieldRectangles(CpuState *cpu, uint32_t entry) {
    FieldRectanglePlan plan;
    if (!FieldRectangleClockSupported(cpu, entry, 0u) ||
        !PlanFieldRectangleClocks(cpu, entry, &plan) ||
        !FieldRectangleClockSupported(cpu, entry, FieldRectangleClockReserve(&plan))) {
        const uint32_t original = (uint32_t)cpu->PB << 16 | (entry & 0xffffu);
        return interp_tier_dispatch_tail(cpu, original, original, cpu->S, cpu->host_return_valid);
    }
    const uint64_t start = cpu->master_cycles;
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid,
        Lufia2DecompFramePairedReturnPc(cpu, entry)};
    PairedSpanClock clock = BeginPairedSpanClock(cpu, entry, plan.opcodes, plan.count);
    const Lufia2Memory memory = {PairedSpanRead, PairedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = entry == 0x83b711u
        ? Lufia2FieldEventRects(&memory, &state) : entry == 0x83b747u
        ? Lufia2FieldAreaRects(&memory, &state) : Lufia2FieldFindRectangleRecord(&memory, &state);
    PreparePairedSpan(&clock);
    assert(clock.offset == plan.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY) {
        assert(result.pc == (entry == 0x83b711u ? 0x83b722u : 0x83b769u));
        assert(cpu->master_cycles - start <= FieldRectangleClockReserve(&plan));
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    }
    assert(result.flow == LUFIA2_EXECUTION_RETURNED &&
        result.pc == (entry == 0x83b711u ? 0x83b726u :
            entry == 0x83b747u ? 0x83b76du : 0x83b8beu));
    bool progress = false;
    const RecompReturn returned = Lufia2BridgeReturnTimedMenuCallWithProgress(cpu, &frame, result.pc, &progress);
    Lufia2DecompFramePairedAccountSpan(cpu, entry, 1u, progress);
    assert(cpu->master_cycles - start <= FieldRectangleClockReserve(&plan));
    return returned;
}
#endif


#if defined(LUFIA2_HAVE_NATIVE_FIELD_STAIR_CLOCK)
_Static_assert(FIELD_RECTANGLE_BODY_MAX_OPCODES + 2u <= LUFIA2_FIELD_RECTANGLE_OPCODE_BUDGET,
    "shared rectangle plan must fit the stair caller budget");

static bool PlanFieldStairClocks(const uint8_t *ram, FieldRectanglePlan *plan) {
    unsigned rectangle;
    bool hit;
    plan->count = 0u;
    RECTANGLE_OPCODE(0xb66eu, 3u, 3u, 0u);
    RECTANGLE_OPCODE(0xb671u, 3u, 3u, 0u);
    RECTANGLE_OPCODE(0xb674u, 3u, 6u, 2u);
    if (!PlanFieldRectangleSearch(ram, plan, 2u, 15u, &rectangle, &hit))
        return false;
    RECTANGLE_OPCODE(0xb677u, 2u, hit ? 3u : 2u, 0u);
    if (hit) {
        const bool enabled = ram[0xf00eu + rectangle] != 0u;
        RECTANGLE_OPCODE(0xb685u, 3u, 5u, 1u);
        RECTANGLE_OPCODE(0xb688u, 2u, enabled ? 3u : 2u, 0u);
        if (!enabled) {
            RECTANGLE_OPCODE(0xb68au, 3u, 4u, 0u);
            return true;
        }
    } else {
        RECTANGLE_OPCODE(0xb679u, 3u, 3u, 0u);
        RECTANGLE_OPCODE(0xb67cu, 3u, 3u, 0u);
        RECTANGLE_OPCODE(0xb67fu, 3u, 6u, 2u);
        if (!PlanFieldRectangleSearch(ram, plan, 10u, 5u, &rectangle, &hit))
            return false;
        RECTANGLE_OPCODE(0xb682u, 2u, hit ? 3u : 2u, 0u);
        if (!hit)
            return true;
    }
    RECTANGLE_OPCODE(0xb68du, 3u, 5u, 1u);
    RECTANGLE_OPCODE(0xb690u, 2u, 3u, 1u);
    RECTANGLE_OPCODE(0xb692u, 4u, 5u, 1u);
    RECTANGLE_OPCODE(0xb696u, 2u, 2u, 0u);
    RECTANGLE_OPCODE(0xb698u, 2u, 3u, 1u);
    const bool same_rectangle = (ram[0x1d0bfu] & 0x7fu) == ram[0xf000u + rectangle];
    RECTANGLE_OPCODE(0xb69au, 2u, same_rectangle ? 3u : 2u, 0u);
    if (!same_rectangle) {
        RECTANGLE_OPCODE(0xb69cu, 2u, 2u, 0u);
        RECTANGLE_OPCODE(0xb69eu, 4u, 5u, 1u);
    }
    const unsigned control = same_rectangle ? ram[0x1d0bfu] : 0xffu;
    RECTANGLE_OPCODE(0xb6a2u, 3u, 5u, 1u);
    RECTANGLE_OPCODE(0xb6a5u, 2u, 3u, 1u);
    const bool at_top = ram[0xf002u + rectangle] == ram[0x91u];
    RECTANGLE_OPCODE(0xb6a7u, 2u, at_top ? 3u : 2u, 0u);
    bool publish;
    if (at_top) {
        RECTANGLE_OPCODE(0xb6d3u, 4u, 5u, 1u);
        RECTANGLE_OPCODE(0xb6d7u, 2u, 3u, 1u);
        RECTANGLE_OPCODE(0xb6d9u, 2u, 2u, 0u);
        RECTANGLE_OPCODE(0xb6dbu, 2u, control == 0xffu ? 2u : 3u, 0u);
        if (control == 0xffu)
            RECTANGLE_OPCODE(0xb6ddu, 2u, 3u, 1u);
        RECTANGLE_OPCODE(0xb6dfu, 4u, 5u, 1u);
        RECTANGLE_OPCODE(0xb6e3u, 2u, 2u, 0u);
        RECTANGLE_OPCODE(0xb6e5u, 4u, 5u, 1u);
        RECTANGLE_OPCODE(0xb6e9u, 2u, 3u, 1u);
        publish = control != 0xffu && (control & 0x80u);
        RECTANGLE_OPCODE(0xb6ebu, 2u, publish ? 2u : 3u, 0u);
        if (publish) {
            RECTANGLE_OPCODE(0xb6edu, 3u, 5u, 1u);
            RECTANGLE_OPCODE(0xb6f0u, 3u, 4u, 1u);
        }
    } else {
        RECTANGLE_OPCODE(0xb6a9u, 3u, 5u, 1u);
        RECTANGLE_OPCODE(0xb6acu, 1u, 2u, 0u);
        RECTANGLE_OPCODE(0xb6adu, 2u, 3u, 1u);
        const bool at_bottom = (uint8_t)(ram[0xf004u + rectangle] - 1u) == ram[0x91u];
        RECTANGLE_OPCODE(0xb6afu, 2u, at_bottom ? 2u : 3u, 0u);
        if (!at_bottom)
            return true;
        RECTANGLE_OPCODE(0xb6b1u, 4u, 5u, 1u);
        RECTANGLE_OPCODE(0xb6b5u, 2u, 3u, 1u);
        RECTANGLE_OPCODE(0xb6b7u, 2u, 2u, 0u);
        RECTANGLE_OPCODE(0xb6b9u, 2u, control == 0xffu ? 2u : 3u, 0u);
        if (control == 0xffu)
            RECTANGLE_OPCODE(0xb6bbu, 2u, 3u, 1u);
        RECTANGLE_OPCODE(0xb6bdu, 4u, 5u, 1u);
        RECTANGLE_OPCODE(0xb6c1u, 2u, 2u, 0u);
        RECTANGLE_OPCODE(0xb6c3u, 4u, 5u, 1u);
        RECTANGLE_OPCODE(0xb6c7u, 2u, 3u, 1u);
        publish = !(control & 0x80u);
        RECTANGLE_OPCODE(0xb6c9u, 2u, publish ? 2u : 3u, 0u);
        if (publish) {
            RECTANGLE_OPCODE(0xb6cbu, 3u, 5u, 1u);
            RECTANGLE_OPCODE(0xb6ceu, 3u, 4u, 1u);
            RECTANGLE_OPCODE(0xb6d1u, 2u, 3u, 0u);
        }
    }
    if (publish) {
        RECTANGLE_OPCODE(0xb6f3u, 2u, 2u, 0u);
        RECTANGLE_OPCODE(0xb6f5u, 3u, 6u, 2u);
        RECTANGLE_OPCODE(0xb6f8u, 3u, 5u, 1u);
        RECTANGLE_OPCODE(0xb6fbu, 3u, 4u, 1u);
        RECTANGLE_OPCODE(0xb6feu, 3u, 4u, 1u);
        RECTANGLE_OPCODE(0xb701u, 3u, 4u, 1u);
    }
    RECTANGLE_OPCODE(0xb704u, 4u, 5u, 1u);
    RECTANGLE_OPCODE(0xb708u, 2u, 2u, 0u);
    RECTANGLE_OPCODE(0xb70au, 2u, 3u, 1u);
    RECTANGLE_OPCODE(0xb70cu, 4u, 5u, 1u);
    return true;
}

static bool FieldStairClockSupported(const CpuState *cpu, unsigned reserve) {
    if (!FieldRectangleRegistersSupported(cpu, 0x83b66eu, 0x1ffdu, 0u, reserve) ||
        Lufia2DecompFramePairedReturnPc(cpu, 0x83b66eu) != 0x838268u ||
        (cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8) != 0x8267u ||
        !FieldRectangleBusSupported(cpu, 0x83b66eu, 0x1ffdu, reserve) ||
        !Lufia2DecompFrameRangeQuiet(0x83b66eu, 0x83b711u) ||
        !Lufia2DecompFrameRangeQuiet(0x83b882u, 0x83b8bfu))
        return false;
    return Lufia2ClocksUntilBlankEdge() >= reserve && Lufia2RuntimeRefreshAligned(cpu);
}

RecompReturn Lufia2TimedFieldStairs(CpuState *cpu) {
    FieldRectanglePlan plan;
    if (!FieldStairClockSupported(cpu, 0u) ||
        !PlanFieldStairClocks(cpu->ram, &plan) ||
        !FieldStairClockSupported(cpu, FieldRectangleClockReserve(&plan))) {
        const uint32_t entry = (uint32_t)cpu->PB << 16 | 0xb66eu;
        return interp_tier_dispatch_tail(cpu, entry, entry, cpu->S, cpu->host_return_valid);
    }
    const ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, 0x838268u};
    const uint64_t start = cpu->master_cycles;
    PairedSpanClock clock = BeginPairedSpanClock(cpu, 0x83b66eu, plan.opcodes, plan.count);
    const Lufia2Memory memory = {PairedSpanRead, PairedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldStairRects(&memory, &state);
    PreparePairedSpan(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED &&
        (result.pc == 0x83b684u || result.pc == 0x83b710u));
    assert(clock.offset == plan.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    bool progress = false;
    const RecompReturn returned = Lufia2BridgeReturnTimedMenuCallWithProgress(cpu, &frame, result.pc, &progress);
    Lufia2DecompFramePairedAccountSpan(cpu, 0x83b66eu, 1u, progress);
    assert(cpu->master_cycles - start <= FieldRectangleClockReserve(&plan));
    return returned;
}
#endif

#undef RECTANGLE_OPCODE
#endif
