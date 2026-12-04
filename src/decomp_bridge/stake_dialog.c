#include "stake_dialog.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_STAKE_DIALOGS)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "lufia2/board_game.h"
#include "lufia2/card_game.h"
#include "stake_dialog_timing.h"
#include "menu_span_timing.h"
#include "wram_words.h"

extern Snes *g_snes;

enum { STAKE_DIALOG_CLOCK_CAPACITY = 2048u };

typedef struct StakeDialogClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[STAKE_DIALOG_CLOCK_CAPACITY];
    ActorPushedCall call;
    uint32_t next;
    bool returning;
} StakeDialogClock;

typedef struct StakeDialogProjection {
    uint16_t index;
    uint16_t remaining;
    uint16_t selected;
    uint16_t reserved;
    uint16_t balance;
    uint16_t balance_high;
    uint16_t digits;
    uint16_t rows;
    uint16_t columns;
    uint16_t input;
    uint16_t changed;
} StakeDialogProjection;

static void StakeDialogOpcode(StakeDialogClock *clock, unsigned pc, unsigned fetched,
                              unsigned cycles, unsigned data) {
    assert(clock->span.count < STAKE_DIALOG_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){(uint16_t)pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

static bool ProjectStakeDialogOpcode(const CpuState *cpu, StakeDialogProjection *projection,
                                     uint16_t pc) {
    switch (pc) {
    case 0xac6fu:
    case 0xd1f5u:
        projection->reserved = 0u;
        break;
    case 0xac72u:
    case 0xd1f8u:
        projection->selected = Lufia2ReadWramWord(cpu, 0x69dcu);
        break;
    case 0xacaau:
        ++projection->selected;
        break;
    case 0xacd0u:
    case 0xd23au:
        projection->selected = (uint16_t)(projection->balance + projection->reserved);
        break;
    case 0xacd2u:
    case 0xd23cu:
        projection->reserved = 0u;
        break;
    case 0xad71u:
        projection->index = 0u;
        break;
    case 0xad74u:
        projection->remaining = 12u;
        break;
    case 0xad7du:
    case 0xad7eu:
    case 0xad82u:
    case 0xad83u:
        ++projection->index;
        break;
    case 0xad84u:
        --projection->remaining;
        break;
    case 0xd247u:
        if (projection->selected > 99u)
            return false;
        projection->digits = projection->selected;
        break;
    case 0xd24bu:
        projection->digits = (uint16_t)(projection->digits - 10u);
        break;
    case 0xd30du:
        projection->changed = 1u;
        break;
    case 0xd315u:
        projection->changed = 99u;
        break;
    case 0xd320u:
        projection->changed = (uint8_t)(projection->selected + 10u);
        break;
    case 0xd326u:
    case 0xd347u:
        projection->changed = 99u;
        break;
    case 0xd333u:
        projection->changed = (uint8_t)(projection->selected - 10u);
        break;
    case 0xd339u:
        projection->changed = 1u;
        break;
    case 0xd342u:
        projection->changed = (uint8_t)(projection->selected + 1u);
        break;
    case 0xd350u:
        projection->changed = (uint8_t)(projection->selected - 1u);
        break;
    case 0xd353u:
        ++projection->changed;
        break;
    case 0xd328u:
        projection->selected = (projection->selected & 0xff00u) | projection->changed;
        break;
    case 0xd36cu:
        projection->columns = 11u;
        break;
    case 0xd371u:
    case 0xd393u:
        projection->index = 0xccu;
        break;
    case 0xd374u:
        projection->remaining = 11u;
        break;
    case 0xd381u:
    case 0xd382u:
    case 0xd383u:
    case 0xd384u:
    case 0xd3b0u:
    case 0xd3b1u:
    case 0xd3bfu:
    case 0xd3c0u:
    case 0xd3c7u:
    case 0xd3c8u:
    case 0xd3d4u:
    case 0xd3d5u:
        ++projection->index;
        break;
    case 0xd385u:
        --projection->remaining;
        break;
    case 0xd38fu:
        --projection->columns;
        break;
    case 0xd3a0u:
        projection->rows = 1u;
        break;
    case 0xd3a5u:
        projection->columns = 2u;
        break;
    case 0xd3dcu:
        --projection->columns;
        break;
    case 0xd3ecu:
        --projection->rows;
        break;
    default:
        break;
    }
    return true;
}

static bool StakeDialogBranch(uint16_t branch, const StakeDialogProjection *projection,
                              uint16_t accumulator, bool *taken, uint16_t *target) {
    switch (branch) {
    case 0xaca8u:
        *taken = projection->selected != 0u;
        *target = *taken ? 0xacacu : 0xacaau;
        break;
    case 0xacb8u:
        *taken = projection->balance_high != 0u;
        *target = *taken ? 0xacd5u : 0xacbau;
        break;
    case 0xacc4u:
        *taken = (uint16_t)(projection->balance + projection->reserved) >= projection->selected;
        *target = *taken ? 0xacd5u : 0xacc6u;
        break;
    case 0xad0au:
        *taken = projection->reserved == projection->selected;
        *target = *taken ? 0xad41u : 0xad0cu;
        break;
    case 0xad1bu:
        *taken = ((uint16_t)(projection->reserved - projection->selected) & 0x8000u) != 0u;
        *target = *taken ? 0xad2bu : 0xad1du;
        break;
    case 0xad24u:
        *taken = projection->balance +
                     (unsigned)(uint16_t)(projection->reserved - projection->selected) <=
                 0xffffu;
        *target = *taken ? 0xad41u : 0xad26u;
        break;
    case 0xad3cu:
        *taken = projection->balance >= (uint16_t)(projection->selected - projection->reserved);
        *target = *taken ? 0xad41u : 0xad3eu;
        break;
    case 0xad5eu:
        *taken = accumulator == 1u;
        *target = *taken ? 0xad63u : 0xad60u;
        break;
    case 0xad85u:
        *taken = projection->remaining != 0u;
        *target = *taken ? 0xad7au : 0xad87u;
        break;
    case 0xd220u:
        *taken = projection->balance_high != 0u;
        *target = *taken ? 0xd23fu : 0xd222u;
        break;
    case 0xd22du:
        *taken = (uint16_t)(projection->balance + projection->reserved) >= projection->selected;
        *target = *taken ? 0xd23fu : 0xd22fu;
        break;
    case 0xd24du:
        *taken = !(projection->digits & 0x8000u);
        *target = *taken ? 0xd249u : 0xd24fu;
        break;
    case 0xd2acu:
        *taken = projection->reserved == projection->selected;
        *target = *taken ? 0xd2e4u : 0xd2aeu;
        break;
    case 0xd2bdu:
        *taken = ((uint16_t)(projection->reserved - projection->selected) & 0x8000u) != 0u;
        *target = *taken ? 0xd2cdu : 0xd2bfu;
        break;
    case 0xd2c6u:
        *taken = projection->balance +
                     (unsigned)(uint16_t)(projection->reserved - projection->selected) <=
                 0xffffu;
        *target = *taken ? 0xd2e4u : 0xd2c8u;
        break;
    case 0xd2dfu:
        *taken = projection->balance >= (uint16_t)(projection->selected - projection->reserved);
        *target = *taken ? 0xd2e4u : 0xd2e1u;
        break;
    case 0xd304u:
        *taken = accumulator == 0u;
        *target = *taken ? 0xd2fbu : 0xd306u;
        break;
    case 0xd30bu:
        *taken = (accumulator & 0xffu) != 6u;
        *target = *taken ? 0xd311u : 0xd30du;
        break;
    case 0xd313u:
        *taken = (accumulator & 0xffu) != 5u;
        *target = *taken ? 0xd319u : 0xd315u;
        break;
    case 0xd31bu:
        *taken = !(projection->input & 0x100u);
        *target = *taken ? 0xd32du : 0xd31du;
        break;
    case 0xd324u:
        *taken = ((uint8_t)(projection->changed - 99u) & 0x80u) != 0u;
        *target = *taken ? 0xd328u : 0xd326u;
        break;
    case 0xd32eu:
        *taken = !(projection->input & 0x200u);
        *target = *taken ? 0xd33du : 0xd330u;
        break;
    case 0xd337u:
        *taken = !((uint8_t)(projection->changed - 1u) & 0x80u);
        *target = *taken ? 0xd328u : 0xd339u;
        break;
    case 0xd33eu:
        *taken = !(projection->input & 0x400u);
        *target = *taken ? 0xd34bu : 0xd340u;
        break;
    case 0xd345u:
        *taken = ((uint8_t)(projection->changed - 99u) & 0x80u) != 0u;
        *target = *taken ? 0xd328u : 0xd347u;
        break;
    case 0xd34cu:
        *taken = !(projection->input & 0x800u);
        *target = *taken ? 0xd356u : 0xd34eu;
        break;
    case 0xd351u:
        *taken = projection->changed != 0u;
        *target = *taken ? 0xd328u : 0xd353u;
        break;
    case 0xd35cu:
        *taken = projection->input != 1u;
        *target = *taken ? 0xd2fbu : 0xd35eu;
        break;
    case 0xd386u:
        *taken = !(projection->remaining & 0x8000u);
        *target = *taken ? 0xd377u : 0xd388u;
        break;
    case 0xd391u:
        *taken = !(projection->columns & 0x8000u);
        *target = *taken ? 0xd371u : 0xd393u;
        break;
    case 0xd3deu:
        *taken = !(projection->columns & 0x8000u);
        *target = *taken ? 0xd3aau : 0xd3e0u;
        break;
    case 0xd3eeu:
        *taken = !(projection->rows & 0x8000u);
        *target = *taken ? 0xd3a5u : 0xd3f0u;
        break;
    default:
        return false;
    }
    return true;
}

static bool AppendStakeDialogPhase(StakeDialogClock *clock, uint16_t pc,
                                   StakeDialogProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const MenuPhaseTiming *phase = Lufia2FindStakeDialogPhase(pc);
        if (!phase || clock->span.count + phase->opcode_count + 1u >= STAKE_DIALOG_CLOCK_CAPACITY)
            return false;
        const FixedSpanOpcode *opcodes = lufia2_stake_dialog_opcodes + phase->first_opcode;
        for (unsigned i = 0u; i < phase->opcode_count; ++i) {
            const FixedSpanOpcode *op = opcodes + i;
            if (!ProjectStakeDialogOpcode(cpu, &projection, op->pc))
                return false;
            unsigned cycles = op->cycles;
            switch (op->pc) {
            case 0xd377u:
            case 0xd3b2u:
            case 0xd3c9u:
                if ((0x100u >> 8) != ((0x100u + projection.index) >> 8))
                    ++cycles;
                break;
            default:
                break;
            }
            StakeDialogOpcode(clock, op->pc, op->fetched, cycles, op->data_bytes);
        }
        if (phase->return_pc) {
            clock->returning = true;
            clock->next = 0x840000u | phase->return_pc;
        }
        if (!phase->branch)
            return true;
        bool taken;
        if (!StakeDialogBranch(phase->branch, &projection, cpu->A, &taken, &pc))
            return false;
        StakeDialogOpcode(clock, phase->branch, 2u, taken ? 3u : 2u, 0u);
    }
}

static bool StakeDialogRegistersSupported(const CpuState *cpu) {
    return Lufia2MenuSpanRegistersSupported(cpu) && cpu->DB == 0x7eu;
}

static bool StakeDialogWindowSupported(const StakeDialogClock *clock) {
    return StakeDialogRegistersSupported(clock->call.cpu) &&
           Lufia2MenuSpanWindowSupported(&clock->span, clock->returning ? clock->next : 0u);
}

static bool PrepareStakeDialogClock(StakeDialogClock *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = clock->call.cpu;
    clock->span.bank = 0x840000u;
    clock->span.timing = clock->timing;
    clock->returning = false;
    clock->next = pc;
    if (!g_snes || !g_snes->cart || !g_snes->cart->rom || g_snes->cart->type != CART_LOROM ||
        g_snes->cart->romSize < 0x140000u || (pc >> 16) != 0x84u ||
        !StakeDialogRegistersSupported(cpu))
        return false;
    const MenuPhaseTiming *phase = Lufia2FindStakeDialogPhase((uint16_t)pc);
    if (!phase || (pc != 0x84d1efu && cpu->m_flag != phase->byte_mode))
        return false;
    const StakeDialogProjection projection = {cpu->X,
                                              cpu->Y,
                                              Lufia2ReadWramWord(cpu, 0x0bu),
                                              Lufia2ReadWramWord(cpu, 0x69e0u),
                                              Lufia2ReadWramWord(cpu, 0xb55u),
                                              Lufia2ReadWramWord(cpu, 0xb57u),
                                              0u,
                                              Lufia2ReadWramWord(cpu, 2u),
                                              Lufia2ReadWramWord(cpu, 0u),
                                              cpu->A,
                                              0u};
    return AppendStakeDialogPhase(clock, (uint16_t)pc, projection) &&
           StakeDialogWindowSupported(clock);
}

static uint8_t StakeDialogChild(void *context, Lufia2CpuState *state, uint32_t target,
                                uint32_t site, uint8_t frame_size) {
    StakeDialogClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareStakeDialogClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
                                             clock->call.cpu, landing, landing,
                                             clock->call.frame.entry_s, clock->call.frame.hrv) +
                                         1);
    return 0u;
}

typedef Lufia2ExecutionResult (*StakeDialogRun)(const Lufia2Memory *, Lufia2CpuState *,
                                                Lufia2PushedChildCall, void *);

static RecompReturn RunStakeDialog(CpuState *cpu, uint32_t entry, StakeDialogRun run) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    StakeDialogClock clock = {0};
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (cpu->host_return_valid != 2u || !PrepareStakeDialogClock(&clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, StakeDialogChild, &clock);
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

RecompReturn Lufia2TimedCardGameStake(CpuState *cpu) {
    return RunStakeDialog(cpu, 0x84ac66u, Lufia2CardGameChooseStake);
}

RecompReturn Lufia2TimedBoardGameStake(CpuState *cpu) {
    return RunStakeDialog(cpu, 0x84d1efu, Lufia2BoardGameChooseStake);
}
#endif
