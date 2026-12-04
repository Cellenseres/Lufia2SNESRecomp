#include "battle_oam_tile_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_MENU_LEAVES) && defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS)
#include "bridge_call_frame.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "cpu_state_adapter.h"
#include "frame_returns.h"
#include "lufia2/battle.h"
#include "snes/interp_bridge.h"
#include "snes/snes.h"

extern Snes *g_snes;

#include "battle_clock_common.h"
#include "snes/apu.h"
#include <assert.h>
#include "action_clear_clock.h"
#include "battle_action_hooks.h"
#include "snesrecomp_platform/beam_clock.h"

static bool ActionWorkHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_ACTION_COPY_SPANS)
    if (Lufia2BattleActionWorkCopyHookOwned(pc, hook))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_ACTION_CLEAR_STEPS)
    return Lufia2DecompActionClearStepHookOwned(pc, hook);
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}

static bool BattleActionCopyClockSupported(const CpuState *cpu, unsigned kind,
    uint32_t entry, uint32_t end, unsigned room) {
    if (kind < 3u || cpu->PB != 0x85u || cpu->host_return_valid != 3u ||
        !Lufia2DecompFramePairedCallReady(cpu, entry) || !g_snes || !g_snes->dma ||
        !g_snes->cart || !g_snes->cart->rom || g_snes->vPos >= 225u ||
        !g_snes->hdmaBeamOff || g_snes->dma->hdmaPendingInit ||
        g_snes->autoJoyTimer || snesrecomp_beam_hold_active())
        return false;
    const Cart *cart = g_snes->cart;
    const unsigned rom_end = ((entry >> 16) & 0x7fu) * 0x8000u + (end & 0x7fffu);
    if (cart->romSize < rom_end || cart->superfx || cart->cx4 || cart->dsp1 ||
        cart->sdd1 || cart->sa1 || g_snes->hPos >= 1364u ||
        (uint64_t)(225u - g_snes->vPos) * 1364u - g_snes->hPos <= room)
        return false;
    return BattleClockAllows(cpu, entry, end, 3u, true, room, false, ActionWorkHookOwned);
}

RecompReturn Lufia2TimedActionWork(CpuState *cpu, unsigned kind) {
    static const uint16_t offsets[] = {0xccceu, 0xcce3u, 0xccf8u, 0xcd8cu, 0xcd9bu};
    static const uint16_t returns[] = {0xcce2u, 0xccf7u, 0xcd0fu, 0xcd9au, 0xcda9u};
    static const BattleLeafCost costs[] = {
        {896u, 541u, 145u}, {896u, 541u, 145u}, {3344u, 2327u, 343u},
        {2048u, 1500u, 275u}, {2048u, 1500u, 275u}
    };
    const uint32_t entry = (uint32_t)cpu->PB << 16 | offsets[kind];
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    BattleLeafCost cost = costs[kind];
    const bool supported = cpu == &g_cpu && cpu->ram && !cpu->emulation && !cpu->_flag_D &&
        (cpu->PB == 0x85u || cpu->PB == 0x05u) && (kind < 3u || cpu->m_flag) &&
        g_snes && g_snes->cart &&
        g_snes->cart->type == CART_LOROM &&
        interp_bridge_use_absolute_apu_timeline(rtl_apu_frame_timeline_active(),
            cart_has_sa1(g_snes->cart), rtl_apu_extended_frame_timing() &&
            g_snes->apu && g_snes->apu->portTimeValid) &&
        (BattleQuietClockAllows(cpu, entry,
            (entry & 0xff0000u) | (uint32_t)(returns[kind] + 1u), 3u, true,
            BattleLeafClockRoom(entry, cost), ActionWorkHookOwned) ||
         BattleActionCopyClockSupported(cpu, kind, entry,
            (entry & 0xff0000u) | (uint32_t)(returns[kind] + 1u),
            BattleLeafClockRoom(entry, cost)));
    if (!supported)
        return Lufia2BridgeFallback(cpu, &frame, entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    const Lufia2Memory memory = {Lufia2BridgeReadByte, Lufia2BridgeWriteByte, cpu, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (kind) {
    case 0u:
        result = Lufia2BattleClearActionWork(&memory, &state);
        break;
    case 1u:
        result = Lufia2BattleClearSavedActionWork(&memory, &state);
        break;
    case 2u:
        result = Lufia2BattleClearActionRecords(&memory, &state);
        break;
    case 3u:
        result = Lufia2BattleSaveActionWork(&memory, &state);
        break;
    default:
        result = Lufia2BattleRestoreActionWork(&memory, &state);
        break;
    }
    assert(result.flow == LUFIA2_EXECUTION_RETURNED &&
        (uint16_t)result.pc == returns[kind]);
    Lufia2BridgeStoreCpuState(cpu, &state);
    AccountBattleLeafBeforeReturn(cpu, entry, cost, 3u);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, (entry & 0xff0000u) | returns[kind]);
}

static BattleLeafCost BattleActionRecordCost(uint8_t mask, unsigned kind) {
    static const BattleLeafCost bases[] = {
        {58u, 39u, 7u}, {381u, 220u, 90u}, {1285u, 765u, 238u}
    };
    BattleLeafCost cost = bases[kind];
    if (mask & 0x80u) {
        ++cost.cycles;
        cost.rom_bytes += 2u;
    }
    while (!(mask & 1u)) {
        cost.cycles += 11u;
        cost.rom_bytes += 6u;
        cost.ram_bytes += 2u;
        mask >>= 1u;
    }
    return cost;
}

static uint8_t BattleActionRecordChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    const Lufia2Memory *memory = context;
    assert((target == 0x85ccceu && frame_size == 3u) ||
        (target == 0x85cdfau && frame_size == 2u));
    const Lufia2ExecutionResult result = target == 0x85ccceu
        ? Lufia2BattleClearActionWork(memory, state)
        : Lufia2BattleActionRecordPointer(memory, state);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED &&
        result.pc == (target == 0x85ccceu ? 0x85cce2u : 0x85ce20u));
    (void)result;
    const uint16_t low = memory->read_byte(memory->context, ++state->stack);
    const uint16_t high = memory->read_byte(memory->context, ++state->stack);
    if (frame_size == 3u)
        state->program_bank = memory->read_byte(memory->context, ++state->stack);
    assert(((uint32_t)state->program_bank << 16 |
        (uint16_t)((high << 8 | low) + 1u)) == site + frame_size + 1u);
    (void)low;
    (void)high;
    (void)site;
    return 1u;
}

