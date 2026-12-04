#include "event_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "bridge_call_frame.h"
#include "common_rtl.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/field.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

typedef struct EventScriptCursor {
    uint16_t position;
    uint8_t bank;
    uint8_t running_bank;
} EventScriptCursor;

typedef struct EventPhaseClock EventPhaseClock;
typedef bool (*PrepareEventPhase)(EventPhaseClock *, uint32_t);

struct EventPhaseClock {
    FixedSpanClock span;
    FixedSpanOpcode *timing;
    unsigned capacity;
    ActorPushedCall call;
    PrepareEventPhase prepare;
    bool complete;
};

static void ResetEventPhase(EventPhaseClock *clock) {
    clock->span = (FixedSpanClock){.cpu = clock->call.cpu, .bank = 0x800000u, .timing = clock->timing};
    clock->complete = false;
}

static void AppendEventPhaseOpcode(EventPhaseClock *clock, uint16_t pc,
    uint8_t fetched, uint8_t cycles, uint8_t data_bytes) {
    assert(clock->span.count < clock->capacity);
    clock->timing[clock->span.count++] = (FixedSpanOpcode){pc, fetched, cycles, data_bytes};
}

static bool EventScriptByte(const CpuState *cpu, const EventScriptCursor *cursor,
                             uint8_t *value) {
    if (cursor->position < 0x8000u)
        return false;
    if (cursor->bank == 0x7eu || cursor->bank == 0x7fu) {
        *value = cpu->ram[((unsigned)cursor->bank & 1u) * 0x10000u + cursor->position];
        return true;
    }
    if (cursor->bank < 0x80u || cursor->bank >= 0xd0u ||
        !g_snes || !g_snes->cart || !g_snes->cart->rom)
        return false;
    const uint32_t offset = ((uint32_t)cursor->bank & 0x7fu) * 0x8000u +
        (cursor->position & 0x7fffu);
    if (offset >= g_snes->cart->romSize)
        return false;
    *value = g_snes->cart->rom[offset];
    return true;
}

static bool EventRefreshPhase(uint32_t pc) {
    return pc == 0x80d5bcu || pc == 0x80d5ebu || pc == 0x80d5cfu ||
        pc == 0x80d5d3u || pc == 0x80d5deu || pc == 0x80db9du ||
        pc == 0x80dba1u || pc == 0x80dbacu || pc == 0x80dbbau || pc == 0x80dbbeu;
}

static bool EventRefreshDataBankSupported(const CpuState *cpu) {
    const unsigned bank = cpu->DB;
    if (bank < 0x40u || bank == 0x7eu || bank == 0x7fu ||
        (bank >= 0x80u && bank < 0xc0u))
        return true;
    if (bank < 0xc0u || bank >= 0xd0u)
        return false;
    return ((bank & 0x7fu) * 0x8000u + 0x1fffu) < g_snes->cart->romSize;
}

static bool EventTailRegistersSupported(const CpuState *cpu, uint32_t pc) {
    const bool refresh = EventRefreshPhase(pc);
    const bool byte_index = pc == 0x80d5cfu || pc == 0x80d5d3u ||
        pc == 0x80d5deu || pc == 0x80dbbeu;
    const bool continuation = refresh && pc != 0x80d5bcu && pc != 0x80d5ebu && pc != 0x80db9du;
    if (!cpu->ram || !g_snes || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || !g_snes->cart->rom ||
        cpu->PB != 0x80u || cpu->emulation || cpu->m_flag > 1u ||
        cpu->x_flag != byte_index || cpu->D || cpu->_flag_D ||
        cpu->S < (continuation ? 0x1f10u : 0x1f20u) || cpu->S > 0x1ffcu)
        return false;
    if (refresh && pc != 0x80db9du && pc != 0x80dba1u)
        return EventRefreshDataBankSupported(cpu);
    const EventScriptCursor cursor = {cpu->Y, cpu->DB, cpu->ram[0x1d199u]};
    uint8_t value;
    return EventScriptByte(cpu, &cursor, &value);
}

static bool EventPhaseFits(const EventPhaseClock *clock) {
    CpuState *cpu = clock->call.cpu;
    if (cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    unsigned budget = 0u;
    for (unsigned i = 0u; i < clock->span.count; ++i) {
        const FixedSpanOpcode *op = clock->timing + i;
        budget += op->fetched * cpu_region_speed(clock->span.bank | op->pc) +
            op->data_bytes * 8u + (op->cycles - op->fetched - op->data_bytes) * 6u;
    }
    budget = (unsigned)Lufia2RuntimeBudgetWithRefresh(budget);
    if (!budget || cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x800000u, 0x1ffcu, true, LUFIA2_SCANLINE_CLOCKS - 1u, budget))
        return false;
    if (g_snes->vPos < 225u) {
        if (!g_snes->hdmaBeamOff ||
            (225u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget)
            return false;
    } else if (g_snes->vPos >= 262u ||
               (262u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget) {
        return false;
    }
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareEventTailClock(EventPhaseClock *clock, uint32_t pc) {
    ResetEventPhase(clock);
    const CpuState *cpu = clock->call.cpu;
    const bool word = pc == 0x80d2a5u || pc == 0x80d2adu;
    if (!EventTailRegistersSupported(cpu, pc) || cpu->m_flag == word)
        return false;
    switch (pc) {
    case 0x80d5ebu:
        AppendEventPhaseOpcode(clock, 0xd5ebu, 2u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xd5edu, 2u, 5u, 2u);
        AppendEventPhaseOpcode(clock, 0xd5efu, 3u, 4u, 0u);
        /* fall through */
    case 0x80d5bcu:
        AppendEventPhaseOpcode(clock, 0xd5bcu, 1u, 4u, 2u);
        AppendEventPhaseOpcode(clock, 0xd5bdu, 2u, 3u, 0u);
        AppendEventPhaseOpcode(clock, 0xd5bfu, 2u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xd5c1u, 1u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xd5c2u, 3u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xd5c5u, 1u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xd5c6u, 2u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xd5c8u, 3u, 6u, 2u);
        AppendEventPhaseOpcode(clock, 0xd5cbu, 4u, 8u, 3u);
        break;
    case 0x80d5cfu:
        AppendEventPhaseOpcode(clock, 0xd5cfu, 4u, 8u, 3u);
        break;
    case 0x80d5d3u:
        AppendEventPhaseOpcode(clock, 0xd5d3u, 1u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xd5d4u, 3u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xd5d7u, 1u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xd5d8u, 2u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xd5dau, 4u, 8u, 3u);
        break;
    case 0x80d5deu:
        AppendEventPhaseOpcode(clock, 0xd5deu, 2u, 3u, 0u);
        AppendEventPhaseOpcode(clock, 0xd5e0u, 1u, 5u, 2u);
        AppendEventPhaseOpcode(clock, 0xd5e1u, 3u, 4u, 0u);
        clock->complete = true;
        break;
    case 0x80db9du:
        AppendEventPhaseOpcode(clock, 0xdb9du, 1u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xdb9eu, 3u, 6u, 2u);
        break;
    case 0x80dba1u:
        AppendEventPhaseOpcode(clock, 0xdba1u, 1u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xdba2u, 3u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xdba5u, 2u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xdba7u, 2u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xdba9u, 3u, 6u, 2u);
        break;
    case 0x80dbacu:
        AppendEventPhaseOpcode(clock, 0xdbacu, 1u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xdbadu, 3u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xdbb0u, 2u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xdbb2u, 2u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xdbb4u, 1u, 4u, 2u);
        AppendEventPhaseOpcode(clock, 0xdbb5u, 1u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xdbb6u, 4u, 8u, 3u);
        break;
    case 0x80dbbau:
        AppendEventPhaseOpcode(clock, 0xdbbau, 4u, 8u, 3u);
        break;
    case 0x80dbbeu:
        AppendEventPhaseOpcode(clock, 0xdbbeu, 2u, 3u, 0u);
        AppendEventPhaseOpcode(clock, 0xdbc0u, 2u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xdbc2u, 3u, 6u, 2u);
        AppendEventPhaseOpcode(clock, 0xdbc5u, 1u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xdbc6u, 1u, 5u, 2u);
        AppendEventPhaseOpcode(clock, 0xdbc7u, 3u, 4u, 0u);
        clock->complete = true;
        break;
    case 0x80d2bbu:
    case 0x80d2e1u:
    case 0x80d2eeu:
    case 0x80d2b5u:
        AppendEventPhaseOpcode(clock, (uint16_t)pc, 3u, 6u, 2u);
        break;
    case 0x80d2beu:
        AppendEventPhaseOpcode(clock, 0xd2beu, 4u, 8u, 3u);
        break;
    case 0x80d2c2u:
    case 0x80d2b8u:
        AppendEventPhaseOpcode(clock, (uint16_t)pc, 3u, 4u, 0u);
        clock->complete = true;
        break;
    case 0x80d2a5u:
        AppendEventPhaseOpcode(clock, 0xd2a5u, 1u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xd2a6u, 4u, 6u, 2u);
        AppendEventPhaseOpcode(clock, 0xd2aau, 3u, 6u, 2u);
        break;
    case 0x80d2adu:
        AppendEventPhaseOpcode(clock, 0xd2adu, 2u, 3u, 0u);
        AppendEventPhaseOpcode(clock, 0xd2afu, 3u, 4u, 0u);
        clock->complete = true;
        break;
    case 0x80d2e4u:
    case 0x80d2f1u: {
        const bool skip = ((cpu->A & 1u) != 0u) == (pc == 0x80d2f1u);
        AppendEventPhaseOpcode(clock, (uint16_t)pc, 2u, 2u, 0u);
        AppendEventPhaseOpcode(clock, (uint16_t)(pc + 2u), 2u, skip ? 3u : 2u, 0u);
        AppendEventPhaseOpcode(clock, (uint16_t)(pc + (skip ? 7u : 4u)), 3u, 4u, 0u);
        AppendEventPhaseOpcode(clock, skip ? 0xd2b2u : 0xd2a2u, 3u, 6u, 2u);
        break;
    }
    default:
        return false;
    }
    return EventPhaseFits(clock);
}

static uint8_t EventPhaseChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    EventPhaseClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (clock->prepare(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing,
        clock->call.frame.entry_s, clock->call.frame.hrv) + 1);
    return 0u;
}

static RecompReturn RunEventPhase(CpuState *cpu, uint32_t entry, Lufia2EventRoutine run,
    FixedSpanOpcode *timing, unsigned capacity, PrepareEventPhase prepare) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    EventPhaseClock clock = {.timing = timing, .capacity = capacity,
        .call = {cpu, frame, RECOMP_RETURN_NORMAL}, .prepare = prepare};
    if (!prepare(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, EventPhaseChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.pc == 0x80cc35u) {
        BeginFixedSpanOpcode(&clock.span);
        assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && clock.complete &&
            clock.span.index == clock.span.count && !clock.span.remaining);
    }
    const uint32_t source = clock.complete
        ? 0x800000u | clock.timing[clock.span.count - 1u].pc : result.pc;
    return interp_tier_dispatch_tail(cpu, result.pc, source, frame.entry_s, frame.hrv);
}

RecompReturn Lufia2TimedEventTail(CpuState *cpu, uint32_t entry, Lufia2EventRoutine run) {
    FixedSpanOpcode timing[16];
    return RunEventPhase(cpu, entry, run, timing, sizeof timing / sizeof *timing, PrepareEventTailClock);
}

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_EVENT_REGION_ENTRIES)
static bool EventRegionData(const CpuState *cpu, unsigned bank,
                              unsigned address, uint8_t *value) {
    bank = (bank + (address >> 16)) & 0xffu;
    address &= 0xffffu;
    if (bank == 0x7eu || bank == 0x7fu) {
        *value = cpu->ram[((bank & 1u) << 16) | address];
        return true;
    }
    if (!(bank < 0x40u || (bank >= 0x80u && bank < 0xc0u)))
        return false;
    if (address < 0x2000u) {
        *value = cpu->ram[address];
        return true;
    }
    if (address < 0x8000u)
        return false;
    const unsigned offset = (bank & 0x7fu) * 0x8000u + (address & 0x7fffu);
    if (offset >= g_snes->cart->romSize)
        return false;
    *value = g_snes->cart->rom[offset];
    return true;
}

