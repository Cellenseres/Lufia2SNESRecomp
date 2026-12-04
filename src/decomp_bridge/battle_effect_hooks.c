#include "battle_effect_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
#include "lufia2/battle_effect_slot_steps.h"

enum { EFFECT_SLOT_COUNTER_ADDRESS = 0x15ebu };

bool Lufia2DecompEffectSlotHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleEffectSlotHook &&
        (pc == 0x818a7eu || pc == 0x818ac1u ||
         pc == 0x818aaau || pc == 0x818b1bu
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_COUNTER_API)
         || pc == 0x818ab4u || pc == 0x818b25u
#endif
        );
}

static unsigned EffectSlotHeaderBudget(const CpuState *cpu, unsigned fetch) {
    if (!cpu->ram[cpu->Y])
        return 5u * fetch + 20u;
    return 14u * fetch + (cpu->ram[cpu->Y + 1u] == 1u ? 54u : 60u);
}

static unsigned EffectSlotClockBudget(const CpuState *cpu, uint32_t entry,
                                     bool advance) {
    const unsigned fetch = cpu_region_speed(entry);
    unsigned budget = advance ? 0u : EffectSlotHeaderBudget(cpu, fetch);
    if (!advance && cpu->ram[cpu->Y] && cpu->ram[cpu->Y + 1u] == 1u)
        return budget;
    budget += 15u * fetch + 58u;
    if (cpu->ram[EFFECT_SLOT_COUNTER_ADDRESS] == 1u)
        budget -= 6u;
    return budget;
}

static bool EffectSlotClockStateSupported(const CpuState *cpu) {
    if (cpu->m_flag != 1u || cpu->x_flag ||
        cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || !cpu->ram ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !g_snes || g_snes->ram != cpu->ram)
        return false;
    return true;
}

static bool EffectSlotGridSupported(unsigned y, bool actors) {
    const unsigned base = actors ? 0x54b7u : 0x4f8fu;
    const unsigned stride = actors ? 0x2du : 0x2cu;
    const unsigned slots = actors ? 64u : 30u;
    if (y < base || (y - base) % stride || (y - base) / stride >= slots)
        return false;
    return true;
}

static bool EffectSlotClockContextSupported(const CpuState *cpu, uint32_t entry,
                                     bool actors, bool advance) {
    const uint32_t expected = actors
        ? (advance ? 0x818b1bu : 0x818ac1u)
        : (advance ? 0x818aaau : 0x818a7eu);
    return entry == expected && EffectSlotClockStateSupported(cpu) &&
        EffectSlotGridSupported(cpu->Y, actors);
}

static bool EffectSlotClockWindowSupported(const CpuState *cpu,
    uint32_t entry, unsigned budget) {
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return false;
    if (!charged || phase + budget >= 1364u)
        budget += 40u;
    if (cpu->master_cycles > UINT64_MAX - budget)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
        g_snes->hPos < 1024u ? 1024u : 1364u;
    if (Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false,
            fence - budget - 1u, budget))
        return true;
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return false;
#endif
    if (cpu != &g_cpu || charged != cpu->master_cycles ||
        !g_snes->hdmaBeamOff || !g_snes->dma || g_snes->dma->hdmaPendingInit ||
        !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->superfx ||
        g_snes->cart->cx4 || g_snes->cart->dsp1 || g_snes->cart->sdd1 ||
        g_snes->cart->sa1 || g_snes->vPos >= 262u ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false,
            1363u, budget))
        return false;
    /* Per-opcode clocks retain line ends; VBlank and frame edges stay outside. */
    const unsigned edge = g_snes->vPos < 225u ? 225u : 262u;
    return budget < (edge - g_snes->vPos) * 1364u - g_snes->hPos;
}

static bool EffectSlotClockSupported(const CpuState *cpu, uint32_t entry,
                                     bool actors, bool advance) {
    if (!EffectSlotClockContextSupported(cpu, entry, actors, advance) ||
        !EffectSlotClockWindowSupported(cpu, entry,
            EffectSlotClockBudget(cpu, entry, advance)))
        return false;
    if (!Lufia2DecompFrameRangeAllows(entry, entry + (advance ? 15u : 14u),
                                     Lufia2DecompEffectSlotHookOwned))
        return false;
    if (!advance && (!cpu->ram[cpu->Y] || cpu->ram[cpu->Y + 1u] != 1u)) {
        const uint32_t cursor = actors ? 0x818b1bu : 0x818aaau;
        if (!Lufia2DecompFrameRangeAllows(cursor, cursor + 15u, Lufia2DecompEffectSlotHookOwned))
            return false;
    }
    return true;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_CURSORS)
static bool EffectSlotCursorClockSupported(const CpuState *cpu, uint32_t entry,
                                           bool actors) {
    return EffectSlotClockContextSupported(cpu, entry, actors, true) &&
        EffectSlotClockWindowSupported(cpu, entry,
            10u * cpu_region_speed(entry) + 30u) &&
        Lufia2DecompFrameRangeAllows(entry, entry + 10u, Lufia2DecompEffectSlotHookOwned);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_HEADERS)
static bool EffectSlotHeaderClockSupported(const CpuState *cpu, uint32_t entry,
                                           bool actors) {
    return EffectSlotClockContextSupported(cpu, entry, actors, false) &&
        EffectSlotClockWindowSupported(cpu, entry,
            EffectSlotHeaderBudget(cpu, cpu_region_speed(entry))) &&
        Lufia2DecompFrameRangeAllows(entry, entry + 14u, Lufia2DecompEffectSlotHookOwned);
}
#endif

static unsigned EffectSlotAdvanceTiming(
    FixedSpanOpcode *timing, unsigned count, bool actors, bool repeats) {
    const uint16_t base = actors ? 0x8b1bu : 0x8aaau;
    timing[count++] = (FixedSpanOpcode){base, 2u, 3u, 0u};
    timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 2u), 1u, 2u, 0u};
    timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 3u), 1u, 2u, 0u};
    timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 4u), 3u, 3u, 0u};
    timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 7u), 1u, 2u, 0u};
    timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 8u), 2u, 3u, 0u};
    timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 10u), 3u, 6u, 2u};
    timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 13u), 2u,
        (uint8_t)(repeats ? 3u : 2u), 0u};
    return count;
}

#if defined(LUFIA2_BATTLE_EFFECT_SLOT_COUNTER_API)
static void EffectSlotCounterStep(CpuState *cpu, uint32_t entry) {
    const bool actors = entry == 0x818b25u;
    const unsigned stride = actors ? 0x2du : 0x2cu;
    if (!EffectSlotClockStateSupported(cpu) || cpu->Y < stride ||
        !EffectSlotGridSupported(cpu->Y - stride, actors))
        return;
    const bool repeats = cpu->ram[EFFECT_SLOT_COUNTER_ADDRESS] != 1u;
    const unsigned budget = 5u * cpu_region_speed(entry) + (repeats ? 28u : 22u);
    if (!EffectSlotClockWindowSupported(cpu, entry, budget) ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 5u, Lufia2DecompEffectSlotHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, entry + 5u, Lufia2BattleEffectSlotHook) < 2u)
        return;
    static const FixedSpanOpcode timing[2][2][2] = {
        {{{0x8ab4u, 3u, 6u, 2u}, {0x8ab7u, 2u, 2u, 0u}},
         {{0x8ab4u, 3u, 6u, 2u}, {0x8ab7u, 2u, 3u, 0u}}},
        {{{0x8b25u, 3u, 6u, 2u}, {0x8b28u, 2u, 2u, 0u}},
         {{0x8b25u, 3u, 6u, 2u}, {0x8b28u, 2u, 3u, 0u}}}
    };
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
    clock.timing = timing[actors][repeats];
    clock.count = 2u;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state = {0};
    state.program_bank = 0x81u;
    state.data_bank = cpu->DB;
    state.accumulator_is_8_bit = 1u;
    const Lufia2ExecutionResult result =
        Lufia2BattleEffectSlotCounterStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    cpu->_flag_N = state.negative;
    cpu->_flag_Z = state.zero;
    cpu_mirrors_to_p(cpu);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

typedef struct EffectSlotStepResult {
    uint32_t next_pc;
    unsigned opcodes;
    unsigned progress_mask;
} EffectSlotStepResult;

static bool RunEffectSlotStep(CpuState *cpu, uint32_t entry,
                              EffectSlotStepResult *step) {
    const bool actors = entry == 0x818ac1u || entry == 0x818b1bu;
    const bool advance = entry == 0x818aaau || entry == 0x818b1bu;
    bool header_only = false;
    bool cursor_only = false;
    if (!EffectSlotClockSupported(cpu, entry, actors, advance)) {
        if (advance) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_CURSORS)
            if (!EffectSlotCursorClockSupported(cpu, entry, actors))
                return false;
            cursor_only = true;
#else
            return false;
#endif
        } else {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_HEADERS)
            if (!EffectSlotHeaderClockSupported(cpu, entry, actors))
                return false;
            header_only = true;
#else
            return false;
#endif
        }
    }
    FixedSpanOpcode timing[14];
    unsigned count = 0u;
    bool expired = false;
    if (!advance) {
        const uint16_t base = actors ? 0x8ac1u : 0x8a7eu;
        const bool active = cpu->ram[cpu->Y] != 0u;
        timing[count++] = (FixedSpanOpcode){base, 3u, 5u, 1u};
        timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 3u), 2u,
            (uint8_t)(active ? 2u : 3u), 0u};
        if (active) {
            expired = cpu->ram[cpu->Y + 1u] == 1u;
            timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 5u), 3u, 5u, 1u};
            timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 8u), 1u, 2u, 0u};
            timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 9u), 3u, 6u, 1u};
            timing[count++] = (FixedSpanOpcode){(uint16_t)(base + 12u), 2u,
                (uint8_t)(expired ? 2u : 3u), 0u};
        }
    }
    if (!expired && !header_only) {
        const bool repeats = cpu->ram[EFFECT_SLOT_COUNTER_ADDRESS] != 1u;
        count = EffectSlotAdvanceTiming(timing, count, actors, repeats);
        if (cursor_only)
            count -= 2u;
    }
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
    clock.timing = timing;
    clock.count = count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_CURSORS)
    if (cursor_only)
        result = Lufia2BattleEffectAdvanceCursorStep(&memory, &state, entry);
    else
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_HEADERS)
    if (header_only)
        result = Lufia2BattleEffectSlotHeaderStep(&memory, &state, entry);
    else
#endif
    if (actors)
        result = advance ? Lufia2BattleEffectActorAdvanceStep(&memory, &state)
                         : Lufia2BattleEffectActorSlotStep(&memory, &state);
    else
        result = advance ? Lufia2BattleEffectScriptAdvanceStep(&memory, &state)
                         : Lufia2BattleEffectScriptSlotStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    *step = (EffectSlotStepResult){result.pc, clock.count, clock.progress_mask};
    return true;
}


void Lufia2BattleEffectSlotHook(CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_BATTLE_EFFECT_SLOT_COUNTER_API)
    if (entry == 0x818ab4u || entry == 0x818b25u) {
        EffectSlotCounterStep(cpu, entry);
        return;
    }
#endif
    const bool actors = entry == 0x818ac1u || entry == 0x818b1bu;
    const uint32_t first = actors ? 0x818ac1u : 0x818a7eu;
    const uint32_t cursor = actors ? 0x818b1bu : 0x818aaau;
    unsigned budget = Lufia2DecompFrameOwnedSpanBudget(
        first, first + 14u, Lufia2BattleEffectSlotHook);
    const unsigned cursor_budget = Lufia2DecompFrameOwnedSpanBudget(
        cursor, cursor + 15u, Lufia2BattleEffectSlotHook);
    if (budget > cursor_budget)
        budget = cursor_budget;
    unsigned total = 0u;
    unsigned last_progress = 0u;
    uint32_t next = entry;
    do {
        EffectSlotStepResult step;
        if (!RunEffectSlotStep(cpu, next, &step))
            break;
        for (unsigned opcode = 0u, mask = step.progress_mask; mask;
             ++opcode, mask >>= 1u)
            if (mask & 1u)
                last_progress = total + opcode + 1u;
        total += step.opcodes;
        next = step.next_pc;
        /* Each remaining slot phase can retire at most fourteen opcodes. */
    } while ((next == first || next == cursor) &&
             total <= budget && budget - total >= 14u);
    if (total) {
        Lufia2DecompFrameReturnCompleteSpan(total, last_progress);
        interp_bridge_pre_opcode_redirect(next);
    }
}

#if defined(LUFIA2_BATTLE_EFFECT_SLOT_BEGIN_API)
typedef struct EffectBeginSlotClock {
    FixedSpanClock span;
    uint16_t product;
} EffectBeginSlotClock;

static uint8_t EffectBeginSlotRead(void *context, uint32_t address) {
    EffectBeginSlotClock *clock = context;
    FixedSpanClock *span = &clock->span;
    BeginFixedSpanOpcode(span);
    assert(span->index < span->count);
    if (span->timing[span->index].pc != 0x8ae5u)
        return FixedSpanRead(span, address);
    bool progress = false;
    uint8_t value;
    if (span->remaining == 2u) {
        assert(address == 0x4216u);
        clock->product = Lufia2DecompFrameReturnReadWord(
            span->cpu, address, address + 1u, &progress);
        value = (uint8_t)clock->product;
    } else {
        assert(span->remaining == 1u && address == 0x4217u);
        value = (uint8_t)(clock->product >> 8);
    }
    span->data_master += cpu_region_speed(address);
    span->progress |= progress;
    if (!--span->remaining)
        FinishFixedSpanOpcode(span);
    return value;
}

static void EffectBeginSlotWrite(void *context, uint32_t address, uint8_t value) {
    EffectBeginSlotClock *clock = context;
    FixedSpanWrite(&clock->span, address, value);
}

static unsigned EffectBeginSlotOpcodes(bool actor, bool motion) {
    return actor ? (motion ? 23u : 6u) : 4u;
}

bool Lufia2DecompEffectBeginSlotHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleEffectBeginSlotHook &&
        (pc == 0x818a8cu || pc == 0x818acfu);
}

static unsigned EffectBeginSlotBudget(uint32_t entry, bool motion) {
    const unsigned fetch = cpu_region_speed(entry);
    if (entry == 0x818a8cu)
        return 9u * fetch + 108u;
    return motion ? 57u * fetch + 326u : 14u * fetch + 128u;
}

static bool EffectBeginSlotSupported(const CpuState *cpu, uint32_t entry,
                                    bool actor, bool motion) {
#if defined(LUFIA2_HAVE_NATIVE_OPCODE_WINDOW_CONTEXT)
    if (!Lufia2DecompOpcodeWindowReady())
        return false;
#else
    return false;
#endif
    if ((entry != 0x818a8cu && entry != 0x818acfu) ||
        cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D ||
        cpu->m_flag != 1u || cpu->x_flag || !cpu->ram ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !g_snes || g_snes->ram != cpu->ram)
        return false;
    const unsigned base = actor ? 0x54b7u : 0x4f8fu;
    const unsigned stride = actor ? 0x2du : 0x2cu;
    if (cpu->Y < base || (cpu->Y - base) % stride ||
        (cpu->Y - base) / stride >= (actor ? 64u : 30u))
        return false;
    const unsigned budget = EffectBeginSlotBudget(entry, motion);
    if (cpu->master_cycles > UINT64_MAX - budget)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false,
            fence - budget - 1u, budget) &&
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, budget, 0x1fffu, false, false))
        return false;
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    const uint32_t end = actor ? 0x818b08u : 0x818a95u;
    return phase < 1364u && clock == cpu->master_cycles &&
        Lufia2DecompFrameRangeAllows(entry, end, Lufia2DecompEffectBeginSlotHookOwned) &&
        Lufia2DecompFrameSpanBudget(entry,
            end, Lufia2BattleEffectBeginSlotHook) >=
            EffectBeginSlotOpcodes(actor, motion);
}

void Lufia2BattleEffectBeginSlotHook(CpuState *cpu, uint32_t entry) {
    const bool actor = entry == 0x818acfu;
    const bool motion = actor && cpu->ram &&
        cpu->Y <= 0xffffu - 0x25u && cpu->ram[cpu->Y + 0x25u] < 0x80u;
    if (!EffectBeginSlotSupported(cpu, entry, actor, motion))
        return;
    static const FixedSpanOpcode script[] = {
        {0x8a8cu, 1u, 3u, 1u}, {0x8a8du, 3u, 6u, 2u},
        {0x8a90u, 2u, 4u, 2u}, {0x8a92u, 3u, 5u, 2u}
    };
    static const FixedSpanOpcode stationary[] = {
        {0x8acfu, 1u, 3u, 1u}, {0x8ad0u, 3u, 5u, 1u},
        {0x8ad3u, 2u, 3u, 0u}, {0x8b00u, 3u, 6u, 2u},
        {0x8b03u, 2u, 4u, 2u}, {0x8b05u, 3u, 5u, 2u}
    };
    static const FixedSpanOpcode moving[] = {
        {0x8acfu, 1u, 3u, 1u}, {0x8ad0u, 3u, 5u, 1u},
        {0x8ad3u, 2u, 2u, 0u}, {0x8ad5u, 4u, 5u, 1u},
        {0x8ad9u, 2u, 2u, 0u}, {0x8adbu, 4u, 5u, 1u},
        {0x8adfu, 2u, 3u, 0u}, {0x8ae1u, 3u, 3u, 0u},
        {0x8ae4u, 1u, 2u, 0u}, {0x8ae5u, 4u, 6u, 2u},
        {0x8ae9u, 1u, 2u, 0u}, {0x8aeau, 3u, 6u, 2u},
        {0x8aedu, 1u, 2u, 0u}, {0x8aeeu, 3u, 6u, 2u},
        {0x8af1u, 3u, 7u, 2u}, {0x8af4u, 3u, 6u, 2u},
        {0x8af7u, 1u, 2u, 0u}, {0x8af8u, 3u, 6u, 2u},
        {0x8afbu, 3u, 7u, 2u}, {0x8afeu, 2u, 3u, 0u},
        {0x8b00u, 3u, 6u, 2u}, {0x8b03u, 2u, 4u, 2u},
        {0x8b05u, 3u, 5u, 2u}
    };
    EffectBeginSlotClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x810000u;
    clock.span.timing = !actor ? script : motion ? moving : stationary;
    clock.span.count = EffectBeginSlotOpcodes(actor, motion);
    const Lufia2Memory memory = {
        EffectBeginSlotRead, EffectBeginSlotWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleEffectBeginSlotStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    assert(result.pc == (actor ? 0x818b08u : 0x818a95u));
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.span.count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_DISPATCH_STEPS)
#include "lufia2/battle_effect_slot_steps.h"

bool Lufia2DecompEffectDispatchHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleEffectDispatchHook &&
        (pc == 0x818a95u || pc == 0x818b08u);
}

static unsigned EffectDispatchPrepareBudget(uint32_t entry) {
    const bool actor = entry == 0x818b08u;
    const unsigned rom_bytes = actor ? 14u : 16u;
    const unsigned wram_and_internal = actor ? 126u : 120u;
    /* Code and stream share FastROM timing. */
    return rom_bytes * cpu_region_speed(entry) + wram_and_internal + 40u;
}

static bool EffectDispatchPrepareClockSupported(const CpuState *cpu,
                                                 uint32_t entry) {
    if ((entry != 0x818a95u && entry != 0x818b08u) ||
        cpu->PB != 0x81u || (cpu->DB != 0x7eu && cpu->DB != 0x81u &&
        cpu->DB != 0x95u) || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->D || cpu->_flag_D || !cpu->ram ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        cpu->ram[0xc5u] != 0x95u || !(cpu->ram[0xc4u] & 0x80u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !g_snes)
        return false;
    const unsigned budget = EffectDispatchPrepareBudget(entry);
    if (cpu->master_cycles > UINT64_MAX - budget)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false,
            fence - budget - 1u, budget) &&
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, budget, 0x1fffu, false, false))
        return false;
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    return phase < 1364u && clock == cpu->master_cycles &&
        Lufia2DecompFrameRangeAllows(entry,
            entry + (entry == 0x818b08u ? 13u : 15u), Lufia2DecompEffectDispatchHookOwned);
}

void Lufia2BattleEffectDispatchHook(CpuState *cpu, uint32_t entry) {
    if (!EffectDispatchPrepareClockSupported(cpu, entry))
        return;
    const FixedSpanOpcode script[] = {
        {0x8a95u, 2u, 6u, 4u}, {0x8a97u, 2u, 3u, 0u},
        {0x8a99u, 3u, 3u, 0u}, {0x8a9cu, 1u, 2u, 0u},
        {0x8a9du, 1u, 2u, 0u}, {0x8a9eu, 2u, 7u, 4u},
        {0x8aa0u, 2u, 3u, 0u}, {0x8aa2u, 1u, 3u, 1u},
        {0x8aa3u, 1u, 4u, 1u}
    };
    const FixedSpanOpcode actor[] = {
        {0x8b08u, 1u, 2u, 0u}, {0x8b09u, 2u, 6u, 4u},
        {0x8b0bu, 2u, 3u, 0u}, {0x8b0du, 1u, 2u, 0u},
        {0x8b0eu, 1u, 2u, 0u}, {0x8b0fu, 2u, 7u, 4u},
        {0x8b11u, 2u, 3u, 0u}, {0x8b13u, 1u, 3u, 1u},
        {0x8b14u, 1u, 4u, 1u}
    };
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
    clock.timing = entry == 0x818b08u ? actor : script;
    clock.count = 9u;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleEffectDispatchPrepareStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == 9u && !clock.remaining);
    assert(result.pc == 0x818aa4u || result.pc == 0x818b15u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(9u, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_FRAME_STEPS)
#include "lufia2/battle_effect_slot_steps.h"

enum { EFFECT_FRAME_ACTIVE_ADDRESS = 0x1becu };

uint32_t Lufia2DecompEffectFrameHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2BattleEffectFrameHook)
        return 0u;
    switch (pc) {
    case 0x818a76u:
    case 0x818ab9u:
        return pc + 8u;
    case 0x818b2du:
    case 0x818b3cu:
    case 0x818b4bu:
    case 0x818b5au:
        return pc + 7u;
    case 0x818bc1u:
        return 0x818bc7u;
    case 0x818bcbu:
        return 0x818bd6u;
    default:
        return 0u;
    }
}

bool Lufia2BattleEffectFrameHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2DecompEffectFrameHookEnd(pc, hook) != 0u;
}

static bool EffectFrameClockSupported(const CpuState *cpu, uint32_t entry,
    uint32_t end, unsigned count, unsigned budget) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return false;
#endif
    if (cpu != &g_cpu || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !cpu->ram || !g_snes || g_snes->ram != cpu->ram ||
        g_snes->vPos >= 262u || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleEffectFrameHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, end, Lufia2BattleEffectFrameHook) < count)
        return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || charged != cpu->master_cycles)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    return (budget < fence && Lufia2BridgeTimedStepWindowSupported(cpu, entry,
                0x1fffu, false, fence - budget - 1u, budget)) ||
        Lufia2BridgeOpcodeWindowSupported(cpu, entry, budget, 0x1fffu, false, false);
}

void Lufia2BattleEffectFrameHook(CpuState *cpu, uint32_t entry) {
    if (!cpu->ram)
        return;
    FixedSpanOpcode timing[4];
    unsigned count, bytes, data_and_refresh;
    switch (entry) {
    case 0x818a76u:
    case 0x818ab9u:
        timing[0] = (FixedSpanOpcode){(uint16_t)entry, 2u, 2u, 0u};
        timing[1] = (FixedSpanOpcode){(uint16_t)(entry + 2u), 3u, 4u, 1u};
        timing[2] = (FixedSpanOpcode){(uint16_t)(entry + 5u), 3u, 3u, 0u};
        count = 3u;
        bytes = 8u;
        data_and_refresh = 48u;
        break;
    case 0x818b2du:
    case 0x818b3cu:
    case 0x818b4bu:
    case 0x818b5au: {
        static const uint16_t requests[] = {0x15b0u, 0x15aeu, 0x15adu, 0x15afu};
        const unsigned layer = (entry - 0x818b2du) / 15u;
        const bool empty = cpu->ram[requests[layer]] == 0u;
        timing[0] = (FixedSpanOpcode){(uint16_t)entry, 2u, 2u, 0u};
        timing[1] = (FixedSpanOpcode){(uint16_t)(entry + 2u), 3u, 6u, 2u};
        timing[2] = (FixedSpanOpcode){(uint16_t)(entry + 5u), 2u,
            (uint8_t)(empty ? 3u : 2u), 0u};
        count = 3u;
        bytes = 7u;
        data_and_refresh = 68u;
        break;
    }
    case 0x818bc1u:
        timing[0] = (FixedSpanOpcode){0x8bc1u, 2u, 2u, 0u};
        timing[1] = (FixedSpanOpcode){0x8bc3u, 4u, 5u, 1u};
        count = 2u;
        bytes = 6u;
        data_and_refresh = 48u;
        break;
    case 0x818bcbu: {
        const bool finished = cpu->ram[EFFECT_FRAME_ACTIVE_ADDRESS] == 0u;
        timing[0] = (FixedSpanOpcode){0x8bcbu, 3u, 6u, 2u};
        timing[1] = (FixedSpanOpcode){0x8bceu, 3u, 4u, 1u};
        timing[2] = (FixedSpanOpcode){0x8bd1u, 2u,
            (uint8_t)(finished ? 3u : 2u), 0u};
        timing[3] = (FixedSpanOpcode){0x8bd3u, 3u, 3u, 0u};
        count = finished ? 3u : 4u;
        bytes = 11u;
        data_and_refresh = 76u;
        break;
    }
    default:
        return;
    }
    const uint32_t end = Lufia2DecompEffectFrameHookEnd(entry, Lufia2BattleEffectFrameHook);
    const unsigned budget = bytes * cpu_region_speed(entry) + data_and_refresh;
    if (!EffectFrameClockSupported(cpu, entry, end, count, budget))
        return;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
    clock.timing = timing;
    clock.count = count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleEffectFrameStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_BACKGROUND_STEPS)
#include "lufia2/battle_effect_background_steps.h"

uint32_t Lufia2BattleEffectBackgroundEnd(uint32_t pc) {
    switch (pc) {
    case 0x818b69u: return 0x818b6eu;
    case 0x818b6eu: return 0x818b7au;
    case 0x818b95u: return 0x818b9au;
    default: return 0u;
    }
}

bool Lufia2BattleEffectBackgroundHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2BattleEffectBackgroundEnd(pc) && hook == Lufia2BattleEffectBackgroundHook;
}

void Lufia2BattleEffectBackgroundHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = Lufia2BattleEffectBackgroundEnd(entry);
    const bool destination = entry == 0x818b6eu;
    const unsigned count = destination ? LUFIA2_EFFECT_BACKGROUND_DESTINATION_OPCODES
        : LUFIA2_EFFECT_BACKGROUND_HEADER_OPCODES;
    const unsigned reserve = destination ? 256u : 128u;
    if (!end || cpu != &g_cpu || cpu->PB != 0x81u ||
        (destination && cpu->S < 0x1f02u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ffcu, true, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleEffectBackgroundHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, end, Lufia2BattleEffectBackgroundHook) < count)
        return;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return;
    const bool paired = entry == 0x818b69u &&
        cpu->master_cycles <= UINT64_MAX - 192u &&
        Lufia2BridgeOpcodeWindowSupported(cpu, entry, 192u, 0x1ffcu, true, false) &&
        Lufia2DecompFrameRangeAllows(entry, 0x818b9au, Lufia2BattleEffectBackgroundHookOwned) &&
        Lufia2DecompFrameOwnedSpanBudget(entry, 0x818b9au,
            Lufia2BattleEffectBackgroundHook) >= 2u * LUFIA2_EFFECT_BACKGROUND_HEADER_OPCODES;
    const uint64_t start = cpu->master_cycles;
    FixedSpanOpcode timing[LUFIA2_EFFECT_BACKGROUND_DESTINATION_OPCODES];
    if (destination) {
        timing[0] = (FixedSpanOpcode){0x8b6eu, 2u, 3u, 0u};
        timing[1] = (FixedSpanOpcode){0x8b70u, 3u, 3u, 0u};
        timing[2] = (FixedSpanOpcode){0x8b73u, 1u, 2u, 0u};
        timing[3] = (FixedSpanOpcode){0x8b74u, 1u, 2u, 0u};
        timing[4] = (FixedSpanOpcode){0x8b75u, 4u, 6u, 2u};
        timing[5] = (FixedSpanOpcode){0x8b79u, 1u, 4u, 2u};
    } else {
        timing[0] = (FixedSpanOpcode){(uint16_t)entry, 3u,
            (uint8_t)(4u + !cpu->m_flag), (uint8_t)(1u + !cpu->m_flag)};
        timing[1] = (FixedSpanOpcode){(uint16_t)(entry + 3u), 2u, 2u, 0u};
    }
    Lufia2DecompRomOpcodeSpan fetch[2];
    const bool first_fetch = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, end - entry, &fetch[0]);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u,
        .timing = timing, .count = count, .opcode_span = first_fetch ? &fetch[0] : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result = destination
        ? Lufia2BattleEffectPrepareBackgroundDestination(&memory, &state)
        : Lufia2BattleEffectBackgroundStep(&memory, &state, entry);
    if (!destination)
        timing[1].cycles = result.pc == end ? 2u : 3u;
    if (paired && result.pc == 0x818b95u) {
        BeginFixedSpanOpcode(&clock);
        const bool second_fetch = Lufia2DecompPrepareRomOpcodeSpan(cpu, 0x818b95u, 5u, &fetch[1]);
        clock.opcode_span = second_fetch ? &fetch[1] : NULL;
        timing[2] = (FixedSpanOpcode){0x8b95u, 3u,
            (uint8_t)(4u + !cpu->m_flag), (uint8_t)(1u + !cpu->m_flag)};
        timing[3] = (FixedSpanOpcode){0x8b98u, 2u, 2u, 0u};
        clock.count = 2u * LUFIA2_EFFECT_BACKGROUND_HEADER_OPCODES;
        result = Lufia2BattleEffectBackgroundStep(&memory, &state, 0x818b95u);
        timing[3].cycles = result.pc == 0x818b9au ? 2u : 3u;
    }
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= (paired ? 192u : reserve));
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_CLEANUP_STEPS)

bool Lufia2DecompEffectClearHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x818bfbu && hook == Lufia2BattleEffectClearHook;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_CLEAR_SPANS)
/* Only this original STZ/DEX/BNE slice owns a quiet clock certificate.
 * Ordinary FixedSpanClock consumers retain their original handler and layout. */
typedef struct EffectClearClock {
    FixedSpanClock span;
    Lufia2DecompClockSpan clocks;
    unsigned code_speed;
} EffectClearClock;

/* DEX/BNE have no data/progress access. Keep all original instruction
 * fetches and relative APU flush boundaries, but publish the two eventless
 * host clock updates once when the first cannot expose an APU boundary. */
static bool JoinEffectClearBranch(EffectClearClock *effect) {
    FixedSpanClock *clock = &effect->span;
    if (!clock->opcode_span || clock->progress || clock->data_master ||
        clock->index + 1u >= clock->count)
        return false;
    const FixedSpanOpcode *dex = clock->timing + clock->index;
    const FixedSpanOpcode *branch = dex + 1;
    if (dex->pc != 0x8bfeu || branch->pc != 0x8bffu || dex->fetched != 1u || dex->cycles != 2u ||
        dex->data_bytes || branch->fetched != 2u || branch->data_bytes ||
        (branch->cycles != 2u && branch->cycles != 3u))
        return false;
    const uint64_t first = clock->fetch_master + 6u;
    const uint64_t second = 2u * effect->code_speed + (branch->cycles - 2u) * 6u;
    if (!Lufia2DecompClockSpanCanJoin(clock->cpu, &effect->clocks, first, first + second))
        return false;
    ++clock->index;
    clock->fetch_master = 0u;
    FetchFixedSpanOpcode(clock);
    assert(!clock->remaining && !clock->progress && !clock->data_master);
    const uint64_t actual = first + clock->fetch_master + (branch->cycles - 2u) * 6u;
    assert(actual == first + second);
    Lufia2DecompAccountClockSpan(clock->cpu, &effect->clocks, dex->cycles + branch->cycles, actual,
                                 false);
    ++clock->index;
    clock->fetch_master = 0u;
    return true;
}

static void FinishEffectClearOpcode(EffectClearClock *effect) {
    FixedSpanClock *clock = &effect->span;
    const FixedSpanOpcode *timing = clock->timing + clock->index;
    const unsigned internal = timing->cycles - timing->fetched - timing->data_bytes;
    if (clock->progress && clock->index < 32u)
        clock->progress_mask |= 1u << clock->index;
    Lufia2DecompAccountClockSpan(clock->cpu, &effect->clocks, timing->cycles,
                                 clock->fetch_master + clock->data_master + internal * 6u,
                                 clock->progress);
    ++clock->index;
    clock->data_master = clock->fetch_master = 0u;
    clock->progress = false;
}
static void BeginEffectClearOpcode(EffectClearClock *effect) {
    FixedSpanClock *clock = &effect->span;
    while (!clock->remaining && clock->index < clock->count) {
        FetchFixedSpanOpcode(clock);
        if (!clock->remaining && !JoinEffectClearBranch(effect))
            FinishEffectClearOpcode(effect);
    }
}
/* Unexpected semantic accesses discard the optional certificate before using
 * the generic bus/clock adapter. No already published clock is deferred. */
static uint8_t EffectClearRead(void *context, uint32_t address) {
    EffectClearClock *effect = context;
    effect->clocks.remaining = 0;
    return FixedSpanRead(&effect->span, address);
}
static void EffectClearWrite(void *context, uint32_t address, uint8_t value) {
    EffectClearClock *effect = context;
    FixedSpanClock *clock = &effect->span;
    if (address != 0x972180u || value) {
        effect->clocks.remaining = 0;
        FixedSpanWrite(clock, address, value);
        return;
    }
    BeginEffectClearOpcode(effect);
    assert(clock->remaining);
    bool progress = false;
    Lufia2DecompFrameReturnWriteByte(clock->cpu, 0x972180u, 0u, &progress);
    clock->data_master += cpu_region_speed(0x972180u);
    clock->progress |= progress;
    if (!--clock->remaining)
        FinishEffectClearOpcode(effect);
}
#include "lufia2/battle_effect_slot_steps.h"

static unsigned EffectClearSpanSize(CpuState *cpu, uint32_t entry) {
    if (cpu != &g_cpu || entry != 0x818bfbu || cpu->PB != 0x81u || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->DB != 0x97u || cpu->D || cpu->_flag_D || cpu->emulation || !cpu->X ||
        cpu->X > 0x800u ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() || !g_snes || g_snes->vPos >= 262u ||
        g_snes->ramAdr != 0x3800u - cpu->X ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false, 1363u, 1u) ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 6u, Lufia2DecompEffectClearHookOwned))
        return 0u;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return 0u;
    const unsigned opcodes =
        Lufia2DecompFrameSpanBudget(entry, entry + 6u, Lufia2BattleEffectClearHook);
    unsigned limit = opcodes / 3u;
    if (opcodes < 3u)
        return 0u;
    if (limit > LUFIA2_BATTLE_EFFECT_CLEAR_SPAN_MAX_BYTES)
        limit = LUFIA2_BATTLE_EFFECT_CLEAR_SPAN_MAX_BYTES;
    if (limit > cpu->X)
        limit = cpu->X;
    const unsigned fence =
        !g_snes->hdmaBeamOff && g_snes->vPos < 225u && g_snes->hPos < 1024u ? 1024u : 1364u;
    uint64_t room = fence - g_snes->hPos - 1u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline) {
        if (deadline <= cpu->master_cycles)
            return 0u;
        if (room > deadline - cpu->master_cycles)
            room = deadline - cpu->master_cycles;
    }
    if (room > UINT64_MAX - cpu->master_cycles)
        room = UINT64_MAX - cpu->master_cycles;
    const unsigned iteration = 6u * cpu_region_speed(entry) + 20u;
    unsigned bytes = room > 40u ? (unsigned)((room - 40u) / iteration) : 0u;
    if (bytes > limit)
        bytes = limit;
    if (limit == cpu->X && bytes < limit && limit * iteration + 34u <= room)
        bytes = limit;