RecompReturn Lufia2TimedActionRecord(CpuState *cpu, unsigned kind) {
    static const uint16_t offsets[] = {0xcdfau, 0xcdaau, 0xcdd0u};
    static const uint16_t returns[] = {0xce20u, 0xcdcfu, 0xcdf9u};
    const uint32_t entry = (uint32_t)cpu->PB << 16 | offsets[kind];
    const unsigned frame_size = kind ? 3u : 2u;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    if (cpu != &g_cpu || !cpu->ram || cpu->emulation || cpu->_flag_D ||
        cpu->PB != 0x85u || !(cpu->A & 0xffu) || !g_snes || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM ||
        (kind ? cpu->D || cpu->S < 0x1f10u :
            !cpu->m_flag || !((cpu->DB & 0x7fu) < 0x40u || cpu->DB == 0x7eu)))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    BattleLeafCost cost = BattleActionRecordCost((uint8_t)cpu->A, kind);
    bool (*owned)(uint32_t, InterpPreOpcodeHook) = NULL;
#if defined(LUFIA2_HAVE_NATIVE_ACTION_RECORD_COPY_SPANS)
    if (kind)
        owned = Lufia2BattleActionRecordCopyHookOwned;
#endif
    if (!interp_bridge_use_absolute_apu_timeline(rtl_apu_frame_timeline_active(),
            cart_has_sa1(g_snes->cart), rtl_apu_extended_frame_timing() &&
            g_snes->apu && g_snes->apu->portTimeValid) ||
        !BattleQuietClockAllows(cpu, entry, 0x850000u | (returns[kind] + 1u),
            frame_size, true, BattleLeafClockRoom(entry, cost), owned) ||
        (kind && !Lufia2DecompFrameRangeQuiet(0x85cdfau, 0x85ce21u)) ||
        (kind == 2u && !Lufia2DecompFrameRangeAllows(0x85ccceu, 0x85cce3u, ActionWorkHookOwned)))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    if (kind) {
        const unsigned pointer = kind == 1u ? 0xb5u : 0xb8u;
        const unsigned address = cpu->ram[pointer] | (unsigned)cpu->ram[pointer + 1u] << 8;
        if (cpu->ram[pointer + 2u] != 0x7fu || address < 0x4000u || address > 0xfff4u)
            return Lufia2BridgeFallback(cpu, &frame, entry);
    }
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    Lufia2Memory memory = {Lufia2BridgeReadByte, Lufia2BridgeWriteByte, cpu, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = !kind
        ? Lufia2BattleActionRecordPointer(&memory, &state)
        : kind == 1u ? Lufia2BattleLoadTurnRecord(&memory, &state,
            BattleActionRecordChild, &memory)
        : Lufia2BattleLoadActionRecord(&memory, &state,
            BattleActionRecordChild, &memory);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc ==
        (0x850000u | returns[kind]));
    Lufia2BridgeStoreCpuState(cpu, &state);
    AccountBattleLeafBeforeReturn(cpu, entry, cost, frame_size);
    return kind ? Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc)
                : Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif
