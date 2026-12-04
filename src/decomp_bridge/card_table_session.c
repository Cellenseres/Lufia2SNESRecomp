#include "card_table_session.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_CARD_TABLE)
#include "bridge_call_frame.h"
#include "card_table_session_timing.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/card_table.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"
#include "wram_words.h"

extern Snes *g_snes;

typedef Lufia2ExecutionResult (*CardTableSessionFunction)(const Lufia2Memory *,
    Lufia2CpuState *, Lufia2PushedChildCall, void *);

enum { CARD_TABLE_SESSION_CAPACITY = 768u };

typedef struct CardTableSessionClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[CARD_TABLE_SESSION_CAPACITY];
    ActorPushedCall call;
    uint32_t next;
    bool returning;
} CardTableSessionClock;

typedef struct CardTableProjection {
    uint16_t y;
    uint16_t stake;
} CardTableProjection;

static bool AppendCardTablePhase(CardTableSessionClock *clock, uint16_t pc,
                                 CardTableProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const MinigameTimingPhase *phase = Lufia2FindCardTableSessionPhase(pc);
        if (!phase) return false;
        for (unsigned i = 0u; i < phase->count; ++i) {
            const FixedSpanOpcode op = phase->opcodes[i];
            const unsigned copies = op.pc == 0xdabbu || op.pc == 0xdac7u ||
                op.pc == 0xf3aau || op.pc == 0xf3b6u ? 256u : 1u;
            if (clock->span.count + copies >= CARD_TABLE_SESSION_CAPACITY) return false;
            for (unsigned copy = 0u; copy < copies; ++copy)
                clock->timing[clock->span.count++] = op;
            switch (op.pc) {
            case 0xdbb3u: projection.y = 3u; break;
            case 0xdbbeu:
            case 0xf494u: --projection.y; break;
            case 0xf45au: projection.stake = cpu->ram[0x30u]; break;
            case 0xf490u: projection.y = (uint16_t)(cpu->A + 10u); break;
            default: break;
            }
        }
        if (phase->return_pc) {
            clock->returning = true;
            clock->next = 0x840000u | phase->return_pc;
        }
        if (!phase->branch) return true;
        bool taken;
        uint16_t target;
        switch (phase->branch) {
        case 0xdb6cu: taken = Lufia2ReadWramWord(cpu, 0x71aeu) != 0u; target = 0xdb7fu; break;
        case 0xdb71u: taken = Lufia2ReadWramWord(cpu, 0xb57u) != 0u; target = 0xdb7fu; break;
        case 0xdb7au: taken = Lufia2ReadWramWord(cpu, 0xb55u) >= 10u; target = 0xdb7fu; break;
        case 0xdb8bu: taken = Lufia2ReadWramWord(cpu, 0x7184u) != 0u; target = 0xdb90u; break;
        case 0xdb9fu: taken = !(Lufia2ReadWramWord(cpu, 0x7170u) & 6u); target = 0xdbaau; break;
        case 0xdba5u: taken = (uint16_t)(cpu->A - 1u) != 0u; target = 0xdbaau; break;
        case 0xdbbfu: taken = projection.y != 0u; target = 0xdbb6u; break;
        case 0xdbcdu: taken = !Lufia2ReadWramWord(cpu, 0x71aeu); target = 0xdc26u; break;
        case 0xdc24u:
            taken = !((uint16_t)(Lufia2ReadWramWord(cpu, 0x71aeu) - 1u) & 0x8000u);
            target = 0xdbd8u; break;
        case 0xdc2cu: taken = !(Lufia2ReadWramWord(cpu, 0x7170u) & 6u); target = 0xdc34u; break;
        case 0xf463u: taken = Lufia2ReadWramWord(cpu, 0xb57u) != 0u; target = 0xf471u; break;
        case 0xf46cu:
            taken = Lufia2ReadWramWord(cpu, 0xb55u) >= projection.stake;
            target = 0xf471u; break;
        case 0xf47du: taken = Lufia2ReadWramWord(cpu, 0x7184u) != 0u; target = 0xf482u; break;
        case 0xf495u: taken = projection.y != 0u; target = 0xf491u; break;
        default: return false;
        }
        if (clock->span.count == CARD_TABLE_SESSION_CAPACITY) return false;
        clock->timing[clock->span.count++] = (FixedSpanOpcode){phase->branch, 2u,
            (uint8_t)(taken ? 3u : 2u), 0u};
        pc = taken ? target : (uint16_t)(phase->branch + 2u);
    }
}

static bool CardTableWindowSupported(const CardTableSessionClock *clock) {
    CpuState *cpu = clock->call.cpu;
    unsigned budget = 64u;
    for (unsigned i = 0u; i < clock->span.count; ++i) {
        const FixedSpanOpcode *op = clock->timing + i;
        budget += op->fetched * cpu_region_speed(clock->span.bank | op->pc) +
            op->data_bytes * 12u + (op->cycles - op->fetched - op->data_bytes) * 6u;
    }
    budget = (unsigned)Lufia2RuntimeBudgetWithRefresh(budget);
    if (cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x84da9bu, 0x1ffcu, true, 1363u, budget) ||
        !g_snes->hdmaBeamOff || g_snes->vPos >= 262u) return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if (lines * 1364u - g_snes->hPos <= budget) return false;
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareCardTableSessionClock(CardTableSessionClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->next = pc;
    clock->returning = false;
    if (!cpu->ram || !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x140000u ||
        pc >> 16 != 0x84u || cpu->PB != 0x84u || cpu->emulation ||
        cpu->m_flag > 1u || cpu->x_flag > 1u || cpu->host_return_valid < 2u ||
        cpu->host_return_valid > 3u || cpu->S < 0x1f20u || cpu->S > 0x1ffcu ||
        cpu->D || cpu->_flag_D) return false;
    const MinigameTimingPhase *phase = Lufia2FindCardTableSessionPhase((uint16_t)pc);
    if (!phase) return false;
    const bool entry = pc == 0x84da9bu || pc == 0x84f38au;
    if (!entry) {
        if (cpu->x_flag) return false;
        const bool normalizes = pc == 0x84dad4u || pc == 0x84f3c3u ||
            pc == 0x84dafau || pc == 0x84f3e9u || pc == 0x84db5cu ||
            pc == 0x84f44eu || pc == 0x84dbffu || pc == 0x84dc16u ||
            pc == 0x84dc1fu || pc == 0x84dc34u;
        if (!normalizes && cpu->m_flag != phase->byte_mode) return false;
    }
    const bool gameplay = (pc >= 0x84db25u && pc < 0x84dc55u) ||
        (pc >= 0x84f414u && pc < 0x84f4c6u);
    if (gameplay ? cpu->DB != 0x7eu :
        (cpu->DB != 0u && cpu->DB != 0x80u && cpu->DB != 0x7eu && cpu->DB != 0x7fu))
        return false;
    const CardTableProjection projection = {cpu->Y, Lufia2ReadWramWord(cpu, 0x71b6u)};
    return AppendCardTablePhase(clock, (uint16_t)pc, projection) && CardTableWindowSupported(clock);
}

static uint8_t CardTableChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    CardTableSessionClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size)) return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareCardTableSessionClock(clock, landing)) return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s,
        clock->call.frame.hrv) + 1);
    return 0u;
}

static void FinishCardTableBoundary(CardTableSessionClock *clock, uint32_t pc) {
    unsigned end = clock->span.index;
    while (end < clock->span.count && (clock->span.bank | clock->timing[end].pc) != pc) {
        assert(!clock->timing[end].data_bytes);
        ++end;
    }
    assert(end < clock->span.count && !clock->span.remaining);
    clock->span.count = end;
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->span.index == end && !clock->span.remaining);
}

RecompReturn Lufia2TimedCardTableSession(CpuState *cpu, uint32_t entry) {
    const CardTableSessionFunction run = entry == 0x84da9bu ? Lufia2CardTableRunSession :
        entry == 0x84f38au ? Lufia2CardTableRunAlternateSession : NULL;
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    CardTableSessionClock clock = {0};
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!run || cpu->host_return_valid != 2u || !PrepareCardTableSessionClock(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, CardTableChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED) {
        FinishCardTableBoundary(&clock, result.pc);
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    }
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.returning && clock.next == result.pc &&
        clock.span.index == clock.span.count && !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
