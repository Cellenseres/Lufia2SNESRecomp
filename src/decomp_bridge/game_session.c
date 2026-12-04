#include "game_session.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_GAME_SESSIONS)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "game_session_timing.h"
#include "lufia2/board_game.h"
#include "lufia2/card_game.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"
#include "wram_words.h"

extern Snes *g_snes;

enum { GAME_SESSION_CLOCK_CAPACITY = 2048u };

typedef struct GameSessionClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[GAME_SESSION_CLOCK_CAPACITY];
    ActorPushedCall call;
    uint32_t next;
    bool returning;
} GameSessionClock;

static bool GameSessionRegistersSupported(const CpuState *cpu) {
    return cpu->ram && cpu->PB == 0x84u && !cpu->emulation && cpu->m_flag <= 1u && !cpu->x_flag &&
           !cpu->D && !cpu->_flag_D && (cpu->DB == 0x7eu || cpu->DB == 0u || cpu->DB == 0x80u) &&
           cpu->S >= 0x1f20u && cpu->S <= 0x1ffcu;
}

static void GameSessionOpcode(GameSessionClock *clock, unsigned pc, unsigned fetched,
                              unsigned cycles, unsigned data) {
    assert(clock->span.count < GAME_SESSION_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){(uint16_t)pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

typedef struct GameSessionProjection {
    uint16_t hand;
    uint16_t scratch2;
    uint16_t scratch4;
    uint16_t scratchb;
    uint16_t scratch13;
    uint16_t deck;
    uint16_t candidate;
    uint16_t index;
    uint16_t position;
    uint16_t ranks[4];
} GameSessionProjection;

static bool GameSessionBranch(GameSessionClock *clock, uint16_t branch,
                              const GameSessionProjection *p, bool *taken, uint16_t *target) {
    const CpuState *cpu = clock->call.cpu;
    const uint16_t score = Lufia2ReadWramWord(cpu, 0u);
    const uint16_t deck_card = Lufia2ReadWramWord(cpu, 0x7036u + p->deck) & 0xffu;
    switch (branch) {
    case 0xa763u:
        *taken = score != 21u;
        *target = *taken ? 0xa768u : 0xa765u;
        break;
    case 0xa784u:
        *taken = cpu->A != 1u;
        *target = *taken ? 0xa7b8u : 0xa786u;
        break;
    case 0xa79bu:
        *taken = Lufia2ReadWramWord(cpu, 0x70c6u) == 5u;
        *target = *taken ? 0xa7c6u : 0xa79du;
        break;
    case 0xa7a7u:
        *taken = ((uint16_t)(21u - score) & 0x8000u) != 0u;
        *target = *taken ? 0xa7c6u : 0xa7a9u;
        break;
    case 0xa7bbu:
        *taken = cpu->A != 2u;
        *target = *taken ? 0xa77eu : 0xa7bdu;
        break;
    case 0xa7d4u:
        *taken = !((uint16_t)(score - 21u) & 0x8000u);
        *target = *taken ? 0xa810u : 0xa7d6u;
        break;
    case 0xa7e1u:
        *taken = ((uint16_t)(deck_card - 10u) & 0x8000u) != 0u;
        *target = *taken ? 0xa7e6u : 0xa7e3u;
        break;
    case 0xa7f0u:
        *taken = ((uint16_t)(21u - p->candidate) & 0x8000u) != 0u;
        *target = *taken ? 0xa7f4u : 0xa7f2u;
        break;
    case 0xa7feu:
        *taken = ((uint16_t)(cpu->A - 70u) & 0x8000u) != 0u;
        *target = *taken ? 0xa810u : 0xa800u;
        break;
    case 0xa80eu:
        *taken = Lufia2ReadWramWord(cpu, 0x70c6u + (uint16_t)(p->hand * 2u)) != 5u;
        *target = *taken ? 0xa7c8u : 0xa810u;
        break;
    case 0xa817u:
        *taken = !((uint16_t)(2u - p->hand) & 0x8000u);
        *target = *taken ? 0xa7c8u : 0xa819u;
        break;
    case 0xa825u:
        *taken = ((uint16_t)(score - 17u) & 0x8000u) != 0u;
        *target = *taken ? 0xa83du : 0xa827u;
        break;
    case 0xa831u:
        *taken = cpu->A == 0u;
        *target = *taken ? 0xa842u : 0xa833u;
        break;
    case 0xa839u:
        *taken = false;
        *target = 0xa83bu;
        break;
    case 0xa840u:
        *taken = !((uint16_t)(score - 21u) & 0x8000u);
        *target = *taken ? 0xa88au : 0xa842u;
        break;
    case 0xa84du:
        *taken = ((uint16_t)(deck_card - 10u) & 0x8000u) != 0u;
        *target = *taken ? 0xa852u : 0xa84fu;
        break;
    case 0xa85cu:
        *taken = !((uint16_t)(21u - p->candidate) & 0x8000u);
        *target = *taken ? 0xa87au : 0xa85eu;
        break;
    case 0xa863u:
        *taken = !((uint16_t)(score - 17u) & 0x8000u);
        *target = *taken ? 0xa86du : 0xa865u;
        break;
    case 0xa86bu:
        *taken = false;
        *target = 0xa86du;
        break;
    case 0xa876u:
        *taken = !((uint16_t)(p->deck - 60u) & 0x8000u);
        *target = *taken ? 0xa88au : 0xa878u;
        break;
    case 0xa888u:
        *taken = Lufia2ReadWramWord(cpu, 0x70c6u + (uint16_t)(p->hand * 2u)) != 5u;
        *target = *taken ? 0xa819u : 0xa88au;
        break;
    case 0xa8a2u:
        *taken = !(p->scratch4 & 0x8000u);
        *target = *taken ? 0xa891u : 0xa8a4u;
        break;
    case 0xa8c9u:
        *taken = !(p->scratchb & 0x8000u);
        *target = *taken ? 0xa8b8u : 0xa8cbu;
        break;
    case 0xa8d7u:
        *taken = !(p->position & 0x8000u);
        *target = *taken ? 0xa8d1u : 0xa8d9u;
        break;
    case 0xa8dfu:
        *taken = !((uint16_t)(p->ranks[0] - p->ranks[1]) & 0x8000u);
        *target = *taken ? 0xa8e4u : 0xa8e1u;
        break;
    case 0xa8e7u:
        *taken = !((uint16_t)(p->ranks[0] - p->ranks[2]) & 0x8000u);
        *target = *taken ? 0xa8ecu : 0xa8e9u;
        break;
    case 0xa8efu:
        *taken = !((uint16_t)(p->ranks[0] - p->ranks[3]) & 0x8000u);
        *target = *taken ? 0xa8f4u : 0xa8f1u;
        break;
    case 0xa8f7u:
        *taken = p->ranks[0] != 0u;
        *target = *taken ? 0xa939u : 0xa8f9u;
        break;
    case 0xa90bu:
        *taken = !((uint16_t)(21u - score) & 0x8000u);
        *target = *taken ? 0xa910u : 0xa90du;
        break;
    case 0xa927u:
        *taken = ((uint16_t)(21u - score) & 0x8000u) != 0u;
        *target = *taken ? 0xa933u : 0xa929u;
        break;
    case 0xa92eu:
        *taken = !((uint16_t)(p->ranks[0] - score) & 0x8000u);
        *target = *taken ? 0xa933u : 0xa930u;
        break;
    case 0xa937u:
        *taken = !(p->scratch4 & 0x8000u);
        *target = *taken ? 0xa91au : 0xa939u;
        break;
    case 0xa981u:
        *taken = !(p->scratch13 & 0x8000u);
        *target = *taken ? 0xa95bu : 0xa983u;
        break;
    case 0xa990u:
        *taken = p->scratch2 != 0u;
        *target = *taken ? 0xa93eu : 0xa992u;
        break;
    case 0xa9ebu:
        *taken = p->scratch4 != 3u;
        *target = *taken ? 0xa9c6u : 0xa9edu;
        break;
    case 0xaa02u:
        *taken = Lufia2ReadWramWord(cpu, 0x7107u) != 0u;
        *target = *taken ? 0xaa0cu : 0xaa04u;
        break;
    case 0xaa18u:
        *taken = cpu->A != 1u;
        *target = *taken ? 0xaa12u : 0xaa1au;
        break;
    case 0xaa61u:
        *taken = score != 0u;
        *target = *taken ? 0xaaafu : 0xaa63u;
        break;
    case 0xaa6eu:
        *taken = (Lufia2ReadWramWord(cpu, 0xb55u) | Lufia2ReadWramWord(cpu, 0xb57u)) != 0u;
        *target = *taken ? 0xaa9fu : 0xaa70u;
        break;
    case 0xaa93u:
        *taken = (cpu->A & 0xffu) != 0u;
        *target = *taken ? 0xaa98u : 0xaa95u;
        break;
    case 0xc91eu:
        *taken = (cpu->A & 0xffu) != 1u;
        *target = *taken ? 0xc910u : 0xc920u;
        break;
    case 0xc940u:
        *taken = (uint8_t)p->scratch2 != 0u;
        *target = *taken ? 0xc93bu : 0xc942u;
        break;
    case 0xc94du:
        *taken = (uint8_t)p->scratch4 != 0u;
        *target = *taken ? 0xc930u : 0xc94fu;
        break;
    case 0xc97au:
        *taken = cpu->ram[0x71fau] != 0u;
        *target = *taken ? 0xc97fu : 0xc97cu;
        break;
    case 0xc998u: {
        const uint16_t location =
            Lufia2ReadWramWord(cpu, 0x70eau + Lufia2ReadWramWord(cpu, 0x71f8u));
        *taken = !((uint16_t)(Lufia2ReadWramWord(cpu, 0x711cu + location) - 1u) & 0x8000u);
        *target = *taken ? 0xc9bcu : 0xc99au;
        break;
    }
    case 0xc9a2u:
        *taken = !cpu->ram[0x30u];
        *target = *taken ? 0xc9b7u : 0xc9a4u;
        break;
    case 0xc9adu:
        *taken = (cpu->A & 0xffu) != 1u;
        *target = *taken ? 0xc99au : 0xc9afu;
        break;
    case 0xc9cau:
        *taken = !cpu->ram[0x30u];
        *target = *taken ? 0xc9e7u : 0xc9ccu;
        break;
    case 0xc9d5u:
        *taken = (cpu->A & 0xffu) != 1u;
        *target = *taken ? 0xc9ddu : 0xc9d7u;
        break;
    case 0xc9e0u:
        *taken = !(cpu->A & 0xf00u);
        *target = *taken ? 0xc9c2u : 0xc9e2u;
        break;
    case 0xc9fcu:
        *taken = !Lufia2ReadWramWord(cpu, 0x71cau);
        *target = *taken ? 0xca67u : 0xc9feu;
        break;
    case 0xca26u:
        *taken = !(cpu->A & 0xffu);
        *target = *taken ? 0xca1eu : 0xca28u;
        break;
    case 0xca30u:
        *taken = !Lufia2ReadWramWord(cpu, 0x71ccu);
        *target = *taken ? 0xca8eu : 0xca32u;
        break;
    case 0xca50u:
        *taken = !cpu->ram[0u];
        *target = *taken ? 0xca8eu : 0xca52u;
        break;
    case 0xca58u:
        *taken = !Lufia2ReadWramWord(cpu, 0x71cau);
        *target = *taken ? 0xca67u : 0xca5au;
        break;
    case 0xca8au:
        *taken = !(cpu->A & 0xffu);
        *target = *taken ? 0xca82u : 0xca8cu;
        break;
    case 0xcab1u:
        *taken = !cpu->ram[0u];
        *target = *taken ? 0xcaefu : 0xcab3u;
        break;
    case 0xcabdu:
        *taken = (Lufia2ReadWramWord(cpu, 0xb55u) | Lufia2ReadWramWord(cpu, 0xb57u)) != 0u;
        *target = *taken ? 0xcae9u : 0xcabfu;
        break;
    case 0xcae0u:
        *taken = !(cpu->A & 0xffu);
        *target = *taken ? 0xcad8u : 0xcae2u;
        break;
    default:
        return false;
    }
    return true;
}

static bool ProjectGameSessionOpcode(const CpuState *cpu, GameSessionProjection *projection,
                                     uint16_t pc) {
    switch (pc) {
    case 0xa73du:
    case 0xa754u:
        projection->hand = 0u;
        break;
    case 0xa742u:
    case 0xa747u:
    case 0xa74cu:
    case 0xa7c6u:
    case 0xa810u:
        ++projection->hand;
        break;
    case 0xa759u:
    case 0xa8a7u:
    case 0xa8fcu:
    case 0xa93cu:
        projection->scratch2 = 3u;
        break;
    case 0xa79du:
    case 0xa88fu:
    case 0xa8b6u:
    case 0xa913u:
        projection->scratch2 = 0u;
        break;
    case 0xa7cau:
    case 0xa81bu:
        projection->scratch2 = projection->hand;
        break;
    case 0xa7d6u:
    case 0xa842u:
        projection->position = projection->deck;
        break;
    case 0xa7e9u:
    case 0xa855u: {
        unsigned card = Lufia2ReadWramWord(cpu, 0x7036u + projection->deck) & 0xffu;
        if (card >= 10u)
            card = 10u;
        projection->candidate = (uint16_t)(Lufia2ReadWramWord(cpu, 0u) + card);
        projection->scratch2 = projection->candidate;
        break;
    }
    case 0xa807u:
    case 0xa881u:
        projection->index = (uint16_t)(projection->hand * 2u);
        break;
    case 0xa86du:
    case 0xa86fu:
        ++projection->deck;
        break;
    case 0xa88du:
        projection->scratch4 = 3u;
        break;
    case 0xa898u:
    case 0xa8c1u:
    case 0xa921u:
    case 0xa944u:
        projection->index = (uint16_t)(projection->scratch2 * 2u);
        break;
    case 0xa89eu:
    case 0xa8bbu:
    case 0xa933u:
        ++projection->scratch2;
        break;
    case 0xa8a0u:
    case 0xa935u:
        --projection->scratch4;
        break;
    case 0xa8aeu:
        projection->ranks[0] = Lufia2ReadWramWord(cpu, 0u);
        break;
    case 0xa8b4u:
        projection->scratchb = 2u;
        break;
    case 0xa8c4u:
        if (projection->index > 6u || (projection->index & 1u))
            return false;
        projection->ranks[projection->index / 2u] = Lufia2ReadWramWord(cpu, 0u);
        break;
    case 0xa8c7u:
        --projection->scratchb;
        break;
    case 0xa8cbu:
    case 0xa910u:
        projection->index = 0u;
        break;
    case 0xa8ceu:
    case 0xa915u:
        projection->position = 2u;
        break;
    case 0xa8d4u:
    case 0xa8d5u:
    case 0xa97bu:
    case 0xa97cu:
        ++projection->index;
        break;
    case 0xa8d6u:
        --projection->position;
        break;
    case 0xa903u:
        projection->ranks[0] = Lufia2ReadWramWord(cpu, 0u);
        break;
    case 0xa90du:
        projection->ranks[0] = 0u;
        break;
    case 0xa918u:
        projection->scratch4 = projection->position;
        break;
    case 0xa94fu:
        projection->scratch13 =
            (uint16_t)(Lufia2ReadWramWord(cpu, 0x70c6u + projection->index) - 1u);
        break;
    case 0xa958u:
        projection->index = (uint16_t)(projection->scratch2 * 10u);
        break;
    case 0xa979u:
        projection->index = Lufia2ReadWramWord(cpu, 0x11u);
        break;
    case 0xa97fu:
        --projection->scratch13;
        break;
    case 0xa98eu:
        --projection->scratch2;
        break;
    case 0xa9c4u:
        projection->scratch4 = 0u;
        break;
    case 0xa9cau:
        projection->index = (uint16_t)(projection->scratch4 * 2u);
        break;
    case 0xa9e4u:
        ++projection->scratch4;
        break;
    case 0xc93eu:
        projection->scratch2 = (uint8_t)(projection->scratch2 - 1u);
        break;
    case 0xc94bu:
        projection->scratch4 = (uint8_t)(projection->scratch4 - 1u);
        break;
    case 0xc98du:
        projection->index = Lufia2ReadWramWord(cpu, 0x71f8u);
        break;
    case 0xc991u:
        projection->index = Lufia2ReadWramWord(cpu, 0x70eau + projection->index);
        break;
    default:
        break;
    }
    return true;
}

static unsigned GameSessionOpcodeCycles(const GameSessionProjection *projection,
                                        const FixedSpanOpcode *op) {
    unsigned cycles = op->cycles;
    unsigned base = 0u;
    unsigned index = projection->index;
    switch (op->pc) {
    case 0xa7d8u:
    case 0xa844u:
        base = 0x7036u;
        index = projection->position;
        break;
    case 0xa808u:
    case 0xa882u:
    case 0xa94bu:
        base = 0x70c6u;
        break;
    case 0xa960u:
        base = 0x709eu;
        break;
    case 0xa9cbu:
        base = 0x70ceu;
        break;
    case 0xa9d0u:
        base = 0x70e9u;
        break;
    case 0xc98eu:
        base = 0x70eau;
        break;
    case 0xc992u:
        base = 0x711cu;
        break;
    default:
        break;
    }
    if (base && (base >> 8) != ((base + index) >> 8))
        ++cycles;
    return cycles;
}

static bool AppendGameSessionPhase(GameSessionClock *clock, uint16_t pc,
                                   GameSessionProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const GameSessionPhase *phase = Lufia2FindGameSessionPhase(pc);
        if (!phase || clock->span.count + phase->opcode_count + 1u >= GAME_SESSION_CLOCK_CAPACITY)
            return false;
        const FixedSpanOpcode *opcodes = lufia2_game_session_opcodes + phase->first_opcode;
        for (unsigned i = 0u; i < phase->opcode_count; ++i) {
            const FixedSpanOpcode *op = opcodes + i;
            if (!ProjectGameSessionOpcode(cpu, &projection, op->pc))
                return false;
            const unsigned cycles = GameSessionOpcodeCycles(&projection, op);
            const unsigned repetitions = op->pc == 0xc839u || op->pc == 0xc845u ? 256u : 1u;
            for (unsigned copy = 0u; copy < repetitions; ++copy) {
                if (clock->span.count + 1u >= GAME_SESSION_CLOCK_CAPACITY)
                    return false;
                GameSessionOpcode(clock, op->pc, op->fetched, cycles, op->data_bytes);
            }
        }
        if (phase->return_pc) {
            clock->returning = true;
            clock->next = 0x840000u | phase->return_pc;
        }
        if (!phase->branch)
            return true;
        bool taken;
        if (!GameSessionBranch(clock, phase->branch, &projection, &taken, &pc))
            return false;
        GameSessionOpcode(clock, phase->branch, 2u, taken ? 3u : 2u, 0u);
    }
}

static bool GameSessionWindowSupported(const GameSessionClock *clock) {
    CpuState *cpu = clock->call.cpu;
    if (!GameSessionRegistersSupported(cpu) || cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    unsigned budget = clock->returning ? cpu_region_speed(clock->next) + 2u * 8u + 3u * 6u : 0u;
    for (unsigned i = 0u; i < clock->span.count; ++i) {
        const FixedSpanOpcode *op = clock->timing + i;
        budget += op->fetched * cpu_region_speed(0x840000u | op->pc) + op->data_bytes * 8u +
                  (op->cycles - op->fetched - op->data_bytes) * 6u;
    }
    budget += 40u * (budget / 1324u + 1u);
    if (!budget || cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x840000u, 0x1ffcu, true, 1363u, budget))
        return false;
    if (g_snes->vPos < 225u) {
        const unsigned until_vblank = (225u - g_snes->vPos) * 1364u - g_snes->hPos;
        if (!g_snes->hdmaBeamOff || until_vblank <= budget)
            return false;
    } else if (g_snes->vPos >= 262u || (262u - g_snes->vPos) * 1364u - g_snes->hPos <= budget) {
        return false;
    }
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareGameSessionClock(GameSessionClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->returning = false;
    clock->next = pc;
    if (!g_snes || !g_snes->cart || !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize < 0x140000u || (pc >> 16) != 0x84u ||
        !GameSessionRegistersSupported(cpu))
        return false;
    const GameSessionPhase *phase = Lufia2FindGameSessionPhase((uint16_t)pc);
    if (!phase ||
        (pc != 0x84c826u && pc != 0x84aaafu && pc != 0x84aab2u &&
         cpu->m_flag != phase->byte_mode) ||
        (cpu->DB != 0x7eu && pc != 0x84a705u && pc != 0x84a710u &&
         (pc < 0x84c826u || pc > 0x84c8acu)))
        return false;
    const GameSessionProjection projection = {
        Lufia2ReadWramWord(cpu, 0x17u),
        Lufia2ReadWramWord(cpu, 2u),
        Lufia2ReadWramWord(cpu, 4u),
        Lufia2ReadWramWord(cpu, 0xbu),
        Lufia2ReadWramWord(cpu, 0x13u),
        Lufia2ReadWramWord(cpu, 0x15u),
        Lufia2ReadWramWord(cpu, 2u),
        cpu->X,
        cpu->Y,
        {Lufia2ReadWramWord(cpu, 0x70e7u), Lufia2ReadWramWord(cpu, 0x70e9u),
         Lufia2ReadWramWord(cpu, 0x70ebu), Lufia2ReadWramWord(cpu, 0x70edu)}};
    return AppendGameSessionPhase(clock, (uint16_t)pc, projection) &&
           GameSessionWindowSupported(clock);
}

static uint8_t GameSessionChild(void *context, Lufia2CpuState *state, uint32_t target,
                                uint32_t site, uint8_t frame_size) {
    GameSessionClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareGameSessionClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
                                             clock->call.cpu, landing, landing,
                                             clock->call.frame.entry_s, clock->call.frame.hrv) +
                                         1);
    return 0u;
}

typedef Lufia2ExecutionResult (*GameSessionRun)(const Lufia2Memory *, Lufia2CpuState *,
                                                Lufia2PushedChildCall, void *);

static RecompReturn RunGameSession(CpuState *cpu, uint32_t entry, GameSessionRun run) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    GameSessionClock clock = {0};
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (cpu->host_return_valid != 2u || !PrepareGameSessionClock(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, GameSessionChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.returning && clock.next == result.pc && clock.span.index == clock.span.count &&
           !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

RecompReturn Lufia2TimedCardGame(CpuState *cpu) {
    return RunGameSession(cpu, 0x84a705u, Lufia2CardGameRun);
}

RecompReturn Lufia2TimedBoardGame(CpuState *cpu) {
    return RunGameSession(cpu, 0x84c826u, Lufia2BoardGameRun);
}
#endif