#if defined(LUFIA2_HAVE_NATIVE_EFFECT_CLEAR_WINDOW)
    uint64_t window_room = 1363u;
    if (deadline && window_room > deadline - cpu->master_cycles)
        window_room = deadline - cpu->master_cycles;
    if (window_room > UINT64_MAX - cpu->master_cycles)
        window_room = UINT64_MAX - cpu->master_cycles;
    unsigned window_bytes = window_room > 40u ? (unsigned)((window_room - 40u) / iteration) : 0u;
    if (window_bytes > limit)
        window_bytes = limit;
    if (window_bytes > bytes && Lufia2BridgeOpcodeWindowSupported(cpu, entry,
            window_bytes * iteration + 40u, 0x1fffu, false, false))
        return window_bytes;
#endif
    return bytes;
}

void Lufia2BattleEffectClearHook(CpuState *cpu, uint32_t entry) {
    const unsigned bytes = EffectClearSpanSize(cpu, entry);
    if (!bytes)
        return;
    unsigned retired = 0u;
    uint32_t next = entry;
    for (unsigned cleared = 0u; cleared < bytes;) {
        const unsigned chunk = bytes - cleared < 4u ? bytes - cleared : 4u;
        FixedSpanOpcode timing[12];
        for (unsigned index = 0u; index < chunk; ++index) {
            timing[3u * index] = (FixedSpanOpcode){0x8bfbu, 3u, 4u, 1u};
            timing[3u * index + 1u] = (FixedSpanOpcode){0x8bfeu, 1u, 2u, 0u};
            timing[3u * index + 2u] =
                (FixedSpanOpcode){0x8bffu, 2u, (uint8_t)(cpu->X == index + 1u ? 2u : 3u), 0u};
        }
        Lufia2DecompRomOpcodeSpan fetch;
        const bool owned_fetch = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 6u, &fetch);
        EffectClearClock effect = {0};
        effect.code_speed = cpu_region_speed(entry);
        FixedSpanClock *clock = &effect.span;
        clock->opcode_span = owned_fetch ? &fetch : NULL;
        const unsigned budget =
            chunk * (6u * effect.code_speed + cpu_region_speed(0x972180u) + 12u) -
            (cpu->X == chunk ? 6u : 0u);
        if (owned_fetch)
            Lufia2DecompPrepareClockSpan(cpu, budget, &effect.clocks);
        clock->cpu = cpu;
        clock->bank = 0x810000u;
        clock->timing = timing;
        clock->count = 3u * chunk;
        const Lufia2Memory memory = {EffectClearRead, EffectClearWrite, &effect, NULL, NULL};
        Lufia2CpuState state;
        Lufia2BridgeLoadCpuState(cpu, &state);
        const Lufia2ExecutionResult result =
            Lufia2BattleEffectClearByteSpan(&memory, &state, chunk);
        BeginEffectClearOpcode(&effect);
        assert(clock->index == clock->count && !clock->remaining);
        assert(result.pc == 0x818bfbu || result.pc == 0x818c01u);
        Lufia2BridgeStoreCpuState(cpu, &state);
        retired += clock->count;
        cleared += chunk;
        next = result.pc;
    }
    /* Every original port write advances the bridge epoch. */
    Lufia2DecompFrameReturnCompleteSpan(retired, retired - 2u);
    interp_bridge_pre_opcode_redirect(next);
}
#else
#include "lufia2/battle_effect_slot_steps.h"

enum { EFFECT_CLEAR_STEP_BUDGET = 352u };

static bool EffectClearClockSupported(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x818bfbu || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->DB != 0x97u || cpu->D || cpu->_flag_D || cpu->emulation ||
        !cpu->X || cpu->X > 0x800u ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() || !g_snes ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 6u, Lufia2DecompEffectClearHookOwned) ||
        g_snes->ramAdr != 0x3800u - cpu->X ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - EFFECT_CLEAR_STEP_BUDGET)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, false,
            fence - EFFECT_CLEAR_STEP_BUDGET - 1u, EFFECT_CLEAR_STEP_BUDGET))
        return false;
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    return phase < 1364u && (!clock || clock == cpu->master_cycles);
}

void Lufia2BattleEffectClearHook(CpuState *cpu, uint32_t entry) {
    if (!EffectClearClockSupported(cpu, entry))
        return;
    const unsigned bytes = cpu->X < 4u ? cpu->X : 4u;
    FixedSpanOpcode timing[12];
    unsigned count = 0u;
    for (unsigned byte = 0u; byte < bytes; ++byte) {
        timing[count++] = (FixedSpanOpcode){0x8bfbu, 3u, 4u, 1u};
        timing[count++] = (FixedSpanOpcode){0x8bfeu, 1u, 2u, 0u};
        timing[count++] = (FixedSpanOpcode){0x8bffu, 2u,
            (uint8_t)(cpu->X == byte + 1u ? 2u : 3u), 0u};
    }
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
    clock.timing = timing;
    clock.count = count;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleEffectClearBytesStep(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == count && !clock.remaining);
    assert(result.pc == 0x818bfbu || result.pc == 0x818c01u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif
#endif
