#include "cursor_payout.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_CURSOR_PAYOUT)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "cursor_payout_timing.h"
#include "fixed_span_clock.h"
#include "lufia2/special_menu.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"
#include "wram_words.h"

extern Snes *g_snes;

enum { CURSOR_PAYOUT_TIMING_CAPACITY = 512u };

typedef struct CursorPayoutClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[CURSOR_PAYOUT_TIMING_CAPACITY];
    ActorPushedCall call;
    Lufia2CursorPayoutOperation operation;
    uint64_t master_bound;
    uint32_t next;
    bool returning;
} CursorPayoutClock;

static unsigned CursorPayoutWord(const CpuState *cpu, unsigned bank, unsigned at) {
    const unsigned offset = ((bank & 1u) << 16) | at;
    return Lufia2ReadWramWord(cpu, offset);
}

static bool CursorPayoutOpcodeAdd(CursorPayoutClock *clock, FixedSpanOpcode op) {
    if (clock->span.count == CURSOR_PAYOUT_TIMING_CAPACITY)
        return false;
    clock->timing[clock->span.count++] = op;
    clock->master_bound += op.fetched * cpu_region_speed(0x840000u | op.pc) +
        op.data_bytes * 12u + (op.cycles - op.fetched - op.data_bytes) * 6u;
    return true;
}

static bool CursorPayoutRange(CursorPayoutClock *clock, unsigned first,
    unsigned end, unsigned x, unsigned y) {
    for (unsigned index = first; index < end; ++index) {
        const CursorPayoutOpcode *record = lufia2_cursor_payout_opcodes + index;
        FixedSpanOpcode op = record->timing;
        if (record->read_index) {
            const unsigned offset = record->read_index == 1u ? x : y;
            op.cycles = (uint8_t)(op.cycles +
                (((unsigned)record->read_base >> 8) != ((record->read_base + offset) >> 8)));
        }
        if (!CursorPayoutOpcodeAdd(clock, op))
            return false;
        y = (uint16_t)(y + record->advance_y);
    }
    return true;
}

static bool CursorPayoutBranch(CursorPayoutClock *clock, unsigned index, bool taken) {
    FixedSpanOpcode op = lufia2_cursor_payout_opcodes[index].timing;
    op.cycles = taken ? 3u : 2u;
    return CursorPayoutOpcodeAdd(clock, op);
}

static bool CursorDefinitionCount(const CpuState *cpu, unsigned *count) {
    const uint32_t pointer = cpu->ram[8u] | (uint32_t)cpu->ram[9u] << 8 |
        (uint32_t)cpu->ram[10u] << 16;
    const unsigned bank = pointer >> 16;
    const unsigned at = pointer & 0xffffu;
    if (at > 0xffeeu)
        return false;
    if (bank == 0x7eu || bank == 0x7fu) {
        *count = CursorPayoutWord(cpu, bank, at + 16u);
        const unsigned destination = (unsigned)cpu->DB << 16 | 0x68d8u;
        if (pointer < destination + 114u && pointer + 114u > destination)
            return false;
    } else {
        if ((bank & 0x7fu) >= 0x40u || at < 0x8000u)
            return false;
        const unsigned offset = (bank & 0x7fu) * 0x8000u + (at & 0x7fffu) + 16u;
        if (offset + 1u >= g_snes->cart->romSize)
            return false;
        *count = g_snes->cart->rom[offset] | (unsigned)g_snes->cart->rom[offset + 1u] << 8;
    }
    return *count && *count <= 24u && at + 18u + *count * 4u <= 0x10000u;
}

static bool PlanCursorDefinition(CursorPayoutClock *clock) {
    unsigned count;
    if (!CursorDefinitionCount(clock->call.cpu, &count) ||
        !CursorPayoutRange(clock, CP_PC_A000, CP_PC_A00B, 0u, 0u))
        return false;
    for (unsigned byte = 0u; byte < 16u; ++byte) {
        if (!CursorPayoutRange(clock, CP_PC_A00B, CP_PC_A012, 0u, byte) ||
            !CursorPayoutBranch(clock, CP_PC_A012, byte != 15u))
            return false;
    }
    if (!CursorPayoutRange(clock, CP_PC_A014, CP_PC_A01E, 0u, 16u))
        return false;
    for (unsigned word = 0u; word < count * 2u; ++word) {
        if (!CursorPayoutRange(clock, CP_PC_A01E, CP_PC_A026, 0u, 16u + word * 2u) ||
            !CursorPayoutBranch(clock, CP_PC_A026, word + 1u < count * 2u))
            return false;
    }
    clock->next = 0x84a029u;
    clock->returning = true;
    return CursorPayoutRange(clock, CP_PC_A028, CP_PC_A029, 0u, 0u);
}

static bool PlanCursorSprites(CursorPayoutClock *clock, bool pop) {
    const CpuState *cpu = clock->call.cpu;
    unsigned depth = CursorPayoutWord(cpu, cpu->DB, 0x685eu);
    if (pop) {
        if (!depth || depth > 5u) return false;
        --depth;
    } else if (depth >= 5u) return false;
    const unsigned record = depth * 10u;
    const unsigned count = CursorPayoutWord(cpu, cpu->DB,
        pop ? 0x6862u + record : 0x68e8u);
    const unsigned oam = CursorPayoutWord(cpu, cpu->DB,
        pop ? 0x6860u + record : 0x69d8u);
    if (!count || count > 16u || oam > 0x200u - count * 4u || (oam & 3u))
        return false;
    if (pop) {
        if (!CursorPayoutRange(clock, CP_PC_A0DA, CP_PC_A0F4, record, 0u))
            return false;
        for (unsigned sprite = 0u; sprite < count; ++sprite) {
            if (!CursorPayoutRange(clock, CP_PC_A0F4, CP_PC_A105, 0u, oam + sprite * 4u) ||
                !CursorPayoutBranch(clock, CP_PC_A105, sprite + 1u < count))
                return false;
        }
        clock->next = 0x84a110u;
        return CursorPayoutRange(clock, CP_PC_A107, CP_PC_A110, 0u, 0u);
    }
    if (!CursorPayoutRange(clock, CP_PC_A02A, CP_PC_A03F, record, 0u) ||
        !CursorPayoutRange(clock, CP_PC_A03F, CP_PC_A070, record, 0u) ||
        !CursorPayoutRange(clock, CP_PC_A070, CP_PC_A09A, depth * 2u, 8u) ||
        !CursorPayoutRange(clock, CP_PC_A09A, CP_PC_A0AE, record, 16u))
        return false;
    for (unsigned sprite = 0u; sprite < count; ++sprite) {
        if (!CursorPayoutRange(clock, CP_PC_A0AE, CP_PC_A0C7, oam + sprite * 4u,
                18u + sprite * 4u) ||
            !CursorPayoutBranch(clock, CP_PC_A0C7, sprite + 1u < count))
            return false;
    }
    clock->next = 0x84a0d8u;
    return CursorPayoutRange(clock, CP_PC_A0C9, CP_PC_A0D8, 0u, 0u);
}

static bool PlanAwardStep(CursorPayoutClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    const unsigned step = clock->span.count && clock->timing[0].pc == 0xc7ceu
        ? 10000u : CursorPayoutWord(cpu, cpu->DB, 0x69e4u);
    const bool negative = ((uint16_t)(CursorPayoutWord(cpu, 0u, 0u) - step) & 0x8000u) != 0u;
    if (!CursorPayoutRange(clock, CP_PC_C7D4, CP_PC_C7DA, 0u, 0u) ||
        !CursorPayoutBranch(clock, CP_PC_C7DA, !negative))
        return false;
    if (!negative) {
        clock->next = 0x84c7eeu;
        return CursorPayoutRange(clock, CP_PC_C7E9, CP_PC_C7EE, 0u, 0u);
    }
    if (!CursorPayoutRange(clock, CP_PC_C7DC, CP_PC_C7E2, 0u, 0u) ||
        !CursorPayoutBranch(clock, CP_PC_C7E2, step == 1u))
        return false;
    clock->next = step == 1u ? 0x84c815u : 0x84c7e7u;
    return step == 1u ? CursorPayoutRange(clock, CP_PC_C812, CP_PC_C815, 0u, 0u)
                     : CursorPayoutRange(clock, CP_PC_C7E4, CP_PC_C7E7, 0u, 0u);
}

static bool PlanAward(CursorPayoutClock *clock, uint32_t pc) {
    unsigned first, end;
    switch (pc) {
    case 0x84c7a6u: first = CP_PC_C7A6; end = CP_PC_C7AF; break;
    case 0x84c7afu: first = CP_PC_C7AF; end = CP_PC_C7B9; break;
    case 0x84c7b9u: first = CP_PC_C7B9; end = CP_PC_C7C3; break;
    case 0x84c7c3u: first = CP_PC_C7C3; end = CP_PC_C7CE; break;
    case 0x84c7ceu:
        return CursorPayoutRange(clock, CP_PC_C7CE, CP_PC_C7D4, 0u, 0u) && PlanAwardStep(clock);
    case 0x84c7d4u: return PlanAwardStep(clock);
    case 0x84c7e7u:
        return CursorPayoutRange(clock, CP_PC_C7E7, CP_PC_C7E9, 0u, 0u) && PlanAwardStep(clock);
    case 0x84c7eeu: first = CP_PC_C7EE; end = CP_PC_C7F8; break;
    case 0x84c7f8u: first = CP_PC_C7F8; end = CP_PC_C802; break;
    case 0x84c802u: first = CP_PC_C802; end = CP_PC_C80B; break;
    case 0x84c80bu: first = CP_PC_C80B; end = CP_PC_C80E; break;
    case 0x84c80eu:
        return CursorPayoutRange(clock, CP_PC_C80E, CP_PC_C812, 0u, 0u) && PlanAwardStep(clock);
    case 0x84c815u: first = CP_PC_C815; end = CP_PC_C818; break;
    case 0x84c818u: clock->returning = true; clock->next = pc; return true;
    default: return false;
    }
    clock->next = 0x840000u | lufia2_cursor_payout_opcodes[end].timing.pc;
    return CursorPayoutRange(clock, first, end, 0u, 0u);
}

static bool PrepareCursorPayoutClock(CursorPayoutClock *clock, uint32_t pc) {
    static const uint32_t first[] = {0x84a000u, 0x84a02au, 0x84a0dau, 0x84c7a6u};
    static const uint32_t end[] = {0x84a02au, 0x84a0dau, 0x84a112u, 0x84c819u};
    CpuState *cpu = clock->call.cpu;
    if (!cpu->ram || cpu->PB != 0x84u || cpu->D || cpu->_flag_D || cpu->x_flag ||
        cpu->m_flag > 1u || (cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        clock->call.frame.hrv != 2u || cpu->S < 0x1f20u || cpu->S > 0x1ff8u ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !g_snes || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || !g_snes->cart->rom ||
        g_snes->cart->romSize < 0x280000u || !g_snes->hdmaBeamOff ||
        g_snes->vPos >= 262u || !Lufia2DecompFrameRangeQuiet(first[clock->operation], end[clock->operation]))
        return false;
    if (clock->operation == LUFIA2_CURSOR_PAY_AWARD && cpu->m_flag != (pc == 0x84c80bu || pc == 0x84c80eu))
        return false;
    if ((pc == 0x84a0d8u || pc == 0x84a110u) && !cpu->m_flag)
        return false;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->master_bound = 64u;
    clock->returning = false;
    bool planned;
    if (clock->operation == LUFIA2_CURSOR_PAY_AWARD) planned = PlanAward(clock, pc);
    else if (pc == 0x84a000u) planned = PlanCursorDefinition(clock);
    else if (pc == 0x84a02au || pc == 0x84a0dau) planned = PlanCursorSprites(clock, pc == 0x84a0dau);
    else if (pc == 0x84a0d8u || pc == 0x84a110u) {
        clock->next = pc + 1u;
        clock->returning = true;
        planned = CursorPayoutRange(clock, pc == 0x84a0d8u ? CP_PC_A0D8 : CP_PC_A110,
            pc == 0x84a0d8u ? CP_PC_A0D9 : CP_PC_A111, 0u, 0u);
    } else return false;
    if (!planned) return false;
    const uint64_t budget = Lufia2RuntimeBudgetWithRefresh(clock->master_bound);
    if (cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, pc, 0x1ff8u, true, 1363u, budget))
        return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if ((uint64_t)lines * 1364u - g_snes->hPos <= budget)
        return false;
    return Lufia2RuntimeRefreshAligned(cpu);
}

static uint8_t CursorPayoutChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame) {
    CursorPayoutClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame);
    if (PrepareCursorPayoutClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s,
        clock->call.frame.hrv) + 1);
    return 0u;
}

RecompReturn Lufia2TimedCursorPayout(CpuState *cpu, Lufia2CursorPayoutOperation operation) {
    static const uint32_t entries[] = {0x84a000u, 0x84a02au, 0x84a0dau, 0x84c7a6u};
    assert((unsigned)operation < sizeof entries / sizeof *entries);
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    CursorPayoutClock clock;
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    clock.operation = operation;
    if (!PrepareCursorPayoutClock(&clock, entries[operation]))
        return Lufia2BridgeFallback(cpu, &frame, entries[operation]);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (operation) {
    case LUFIA2_CURSOR_LOAD_DEFINITION: result = Lufia2SpecialMenuLoadCursorDefinition(&memory, &state); break;
    case LUFIA2_CURSOR_PUSH: result = Lufia2SpecialMenuPushCursor(&memory, &state, CursorPayoutChild, &clock); break;
    case LUFIA2_CURSOR_POP: result = Lufia2SpecialMenuPopCursor(&memory, &state, CursorPayoutChild, &clock); break;
    default: result = Lufia2SpecialMenuPayAward(&memory, &state, CursorPayoutChild, &clock); break;
    }
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && clock.returning &&
        clock.next == result.pc && clock.span.index == clock.span.count && !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