static bool PrepareEventRegionClock(EventPhaseClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    ResetEventPhase(clock);
    const bool root = pc == 0x80d5f2u || pc == 0x80e50bu;
    if (!cpu->ram || !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || cpu->PB != 0x80u ||
        cpu->emulation || cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S < (root ? 0x1f20u : 0x1f10u) || cpu->S > 0x1ffcu)
        return false;
    if (root) {
        uint8_t value;
        const EventScriptCursor cursor = {cpu->Y, cpu->DB, cpu->ram[0x1d199u]};
        if (!EventScriptByte(cpu, &cursor, &value))
            return false;
    }
    switch (pc) {
    case 0x80d5f2u:
    case 0x80e50bu:
        AppendEventPhaseOpcode(clock, (uint16_t)pc, 3u, 6u, 2u);
        break;
    case 0x80d5f5u: {
            AppendEventPhaseOpcode(clock, 0xd5f5u, 2u, 3u, 1u);
            AppendEventPhaseOpcode(clock, 0xd5f7u, 1u, 3u, 1u);
            AppendEventPhaseOpcode(clock, 0xd5f8u, 1u, 4u, 2u);
            AppendEventPhaseOpcode(clock, 0xd5f9u, 2u, 2u, 0u);
            AppendEventPhaseOpcode(clock, 0xd5fbu, 1u, 3u, 1u);
            AppendEventPhaseOpcode(clock, 0xd5fcu, 1u, 4u, 1u);
            AppendEventPhaseOpcode(clock, 0xd5fdu, 4u, 5u, 1u);
            AppendEventPhaseOpcode(clock, 0xd601u, 1u, 3u, 0u);
            AppendEventPhaseOpcode(clock, 0xd602u, 4u, 5u, 1u);
            AppendEventPhaseOpcode(clock, 0xd606u, 1u, 2u, 0u);
        uint16_t position = cpu->ram[0x1d1a0u] | (uint16_t)cpu->ram[0x1d1a1u] << 8;
        bool found = false;
        for (unsigned visited = 0u; visited < 32u; ++visited) {
            const unsigned address = 0xb8b5u + position;
            uint8_t value;
            if (!EventRegionData(cpu, 0x91u, address, &value))
                return false;
                AppendEventPhaseOpcode(clock, 0xd607u, 1u, 2u, 0u);
                AppendEventPhaseOpcode(clock, 0xd608u, 3u, 4u, 1u);
                AppendEventPhaseOpcode(clock, 0xd60bu, 2u, 2u, 0u);
            if ((address & ~0xffu) != 0xb800u)
                ++clock->timing[clock->span.count - 2u].cycles;
                AppendEventPhaseOpcode(clock, 0xd60du, 2u, value == 0xffu ? 3u : 2u, 0u);
            if (value == 0xffu) {
                    AppendEventPhaseOpcode(clock, 0xd61au, 2u, 3u, 1u);
                    AppendEventPhaseOpcode(clock, 0xd61cu, 4u, 5u, 1u);
                    AppendEventPhaseOpcode(clock, 0xd620u, 3u, 3u, 0u);
                    AppendEventPhaseOpcode(clock, 0xd623u, 4u, 8u, 3u);
                found = true;
                break;
            }
                AppendEventPhaseOpcode(clock, 0xd60fu, 2u, 2u, 0u);
                AppendEventPhaseOpcode(clock, 0xd611u, 2u, 3u, 1u);
            const bool match = (value & 31u) == (uint8_t)cpu->A;
                AppendEventPhaseOpcode(clock, 0xd613u, 2u, match ? 3u : 2u, 0u);
            if (match) {
                    AppendEventPhaseOpcode(clock, 0xd629u, 3u, 4u, 1u);
                    AppendEventPhaseOpcode(clock, 0xd62cu, 2u, 2u, 0u);
                    AppendEventPhaseOpcode(clock, 0xd62eu, 4u, 5u, 1u);
                    AppendEventPhaseOpcode(clock, 0xd632u, 4u, 8u, 3u);
                if ((address & ~0xffu) != 0xb800u)
                    ++clock->timing[clock->span.count - 4u].cycles;
                found = true;
                break;
            }
                AppendEventPhaseOpcode(clock, 0xd615u, 1u, 2u, 0u);
                AppendEventPhaseOpcode(clock, 0xd616u, 1u, 2u, 0u);
                AppendEventPhaseOpcode(clock, 0xd617u, 1u, 2u, 0u);
                AppendEventPhaseOpcode(clock, 0xd618u, 2u, 3u, 0u);
            position = (uint16_t)(position + 3u);
        }
        if (!found)
            return false;
        break;
    }
    case 0x80d627u:
        AppendEventPhaseOpcode(clock, 0xd627u, 2u, 3u, 0u);
        /* fall through */
    case 0x80d681u:
        AppendEventPhaseOpcode(clock, 0xd681u, 1u, 5u, 2u);
        AppendEventPhaseOpcode(clock, 0xd682u, 1u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xd683u, 3u, 4u, 0u);
        clock->complete = true;
        break;
    case 0x80d636u:
        AppendEventPhaseOpcode(clock, 0xd636u, 4u, 8u, 3u);
        break;
    case 0x80d63au:
        AppendEventPhaseOpcode(clock, 0xd63au, 2u, 4u, 2u);
        AppendEventPhaseOpcode(clock, 0xd63cu, 1u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xd63du, 4u, 8u, 3u);
        break;
    case 0x80d641u:
        AppendEventPhaseOpcode(clock, 0xd641u, 4u, 8u, 3u);
        break;
    case 0x80d645u: {
        uint8_t value;
        const unsigned address = 0x093bu + cpu->X;
        if (!EventRegionData(cpu, cpu->DB, address, &value))
            return false;
            AppendEventPhaseOpcode(clock, 0xd645u, 3u, 4u, 1u);
        if ((address & ~0xffu) != 0x0900u)
            ++clock->timing[clock->span.count - 1u].cycles;
        const bool empty = ((uint8_t)cpu->A & value) == 0u;
            AppendEventPhaseOpcode(clock, 0xd648u, 2u, empty ? 3u : 2u, 0u);
        if (empty) {
                AppendEventPhaseOpcode(clock, 0xd660u, 2u, 4u, 2u);
                AppendEventPhaseOpcode(clock, 0xd662u, 2u, 3u, 0u);
                AppendEventPhaseOpcode(clock, 0xd664u, 4u, 6u, 2u);
                AppendEventPhaseOpcode(clock, 0xd668u, 4u, 6u, 2u);
                AppendEventPhaseOpcode(clock, 0xd66cu, 4u, 6u, 2u);
                AppendEventPhaseOpcode(clock, 0xd670u, 4u, 6u, 2u);
        } else {
                AppendEventPhaseOpcode(clock, 0xd64au, 2u, 4u, 2u);
                AppendEventPhaseOpcode(clock, 0xd64cu, 2u, 3u, 0u);
                AppendEventPhaseOpcode(clock, 0xd64eu, 4u, 6u, 2u);
                AppendEventPhaseOpcode(clock, 0xd652u, 4u, 6u, 2u);
                AppendEventPhaseOpcode(clock, 0xd656u, 4u, 6u, 2u);
                AppendEventPhaseOpcode(clock, 0xd65au, 4u, 6u, 2u);
                AppendEventPhaseOpcode(clock, 0xd65eu, 2u, 3u, 0u);
        }
            AppendEventPhaseOpcode(clock, 0xd674u, 2u, 3u, 0u);
            AppendEventPhaseOpcode(clock, 0xd676u, 4u, 5u, 1u);
            AppendEventPhaseOpcode(clock, 0xd67au, 4u, 5u, 1u);
            AppendEventPhaseOpcode(clock, 0xd67eu, 3u, 6u, 2u);
        break;
    }
    case 0x80e50eu:
        AppendEventPhaseOpcode(clock, 0xe50eu, 1u, 3u, 1u);
        AppendEventPhaseOpcode(clock, 0xe50fu, 1u, 4u, 2u);
        AppendEventPhaseOpcode(clock, 0xe510u, 3u, 6u, 2u);
        break;
    case 0x80e513u:
        AppendEventPhaseOpcode(clock, 0xe513u, 1u, 3u, 0u);
        AppendEventPhaseOpcode(clock, 0xe514u, 2u, 2u, 0u);
        AppendEventPhaseOpcode(clock, 0xe516u, 1u, 3u, 0u);
        AppendEventPhaseOpcode(clock, 0xe517u, 3u, 3u, 0u);
        AppendEventPhaseOpcode(clock, 0xe51au, 4u, 8u, 3u);
        break;
    case 0x80e51eu:
        AppendEventPhaseOpcode(clock, 0xe51eu, 4u, 8u, 3u);
        break;
    case 0x80e522u:
        AppendEventPhaseOpcode(clock, 0xe522u, 3u, 6u, 2u);
        break;
    case 0x80e525u:
        AppendEventPhaseOpcode(clock, 0xe525u, 1u, 5u, 2u);
        AppendEventPhaseOpcode(clock, 0xe526u, 1u, 4u, 1u);
        AppendEventPhaseOpcode(clock, 0xe527u, 3u, 4u, 0u);
        clock->complete = true;
        break;
    default:
        return false;
    }
    return EventPhaseFits(clock);
}

RecompReturn Lufia2TimedEventRegion(CpuState *cpu, uint32_t entry, Lufia2EventRoutine run) {
    FixedSpanOpcode timing[512];
    return RunEventPhase(cpu, entry, run, timing, sizeof timing / sizeof *timing, PrepareEventRegionClock);
}
#endif
#endif
