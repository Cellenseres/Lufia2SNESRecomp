#include "dissolve_pixel_timing.h"

#include "lufia2/battle.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_BATTLE_DISSOLVE_PIXEL_API)
#include "lufia2/system.h"
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

static const FixedSpanOpcode dissolve_call[] = {
    {0xe85fu, 4u, 8u, 3u},
};

static const FixedSpanOpcode dissolve_random[] = {
    {0x82c7u, 1u, 3u, 1u},
    {0x82c8u, 1u, 3u, 1u},
    {0x82c9u, 1u, 4u, 1u},
    {0x82cau, 1u, 4u, 2u},
    {0x82cbu, 1u, 4u, 2u},
    {0x82ccu, 1u, 3u, 1u},
    {0x82cdu, 2u, 3u, 0u},
    {0x82cfu, 3u, 4u, 1u},
    {0x82d2u, 1u, 2u, 0u},
    {0x82d3u, 2u, 2u, 0u},
    {0x82d5u, 2u, 3u, 0u},
    {0x82dcu, 3u, 4u, 1u},
    {0x82dfu, 3u, 4u, 1u},
    {0x82e2u, 1u, 4u, 1u},
    {0x82e3u, 1u, 5u, 2u},
    {0x82e4u, 1u, 5u, 2u},
    {0x82e5u, 1u, 4u, 1u},
    {0x82e6u, 1u, 6u, 3u},
};

static const FixedSpanOpcode dissolve_initial[] = {
    {0xe863u, 2u, 3u, 1u},
    {0xe865u, 2u, 4u, 2u},
    {0xe867u, 1u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_row_zero_less[] = {
    {0xe868u, 1u, 2u, 0u},
    {0xe869u, 2u, 4u, 2u},
    {0xe86bu, 2u, 2u, 0u},
    {0xe86du, 1u, 2u, 0u},
    {0xe86eu, 2u, 5u, 3u},
    {0xe870u, 2u, 2u, 0u},
    {0xe872u, 2u, 4u, 2u},
    {0xe874u, 2u, 3u, 1u},
    {0xe876u, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_row_end[] = {
    {0xe868u, 1u, 2u, 0u},
    {0xe869u, 2u, 4u, 2u},
    {0xe86bu, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_empty[] = {
    {0xe87cu, 2u, 2u, 0u},
    {0xe87eu, 2u, 2u, 0u},
    {0xe880u, 1u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_row_sum_equal[] = {
    {0xe868u, 1u, 2u, 0u},
    {0xe869u, 2u, 4u, 2u},
    {0xe86bu, 2u, 2u, 0u},
    {0xe86du, 1u, 2u, 0u},
    {0xe86eu, 2u, 5u, 3u},
    {0xe870u, 2u, 3u, 0u},
    {0xe874u, 2u, 3u, 1u},
    {0xe876u, 2u, 2u, 0u},
    {0xe878u, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_row_sum_greater[] = {
    {0xe868u, 1u, 2u, 0u},
    {0xe869u, 2u, 4u, 2u},
    {0xe86bu, 2u, 2u, 0u},
    {0xe86du, 1u, 2u, 0u},
    {0xe86eu, 2u, 5u, 3u},
    {0xe870u, 2u, 3u, 0u},
    {0xe874u, 2u, 3u, 1u},
    {0xe876u, 2u, 2u, 0u},
    {0xe878u, 2u, 2u, 0u},
    {0xe87au, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_locate[] = {
    {0xe882u, 1u, 2u, 0u},
    {0xe883u, 2u, 3u, 1u},
    {0xe885u, 2u, 3u, 1u},
    {0xe887u, 2u, 5u, 3u},
    {0xe889u, 1u, 2u, 0u},
    {0xe88au, 2u, 7u, 3u},
    {0xe88cu, 1u, 3u, 1u},
    {0xe88du, 1u, 3u, 1u},
    {0xe88eu, 1u, 4u, 1u},
    {0xe88fu, 3u, 5u, 2u},
    {0xe892u, 2u, 3u, 1u},
    {0xe894u, 3u, 4u, 1u},
    {0xe897u, 1u, 4u, 2u},
    {0xe898u, 1u, 5u, 2u},
    {0xe899u, 1u, 2u, 0u},
    {0xe89au, 2u, 3u, 0u},
    {0xe89cu, 3u, 5u, 2u},
    {0xe89fu, 3u, 5u, 2u},
    {0xe8a2u, 1u, 2u, 0u},
    {0xe8a3u, 1u, 2u, 0u},
    {0xe8a4u, 1u, 2u, 0u},
    {0xe8a5u, 1u, 2u, 0u},
    {0xe8a6u, 2u, 4u, 2u},
    {0xe8a8u, 1u, 2u, 0u},
    {0xe8a9u, 1u, 2u, 0u},
    {0xe8aau, 3u, 3u, 0u},
    {0xe8adu, 1u, 2u, 0u},
    {0xe8aeu, 2u, 4u, 2u},
    {0xe8b0u, 2u, 4u, 2u},
    {0xe8b2u, 1u, 2u, 0u},
    {0xe8b3u, 2u, 3u, 0u},
    {0xe8b5u, 2u, 2u, 0u},
    {0xe8b7u, 3u, 4u, 1u},
    {0xe8bau, 2u, 3u, 1u},
    {0xe8bcu, 3u, 4u, 1u},
    {0xe8bfu, 2u, 3u, 0u},
    {0xe8c1u, 2u, 4u, 2u},
    {0xe8c3u, 1u, 2u, 0u},
    {0xe8c4u, 3u, 5u, 2u},
    {0xe8c7u, 1u, 2u, 0u},
    {0xe8c8u, 2u, 3u, 0u},
    {0xe8cau, 1u, 4u, 1u},
    {0xe8cbu, 2u, 5u, 3u},
    {0xe8cdu, 2u, 3u, 1u},
    {0xe8cfu, 2u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_bit_miss_more[] = {
    {0xe8d1u, 2u, 3u, 1u},
    {0xe8d3u, 2u, 3u, 0u},
    {0xe8d9u, 1u, 2u, 0u},
    {0xe8dau, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_bit_miss_last[] = {
    {0xe8d1u, 2u, 3u, 1u},
    {0xe8d3u, 2u, 3u, 0u},
    {0xe8d9u, 1u, 2u, 0u},
    {0xe8dau, 2u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_row_sum_less[] = {
    {0xe868u, 1u, 2u, 0u},
    {0xe869u, 2u, 4u, 2u},
    {0xe86bu, 2u, 2u, 0u},
    {0xe86du, 1u, 2u, 0u},
    {0xe86eu, 2u, 5u, 3u},
    {0xe870u, 2u, 3u, 0u},
    {0xe874u, 2u, 3u, 1u},
    {0xe876u, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_bit_hit_chosen[] = {
    {0xe8d1u, 2u, 3u, 1u},
    {0xe8d3u, 2u, 2u, 0u},
    {0xe8d5u, 2u, 5u, 2u},
    {0xe8d7u, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_write[] = {
    {0xe8ddu, 2u, 2u, 0u},
    {0xe8dfu, 2u, 5u, 3u},
    {0xe8e1u, 2u, 7u, 3u},
    {0xe8e3u, 1u, 2u, 0u},
    {0xe8e4u, 2u, 7u, 3u},
    {0xe8e6u, 1u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_retry[] = {
    {0xe87cu, 2u, 2u, 0u},
    {0xe87eu, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_bit_hit_more[] = {
    {0xe8d1u, 2u, 3u, 1u},
    {0xe8d3u, 2u, 2u, 0u},
    {0xe8d5u, 2u, 5u, 2u},
    {0xe8d7u, 2u, 2u, 0u},
    {0xe8d9u, 1u, 2u, 0u},
    {0xe8dau, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_row_zero_equal[] = {
    {0xe868u, 1u, 2u, 0u},
    {0xe869u, 2u, 4u, 2u},
    {0xe86bu, 2u, 2u, 0u},
    {0xe86du, 1u, 2u, 0u},
    {0xe86eu, 2u, 5u, 3u},
    {0xe870u, 2u, 2u, 0u},
    {0xe872u, 2u, 4u, 2u},
    {0xe874u, 2u, 3u, 1u},
    {0xe876u, 2u, 2u, 0u},
    {0xe878u, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_random_refill_begin[] = {
    {0x82c7u, 1u, 3u, 1u},
    {0x82c8u, 1u, 3u, 1u},
    {0x82c9u, 1u, 4u, 1u},
    {0x82cau, 1u, 4u, 2u},
    {0x82cbu, 1u, 4u, 2u},
    {0x82ccu, 1u, 3u, 1u},
    {0x82cdu, 2u, 3u, 0u},
    {0x82cfu, 3u, 4u, 1u},
    {0x82d2u, 1u, 2u, 0u},
    {0x82d3u, 2u, 2u, 0u},
    {0x82d5u, 2u, 2u, 0u},
    {0x82d7u, 3u, 6u, 2u},
    {0x832du, 2u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_random_first[] = {
    {0x832fu, 3u, 4u, 1u},
    {0x8332u, 3u, 4u, 1u},
    {0x8335u, 3u, 5u, 1u},
    {0x8338u, 1u, 2u, 0u},
    {0x8339u, 2u, 2u, 0u},
    {0x833bu, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_random_first_last[] = {
    {0x832fu, 3u, 4u, 1u},
    {0x8332u, 3u, 4u, 1u},
    {0x8335u, 3u, 5u, 1u},
    {0x8338u, 1u, 2u, 0u},
    {0x8339u, 2u, 2u, 0u},
    {0x833bu, 2u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_random_second[] = {
    {0x833du, 3u, 4u, 1u},
    {0x8340u, 3u, 4u, 1u},
    {0x8343u, 3u, 5u, 1u},
    {0x8346u, 1u, 2u, 0u},
    {0x8347u, 2u, 2u, 0u},
    {0x8349u, 2u, 3u, 0u},
};

static const FixedSpanOpcode dissolve_random_second_last[] = {
    {0x833du, 3u, 4u, 1u},
    {0x8340u, 3u, 4u, 1u},
    {0x8343u, 3u, 5u, 1u},
    {0x8346u, 1u, 2u, 0u},
    {0x8347u, 2u, 2u, 0u},
    {0x8349u, 2u, 2u, 0u},
};

static const FixedSpanOpcode dissolve_random_refill_end[] = {
    {0x834bu, 1u, 6u, 2u},
    {0x82dau, 2u, 2u, 0u},
    {0x82dcu, 3u, 4u, 1u},
    {0x82dfu, 3u, 4u, 1u},
    {0x82e2u, 1u, 4u, 1u},
    {0x82e3u, 1u, 5u, 2u},
    {0x82e4u, 1u, 5u, 2u},
    {0x82e5u, 1u, 4u, 1u},
    {0x82e6u, 1u, 6u, 3u},
};

static const FixedSpanOpcode dissolve_bit_hit_last[] = {
    {0xe8d1u, 2u, 3u, 1u},
    {0xe8d3u, 2u, 2u, 0u},
    {0xe8d5u, 2u, 5u, 2u},
    {0xe8d7u, 2u, 2u, 0u},
    {0xe8d9u, 1u, 2u, 0u},
    {0xe8dau, 2u, 2u, 0u},
};

typedef enum DissolvePixelPhase {
    DISSOLVE_IDLE, DISSOLVE_CALL, DISSOLVE_RANDOM,
    DISSOLVE_REFILL_BEGIN, DISSOLVE_REFILL_FIRST, DISSOLVE_REFILL_SECOND,
    DISSOLVE_REFILL_END, DISSOLVE_INITIAL, DISSOLVE_ROW,
    DISSOLVE_RETRY, DISSOLVE_LOCATE, DISSOLVE_BIT, DISSOLVE_WRITE
} DissolvePixelPhase;

typedef struct DissolvePixelClock {
    FixedSpanClock span;
    const Lufia2CpuState *state;
    DissolvePixelPhase phase;
    uint64_t reserved_until;
    uint32_t returned_pc;
    unsigned refill_slot;
    uint8_t row_limit_low;
    bool empty_sum;
    bool chosen;
    bool last_bit;
    bool indexed_page_crossed;
} DissolvePixelClock;

#define DISSOLVE_PLAN(clock, name) do { \
    (clock)->span.timing = dissolve_##name; \
    (clock)->span.count = sizeof dissolve_##name / sizeof dissolve_##name[0]; \
} while (0)

static void AdvanceDissolvePixel(DissolvePixelClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index < clock->span.count || clock->phase == DISSOLVE_IDLE)
            return;
        if (clock->phase == DISSOLVE_REFILL_BEGIN) {
            clock->refill_slot = 0u;
            clock->phase = DISSOLVE_REFILL_FIRST;
            DISSOLVE_PLAN(clock, random_first);
        } else if (clock->phase == DISSOLVE_REFILL_FIRST) {
            if (++clock->refill_slot == 24u) {
                clock->refill_slot = 0u;
                clock->phase = DISSOLVE_REFILL_SECOND;
                DISSOLVE_PLAN(clock, random_second);
            } else if (clock->refill_slot == 23u) {
                DISSOLVE_PLAN(clock, random_first_last);
            }
        } else if (clock->phase == DISSOLVE_REFILL_SECOND) {
            if (++clock->refill_slot == 31u) {
                clock->phase = DISSOLVE_REFILL_END;
                DISSOLVE_PLAN(clock, random_refill_end);
            } else if (clock->refill_slot == 30u) {
                DISSOLVE_PLAN(clock, random_second_last);
            }
        } else if (clock->phase == DISSOLVE_LOCATE) {
            clock->phase = DISSOLVE_BIT;
            clock->chosen = clock->last_bit = false;
            DISSOLVE_PLAN(clock, bit_miss_more);
        } else if (clock->phase == DISSOLVE_BIT && clock->chosen) {
            clock->phase = DISSOLVE_WRITE;
            DISSOLVE_PLAN(clock, write);
        } else if (clock->phase == DISSOLVE_BIT && !clock->last_bit) {
            DISSOLVE_PLAN(clock, bit_miss_more);
        } else {
            clock->phase = DISSOLVE_IDLE;
            return;
        }
        clock->span.index = 0u;
    }
}

#include "dissolve_span_clock.h"

static uint8_t DissolvePixelRead(void *context, uint32_t address) {
    DissolvePixelClock *clock = context;
    AdvanceDissolvePixel(clock);
    const uint16_t pc = clock->span.timing[clock->span.index].pc;
    const unsigned remaining = clock->span.remaining;
    const bool indexed = pc == 0xe86eu || pc == 0xe887u ||
        pc == 0xe8cbu || pc == 0xe8dfu;
    const uint8_t value = indexed && remaining == 1u && clock->indexed_page_crossed
        ? ReadDissolveCrossedPage(&clock->span, address)
        : FixedSpanRead(&clock->span, address);
    if (indexed && remaining == 3u)
        clock->indexed_page_crossed = clock->state->y + value > 0xffu;
    if (pc == 0x82cfu && (uint8_t)(value + 1u) >= 55u) {
        clock->phase = DISSOLVE_REFILL_BEGIN;
        DISSOLVE_PLAN(clock, random_refill_begin);
    } else if (clock->phase == DISSOLVE_ROW) {
        if (pc == 0xe869u) {
            if (remaining == 2u) {
                clock->row_limit_low = value;
            } else if (clock->state->y ==
                    (uint16_t)(clock->row_limit_low | ((uint16_t)value << 8))) {
                DISSOLVE_PLAN(clock, row_end);
            }
        } else if (pc == 0xe86eu && remaining == 1u) {
            clock->empty_sum = (uint8_t)(clock->state->accumulator + value) == 0u;
            if (clock->empty_sum) DISSOLVE_PLAN(clock, row_zero_less);
            else DISSOLVE_PLAN(clock, row_sum_less);
        } else if (pc == 0xe874u) {
            const uint8_t sum = (uint8_t)clock->state->accumulator;
            if (clock->empty_sum) {
                if (sum == value) DISSOLVE_PLAN(clock, row_zero_equal);
                else DISSOLVE_PLAN(clock, row_zero_less);
            } else if (sum < value) DISSOLVE_PLAN(clock, row_sum_less);
            else if (sum == value) DISSOLVE_PLAN(clock, row_sum_equal);
            else DISSOLVE_PLAN(clock, row_sum_greater);
        }
    } else if (clock->phase == DISSOLVE_BIT && pc == 0xe8d1u) {
        const uint8_t mask = (uint8_t)clock->state->accumulator;
        clock->last_bit = mask == 0x80u;
        if (mask & value) {
            if (clock->last_bit) DISSOLVE_PLAN(clock, bit_hit_last);
            else DISSOLVE_PLAN(clock, bit_hit_more);
        } else if (clock->last_bit) DISSOLVE_PLAN(clock, bit_miss_last);
        else DISSOLVE_PLAN(clock, bit_miss_more);
    }
    return value;
}

static void DissolvePixelWrite(void *context, uint32_t address, uint8_t value) {
    DissolvePixelClock *clock = context;
    AdvanceDissolvePixel(clock);
    const uint16_t pc = clock->span.timing[clock->span.index].pc;
    FixedSpanWrite(&clock->span, address, value);
    if (clock->phase == DISSOLVE_BIT && pc == 0xe8d5u && !value) {
        clock->chosen = true;
        DISSOLVE_PLAN(clock, bit_hit_chosen);
    }
}

static bool DissolvePixelReserve(DissolvePixelClock *clock, uint64_t room) {
    CpuState *cpu = clock->span.cpu;
    if (cpu->master_cycles <= clock->reserved_until &&
        room <= clock->reserved_until - cpu->master_cycles)
        return true;
    if (cpu->master_cycles > UINT64_MAX - room ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x85e85fu,
            0x1ffcu, false, LUFIA2_SCANLINE_CLOCKS - 1u, room))
        return false;
    const unsigned line = g_snes->vPos;
    if (line < 225u) {
        if (!g_snes->hdmaBeamOff ||
            (225u - line) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= room)
            return false;
    } else if (line >= 262u ||
            (262u - line) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= room) {
        return false;
    }
    if (!Lufia2RuntimeRefreshAligned(cpu))
        return false;
    clock->reserved_until = cpu->master_cycles + room;
    return true;
}

static uint8_t DissolvePixelBudget(void *context,
    const Lufia2CpuState *state, uint32_t pc) {
    DissolvePixelClock *clock = context;
    AdvanceDissolvePixel(clock);
    assert(clock->phase == DISSOLVE_IDLE && !clock->span.remaining);
    const uint64_t room = pc == 0x85e85fu ? 12288u :
        pc == 0x85e882u ? 4096u : 512u;
    if (!DissolvePixelReserve(clock, room))
        return 0u;
    clock->state = state;
    clock->span.bank = 0x850000u;
    clock->span.index = 0u;
    if (pc == 0x85e85fu) {
        clock->phase = DISSOLVE_CALL;
        DISSOLVE_PLAN(clock, call);
    } else if (pc == 0x85e868u) {
        clock->phase = DISSOLVE_ROW;
        DISSOLVE_PLAN(clock, row_sum_less);
    } else if (pc == 0x85e87cu) {
        clock->phase = DISSOLVE_RETRY;
        if ((uint8_t)state->accumulator) DISSOLVE_PLAN(clock, retry);
        else DISSOLVE_PLAN(clock, empty);
    } else {
        clock->phase = DISSOLVE_LOCATE;
        DISSOLVE_PLAN(clock, locate);
    }
    return 1u;
}

static uint8_t DissolvePixelRandom(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    DissolvePixelClock *clock = context;
    assert(target == 0x8082c7u && site == 0x85e85fu && frame_size == 3u);
    (void)target; (void)site; (void)frame_size;
    AdvanceDissolvePixel(clock);
    clock->phase = DISSOLVE_RANDOM;
    clock->span.bank = 0x800000u;
    clock->span.index = 0u;
    DISSOLVE_PLAN(clock, random);
    const Lufia2Memory memory =
        {DissolvePixelRead, DissolvePixelWrite, clock, NULL, NULL};
    state->program_bank = 0x80u;
    Lufia2RandomByte(&memory, state);
    const uint16_t low = (uint16_t)memory.read_byte(clock, ++state->stack);
    const uint16_t high = (uint16_t)memory.read_byte(clock, ++state->stack);
    state->program_bank = memory.read_byte(clock, ++state->stack);
    clock->returned_pc = ((uint32_t)state->program_bank << 16) |
        (uint16_t)(((high << 8) | low) + 1u);
    AdvanceDissolvePixel(clock);
    if (clock->returned_pc != 0x85e863u)
        return 0u;
    clock->phase = DISSOLVE_INITIAL;
    clock->span.bank = 0x850000u;
    clock->span.index = 0u;
    DISSOLVE_PLAN(clock, initial);
    return 1u;
}

RecompReturn Lufia2TimedDissolvePixel(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (cpu->D || cpu->_flag_D || cpu->x_flag || cpu->DB != 0x7eu ||
        cpu->host_return_valid != 2u || cpu->S < 0x1f20u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2DecompFrameRangeQuiet(0x85e85fu, 0x85e8e8u) ||
        !Lufia2DecompFrameRangeQuiet(0x8082c7u, 0x8082e7u) ||
        !Lufia2DecompFrameRangeQuiet(0x80832du, 0x80834cu))
        return Lufia2BridgeFallback(cpu, &frame, 0x85e85fu);
    DissolvePixelClock clock = {0};
    clock.span.cpu = cpu;
    if (!DissolvePixelReserve(&clock, 12288u))
        return Lufia2BridgeFallback(cpu, &frame, 0x85e85fu);
    const Lufia2Memory memory =
        {DissolvePixelRead, DissolvePixelWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleClearRandomMaskPixelWithBudget(&memory, &state,
            DissolvePixelRandom, &clock, DissolvePixelBudget, &clock);
    AdvanceDissolvePixel(&clock);
    assert(clock.phase == DISSOLVE_IDLE && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED) {
        const uint32_t pc = result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND
            ? clock.returned_pc : result.pc;
        return interp_tier_dispatch_tail(cpu, pc, pc, frame.entry_s, frame.hrv);
    }
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

#undef DISSOLVE_PLAN
#endif
