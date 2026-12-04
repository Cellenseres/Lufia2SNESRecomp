#include "game_result.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_MINIGAME_RESULTS)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "game_result_timing.h"
#include "lufia2/board_game.h"
#include "lufia2/poker.h"
#include "menu_span_timing.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"
#include "wram_words.h"

extern Snes *g_snes;

typedef Lufia2ExecutionResult (*GameResultFunction)(const Lufia2Memory *,
    Lufia2CpuState *, Lufia2PushedChildCall, void *);

enum { GAME_RESULT_CLOCK_CAPACITY = 2048u };

typedef struct GameResultClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[GAME_RESULT_CLOCK_CAPACITY];
    ActorPushedCall call;
    uint32_t next;
    bool returning;
} GameResultClock;

typedef struct GameResultProjection {
    uint16_t index;
    uint16_t remaining;
    uint16_t line_bonus;
    uint16_t multiplier;
    uint16_t payout_step;
} GameResultProjection;

static void GameResultOpcode(GameResultClock *clock, unsigned pc,
                               unsigned fetched, unsigned cycles, unsigned data) {
    assert(clock->span.count < GAME_RESULT_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){(uint16_t)pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

static bool AppendGameResultPhase(GameResultClock *clock, uint16_t pc,
                                    GameResultProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const MinigameTimingPhase *phase = Lufia2FindGameResultPhase(pc);
        if (!phase || clock->span.count + phase->count + 1u >= GAME_RESULT_CLOCK_CAPACITY)
            return false;
        if (pc == 0xbaa1u) {
            for (unsigned seat = 0u; seat < 4u; ++seat)
                if (Lufia2ReadWramWord(cpu, 0x7141u + seat * 2u) > 3u)
                    return false;
        }
        if (pc == 0xd45fu) {
            const unsigned completed = Lufia2ReadWramWord(cpu, 0x71cau);
            if (!completed || completed > 12u)
                return false;
        }
        for (unsigned i = 0u; i < phase->count; ++i) {
            const FixedSpanOpcode *op = phase->opcodes + i;
            switch (op->pc) {
            case 0xba5bu: projection.remaining = 4u; break;
            case 0xba5eu:
            case 0xd461u: projection.index = 0u; break;
            case 0xbaadu: projection.index = 2u; break;
            case 0xbab0u: projection.remaining = 3u; break;
            case 0xba69u:
            case 0xba6au:
            case 0xbac0u:
            case 0xbac1u:
            case 0xd482u:
            case 0xd483u: ++projection.index; break;
            case 0xba6bu:
            case 0xbac2u:
            case 0xd484u:
            case 0xd4a6u:
            case 0xd4b4u:
            case 0xd4b8u: --projection.remaining; break;
            case 0xd45fu: projection.line_bonus = 0u; break;
            case 0xd464u: projection.remaining = 12u; break;
            case 0xd472u:
            case 0xd474u:
            case 0xd47eu:
            case 0xd480u:
            case 0xd494u: ++projection.line_bonus; break;
            case 0xd48cu: projection.multiplier = projection.line_bonus; break;
            case 0xd497u: projection.multiplier = (uint16_t)(projection.line_bonus * 5u); break;
            case 0xd4a0u: projection.remaining = Lufia2ReadWramWord(cpu, 0x71cau); break;
            case 0xd4afu: projection.remaining = projection.multiplier; break;
            case 0xd4f1u: projection.payout_step = 10000u; break;
            default: break;
            }
            unsigned cycles = op->cycles;
            unsigned base = 0u;
            switch (op->pc) {
            case 0xba61u: base = 0x7107u; break;
            case 0xbab5u: base = 0x7141u; break;
            case 0xd467u:
            case 0xd476u: base = 0x71b2u; break;
            default: break;
            }
            if (base && (base >> 8) != ((base + projection.index) >> 8))
                ++cycles;
            GameResultOpcode(clock, op->pc, op->fetched, cycles, op->data_bytes);
        }
        if (phase->return_pc) {
            clock->returning = true;
            clock->next = 0x840000u | phase->return_pc;
        }
        if (!phase->branch)
            return true;
        bool taken;
        uint16_t target;
        switch (phase->branch) {
        case 0xba59u:
            taken = Lufia2ReadWramWord(cpu, 0x713fu) != 3u;
            target = taken ? 0xba74u : 0xba5bu;
            break;
        case 0xba64u:
            taken = !Lufia2ReadWramWord(cpu, 0x7107u + projection.index);
            target = taken ? 0xba69u : 0xba66u;
            break;
        case 0xba6cu:
            taken = projection.remaining != 0u;
            target = taken ? 0xba61u : 0xba6eu;
            break;
        case 0xba7cu:
            taken = !Lufia2ReadWramWord(cpu, 0x70e7u);
            target = taken ? 0xbaeeu : 0xba7eu;
            break;
        case 0xba81u:
            taken = Lufia2ReadWramWord(cpu, 0x70e7u) != Lufia2ReadWramWord(cpu, 0x70e9u);
            target = taken ? 0xba90u : 0xba83u;
            break;
        case 0xba89u:
            taken = Lufia2ReadWramWord(cpu, 0x70efu) != Lufia2ReadWramWord(cpu, 0x70f1u);
            target = taken ? 0xba90u : 0xba8bu;
            break;
        case 0xba9fu:
            taken = (uint16_t)(Lufia2ReadWramWord(cpu, 0x24u) + 1u) != 4u;
            target = taken ? 0xba92u : 0xbaa1u;
            break;
        case 0xbac4u:
            taken = projection.remaining != 0u;
            target = taken ? 0xbab5u : 0xbac6u;
            break;
        case 0xbadeu:
            taken = (uint16_t)(Lufia2ReadWramWord(cpu, 0u) - 1u) != 0u;
            target = taken ? 0xbad1u : 0xbae0u;
            break;
        case 0xd46du:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0x71b2u + projection.index) - 101u) & 0x8000u) != 0u;
            target = taken ? 0xd482u : 0xd46fu;
            break;
        case 0xd47cu:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0x71b2u + projection.index) - 108u) & 0x8000u) != 0u;
            target = taken ? 0xd482u : 0xd47eu;
            break;
        case 0xd485u:
            taken = projection.remaining != 0u;
            target = taken ? 0xd467u : 0xd487u;
            break;
        case 0xd48au:
            taken = Lufia2ReadWramWord(cpu, 0x69e2u) != 0u;
            target = taken ? 0xd490u : 0xd48cu;
            break;
        case 0xd492u:
            taken = projection.line_bonus != 0u;
            target = taken ? 0xd497u : 0xd494u;
            break;
        case 0xd4a7u:
            taken = projection.remaining == 0u;
            target = taken ? 0xd4adu : 0xd4a9u;
            break;
        case 0xd4b2u:
            taken = !projection.multiplier;
            target = taken ? 0xd4bbu : 0xd4b4u;
            break;
        case 0xd4b9u:
            taken = projection.remaining != 0u;
            target = taken ? 0xd4b5u : 0xd4bbu;
            break;
        case 0xd4edu:
            taken = !(cpu->A & 0xffu);
            target = taken ? 0xd4e5u : 0xd4efu;
            break;
        case 0xd4feu:
            taken = !((uint16_t)(Lufia2ReadWramWord(cpu, 0u) - projection.payout_step) & 0x8000u);
            target = taken ? 0xd50du : 0xd500u;
            break;
        case 0xd506u:
            taken = projection.payout_step == 1u;
            target = taken ? 0xd536u : 0xd508u;
            break;
        default:
            return false;
        }
        GameResultOpcode(clock, phase->branch, 2u, taken ? 3u : 2u, 0u);
        pc = target;
    }
}

static bool GameResultWindowSupported(const GameResultClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    return Lufia2MenuSpanRegistersSupported(cpu) && cpu->DB == 0x7eu &&
        Lufia2MenuSpanWindowSupported(&clock->span, clock->returning ? clock->next : 0u);
}

static bool PrepareGameResultClock(GameResultClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->returning = false;
    clock->next = pc;
    if (!g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x140000u ||
        (pc >> 16) != 0x84u || (!Lufia2MenuSpanRegistersSupported(cpu) || cpu->DB != 0x7eu))
        return false;
    const MinigameTimingPhase *phase = Lufia2FindGameResultPhase((uint16_t)pc);
    if (!phase || (pc != 0x84d456u && cpu->m_flag != phase->byte_mode))
        return false;
    const GameResultProjection projection = {cpu->X, cpu->Y,
        Lufia2ReadWramWord(cpu, 0u), Lufia2ReadWramWord(cpu, 0x69e2u),
        Lufia2ReadWramWord(cpu, 0x69e4u)};
    return AppendGameResultPhase(clock, (uint16_t)pc, projection) &&
        GameResultWindowSupported(clock);
}

static uint8_t GameResultChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    GameResultClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareGameResultClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s,
        clock->call.frame.hrv) + 1);
    return 0u;
}

RecompReturn Lufia2TimedGameResult(CpuState *cpu, uint32_t entry) {
    const GameResultFunction run = entry == 0x84ba53u ? Lufia2PokerResolveShowdown :
        entry == 0x84d456u ? Lufia2BoardGamePayCompletedLines : NULL;
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    GameResultClock clock = {0};
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!run || cpu->host_return_valid != 2u || !PrepareGameResultClock(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, GameResultChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.returning && clock.next == result.pc &&
        clock.span.index == clock.span.count && !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
