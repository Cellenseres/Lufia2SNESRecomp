#ifndef LUFIA2_CARD_TABLE_SPAN_H
#define LUFIA2_CARD_TABLE_SPAN_H

#include "bridge_call_frame.h"
#include "card_table_indexed_timing.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

enum { LUFIA2_CARD_TABLE_BANK = 0x840000u, LUFIA2_CARD_TABLE_SPAN_CAPACITY = 512u };

typedef struct CardTableClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[LUFIA2_CARD_TABLE_SPAN_CAPACITY];
    ActorPushedCall call;
    unsigned root;
    uint32_t next;
    bool returning;
} CardTableClock;

typedef struct CardTableEntry {
    uint32_t entry;
    uint32_t return_pc;
} CardTableEntry;

static inline bool Lufia2CardTableCallSupported(const ActorPushedCall *call, uint32_t pc) {
    extern Snes *g_snes;
    const CpuState *cpu = call->cpu;
    return cpu->ram && g_snes && g_snes->dma && g_snes->cart && g_snes->cart->rom &&
           g_snes->cart->type == CART_LOROM && g_snes->cart->romSize >= 0x28000u &&
           cpu->PB == 0x84u && pc >> 16 == 0x84u && !cpu->emulation && !cpu->D && !cpu->_flag_D &&
           cpu->m_flag <= 1u && cpu->x_flag <= 1u && call->frame.hrv == 2u &&
           cpu->host_return_valid >= 2u && cpu->host_return_valid <= 3u && cpu->S >= 0x1f20u &&
           cpu->S <= 0x1ff7u && (cpu->DB == 0x7eu || cpu->DB == 0x7fu);
}

static inline unsigned Lufia2CardTableOpcodeBudget(FixedSpanOpcode op) {
    return op.fetched * cpu_region_speed(LUFIA2_CARD_TABLE_BANK | op.pc) +
           op.data_bytes * LUFIA2_MAX_BUS_ACCESS_CLOCKS +
           (op.cycles - op.fetched - op.data_bytes) * 6u;
}

static inline uint64_t Lufia2CardTableBudgetWithRefresh(uint64_t budget) {
    return budget + LUFIA2_WRAM_REFRESH_CLOCKS *
                        (budget / (LUFIA2_SCANLINE_CLOCKS - LUFIA2_WRAM_REFRESH_CLOCKS) + 1u);
}

static inline uint64_t Lufia2CardTableSpanBudget(const FixedSpanClock *span) {
    uint64_t budget = 64u;
    for (unsigned i = 0u; i < span->count; ++i)
        budget += Lufia2CardTableOpcodeBudget(span->timing[i]);
    return Lufia2CardTableBudgetWithRefresh(budget);
}

static inline bool Lufia2CardTableTimingWindowSupported(const CpuState *cpu, uint32_t entry,
                                                        uint64_t budget) {
    extern Snes *g_snes;
    if (cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget || !g_snes->hdmaBeamOff || g_snes->vPos >= 262u ||
        g_snes->hPos >= LUFIA2_SCANLINE_CLOCKS ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ff7u, true,
                                              LUFIA2_SCANLINE_CLOCKS - 1u, budget))
        return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if ((uint64_t)lines * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget)
        return false;
    return Lufia2RuntimeRefreshAligned(cpu);
}

static inline void Lufia2CardTableStartPlan(CardTableClock *clock, uint32_t return_pc) {
    clock->span = (FixedSpanClock){
        .cpu = clock->call.cpu, .bank = LUFIA2_CARD_TABLE_BANK, .timing = clock->timing};
    clock->next = return_pc;
    clock->returning = true;
}

static inline bool Lufia2CardTableAppendOpcode(CardTableClock *clock, FixedSpanOpcode op) {
    if (clock->span.count == LUFIA2_CARD_TABLE_SPAN_CAPACITY)
        return false;
    clock->timing[clock->span.count++] = op;
    return true;
}

static inline bool Lufia2CardTableAppendRange(CardTableClock *clock,
                                              const CardTableIndexedOpcode *records, unsigned first,
                                              unsigned last, uint16_t x, uint16_t y) {
    for (unsigned index = first; index <= last; ++index) {
        const CardTableIndexedOpcode *record = &records[index];
        if (!Lufia2CardTableAppendOpcode(clock, Lufia2CardTableIndexedTiming(record, x, y)))
            return false;
        x = (uint16_t)(x + record->advance_x);
        y = (uint16_t)(y + record->advance_y);
    }
    return true;
}

static inline bool Lufia2CardTableAppendBranch(CardTableClock *clock,
                                               const CardTableIndexedOpcode *records,
                                               unsigned index, bool taken) {
    FixedSpanOpcode op = records[index].timing;
    op.cycles = taken ? 3u : 2u;
    return Lufia2CardTableAppendOpcode(clock, op);
}

static inline bool Lufia2CardTablePlanChild(CardTableClock *clock,
                                            const CardTableIndexedOpcode *record) {
    if (!Lufia2CardTableAppendOpcode(clock, Lufia2CardTableIndexedTiming(record, 0u, 0u)))
        return false;
    clock->next = LUFIA2_CARD_TABLE_BANK | (record->timing.pc + record->timing.fetched);
    clock->returning = false;
    return true;
}

static inline uint8_t Lufia2CardTableRunChild(CardTableClock *clock, Lufia2CpuState *state,
                                              uint32_t target, uint32_t site, uint8_t frame_size,
                                              bool (*prepare)(CardTableClock *, uint32_t)) {
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    assert(!clock->returning && clock->next == site + frame_size + 1u);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (prepare(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
                                             clock->call.cpu, landing, landing,
                                             clock->call.frame.entry_s, clock->call.frame.hrv) +
                                         1);
    return 0u;
}

static inline RecompReturn Lufia2CardTableFinishSpan(CardTableClock *clock,
                                                     const Lufia2CpuState *state,
                                                     Lufia2ExecutionResult result) {
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock->call.unwound - 1);
    CpuState *cpu = clock->call.cpu;
    const ActorBridgeFrame *frame = &clock->call.frame;
    Lufia2BridgeStoreCpuState(cpu, state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame->entry_s, frame->hrv);
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->returning && result.pc == clock->next && clock->span.index == clock->span.count &&
           !clock->span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, frame, result.pc);
}

#endif
