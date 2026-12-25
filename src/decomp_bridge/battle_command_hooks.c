#include "battle_command_hooks.h"
#include "rom_code_guard.h"

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_COMMAND_INPUT_STEPS) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_COMMAND_TILES) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_COMMAND_LOOP) || \
    defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"

extern Snes *g_snes;
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_COMMAND_INPUT_STEPS)
#include "lufia2/battle_command_steps.h"

bool Lufia2BattleCommandInputHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleCommandInputHook &&
        (pc == 0x818b34u || pc == 0x818b3au || pc == 0x81cbf1u ||
         pc == 0x81cc07u || pc == 0x81cc1au || pc == 0x81cc26u);
}

static void ActorBridgeBattleCommandWidth(CpuState *cpu, uint32_t entry) {
    const bool narrow = entry == 0x818b3au;
    const uint32_t end = entry + 2u;
    const unsigned reserve = 128u;
    if (cpu->m_flag == narrow || cpu->x_flag || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, true, false) ||
        Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2BattleCommandInputHook) < 1u)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    const unsigned offset = (uint16_t)entry;
    const Cart *cart = g_snes->cart;
    if (cart->romSize < offset + 2u ||
        Lufia2CodeByteDiffers(cart, offset, (narrow ? 0xe2u : 0xc2u)) || Lufia2CodeByteDiffers(cart, offset + 1u, 0x20u))
        return;

    const FixedSpanOpcode timing = {(uint16_t)entry, 2u, 3u, 0u};
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = &timing, .count = 1u};
    BeginFixedSpanOpcode(&clock);
    cpu->m_flag = narrow;
    cpu_mirrors_to_p(cpu);
    Lufia2DecompFrameReturnComplete(1u, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(end);
}

void Lufia2BattleCommandInputHook(CpuState *cpu, uint32_t entry) {
    if (entry == 0x818b34u || entry == 0x818b3au) {
        ActorBridgeBattleCommandWidth(cpu, entry);
        return;
    }
    if (!Lufia2BattleCommandInputHookOwned(entry, Lufia2BattleCommandInputHook) ||
        cpu != &g_cpu || cpu->PB != 0x81u || cpu->m_flag != 1u || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->DB != 0x97u ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    const unsigned reserve = entry == 0x81cbf1u ? 208u : entry == 0x81cc07u ? 160u
        : entry == 0x81cc1au ? 128u : 144u;
    const uint32_t end = entry == 0x81cbf1u ? 0x81cbffu : entry == 0x81cc07u ? 0x81cc22u
        : entry == 0x81cc1au ? 0x81cc1fu : 0x81cc2du;
    if (cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, false, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleCommandInputHookOwned))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    static const FixedSpanOpcode preview_closed[] = {
        {0xcbf1u, 2u, 3u, 1u}, {0xcbf3u, 1u, 2u, 0u},
        {0xcbf4u, 2u, 3u, 1u}, {0xcbf6u, 2u, 2u, 0u},
        {0xcbf8u, 3u, 4u, 1u}, {0xcbfbu, 2u, 3u, 0u}
    };
    static const FixedSpanOpcode preview_ready[] = {
        {0xcbf1u, 2u, 3u, 1u}, {0xcbf3u, 1u, 2u, 0u},
        {0xcbf4u, 2u, 3u, 1u}, {0xcbf6u, 2u, 2u, 0u},
        {0xcbf8u, 3u, 4u, 1u}, {0xcbfbu, 2u, 2u, 0u},
        {0xcbfdu, 2u, 2u, 0u}
    };
    static const FixedSpanOpcode primary[] = {
        {0xcc07u, 2u, 3u, 1u}, {0xcc09u, 2u, 2u, 0u},
        {0xcc0bu, 2u, 3u, 0u}, {0xcc14u, 2u, 2u, 0u}
    };
    static const FixedSpanOpcode alternate[] = {
        {0xcc07u, 2u, 3u, 1u}, {0xcc09u, 2u, 2u, 0u},
        {0xcc0bu, 2u, 2u, 0u}, {0xcc0du, 2u, 2u, 0u},
        {0xcc0fu, 2u, 3u, 0u}, {0xcc20u, 2u, 2u, 0u}
    };
    static const FixedSpanOpcode repeat[] = {
        {0xcc07u, 2u, 3u, 1u}, {0xcc09u, 2u, 2u, 0u},
        {0xcc0bu, 2u, 2u, 0u}, {0xcc0du, 2u, 2u, 0u},
        {0xcc0fu, 2u, 2u, 0u}, {0xcc11u, 3u, 3u, 0u}
    };
    static const FixedSpanOpcode primary_result[] = {
        {0xcc1au, 2u, 3u, 1u}, {0xcc1cu, 1u, 2u, 0u},
        {0xcc1du, 2u, 2u, 0u}
    };
    static const FixedSpanOpcode alternate_result[] = {
        {0xcc26u, 2u, 3u, 1u}, {0xcc28u, 1u, 2u, 0u},
        {0xcc29u, 2u, 2u, 0u}, {0xcc2bu, 2u, 2u, 0u}
    };
    const FixedSpanOpcode *plan;
    unsigned count;
    uint32_t stop;
    if (entry == 0x81cbf1u) {
        const bool ready = ((unsigned)cpu->ram[0x46u] << 1) & cpu->ram[0x47u] &
            0x20u & cpu->ram[0x057cu];
        plan = ready ? preview_ready : preview_closed;
        count = ready ? 7u : 6u;
        stop = ready ? 0x81cbffu : 0x81cc07u;
    } else if (entry == 0x81cc07u) {
        const uint8_t input = cpu->ram[0xddu];
        const bool first = (input & 0xa0u) != 0u;
        const bool second = !first && (input & 0x40u) != 0u;
        plan = first ? primary : second ? alternate : repeat;
        count = first ? 4u : 6u;
        stop = first ? 0x81cc16u : second ? 0x81cc22u : 0x81cb96u;
    } else {
        const bool first = entry == 0x81cc1au;
        plan = first ? primary_result : alternate_result;
        count = first ? 3u : 4u;
        stop = first ? 0x81cc1fu : 0x81cc2du;
    }
    if (Lufia2DecompFrameOwnedSpanBudget(entry, end,
            Lufia2BattleCommandInputHook) < count)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, end - entry, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = plan,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattleCommandInputStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == stop);
    assert(clock.index == clock.count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_COMMAND_TILES)
#include "lufia2/battle_command_tiles.h"

typedef Lufia2ExecutionResult (*CommandTilePreparation)(
    const Lufia2Memory *memory, Lufia2CpuState *cpu);

#if defined(LUFIA2_HAVE_NATIVE_SELECTED_COMMAND_TILE)
#endif

#if defined(LUFIA2_HAVE_NATIVE_PARTY_COMMAND_TILES)
#endif

bool Lufia2BattleCommandTileHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_PARTY_COMMAND_TILES)
    if ((pc == 0x81cc93u && hook == Lufia2BattlePartyCommandTileHook) ||
        (pc == 0x81ccafu && hook == Lufia2BattleContinuePartyCommandTilesHook))
        return true;
#endif
    if (pc == 0x81cb99u && hook == Lufia2BattleCommandTileHook)
        return true;
#if defined(LUFIA2_HAVE_NATIVE_SELECTED_COMMAND_TILE)
    return pc == 0x81cbb8u && hook == Lufia2BattleSelectedCommandTileHook;
#else
    return false;
#endif
}

static bool CommandTileClockContextSupported(
    const CpuState *cpu, uint32_t entry, unsigned clock_reserve) {
    if (cpu != &g_cpu || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->DB != 0x97u || cpu->D || cpu->_flag_D ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        cpu->S < 0x1f02u || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - clock_reserve ||
        !g_snes || !g_snes->dma || g_snes->dma->hdmaPendingInit)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false,
            fence - clock_reserve - 1u, clock_reserve))
        return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    return phase < 1364u && (!charged || charged == cpu->master_cycles);
}

#if defined(LUFIA2_HAVE_NATIVE_COMMAND_TILE_WINDOWS)
static bool CommandTileWindowSupported(
    const CpuState *cpu, uint32_t entry, unsigned clock_reserve) {
    if (cpu != &g_cpu || cpu->m_flag != 1u || cpu->x_flag || cpu->DB != 0x97u ||
        cpu->D || cpu->_flag_D || cpu->S < 0x1f02u ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - clock_reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, clock_reserve, 0x1ffcu, false, false))
        return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    return phase < 1364u && (!charged || charged == cpu->master_cycles);
}
#endif

static bool CommandTileClockSupported(const CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_COMMAND_TILE_WINDOWS)
    if (entry != 0x81cb99u || cpu->X > 6u || cpu->X % 3u)
        return false;
    if (!Lufia2DecompOpcodeWindowReady() ||
        Lufia2DecompFrameSpanBudget(entry, 0x81cbafu, Lufia2BattleCommandTileHook) < 10u)
        return false;
    if (CommandTileClockContextSupported(cpu, entry, 34u * 8u + 80u))
        return true;
    return CommandTileWindowSupported(cpu, entry, 352u);
#else
    return entry == 0x81cb99u && cpu->X <= 6u && !(cpu->X % 3u) &&
        CommandTileClockContextSupported(cpu, entry, 34u * 8u + 80u) &&
        Lufia2DecompFrameRangeAllows(entry, 0x81cbafu, Lufia2BattleCommandTileHookOwned);
#endif
}

static void RunCommandTilePhase(CpuState *cpu, const FixedSpanOpcode *timing,
    unsigned count, CommandTilePreparation prepare, uint32_t stop) {
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x810000u;
    clock.timing = timing;
    clock.count = count;
    const Lufia2Memory memory = {
        FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = prepare(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == stop);
    (void)stop;
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

void Lufia2BattleCommandTileHook(CpuState *cpu, uint32_t entry) {
    if (!CommandTileClockSupported(cpu, entry))
        return;
    static const FixedSpanOpcode timing[] = {
        {0xcb99u, 4u, 5u, 1u}, {0xcb9du, 2u, 3u, 1u},
        {0xcb9fu, 4u, 5u, 1u}, {0xcba3u, 2u, 3u, 1u},
        {0xcba5u, 4u, 5u, 1u}, {0xcba9u, 2u, 3u, 1u},
        {0xcbabu, 1u, 2u, 0u}, {0xcbacu, 1u, 2u, 0u},
        {0xcbadu, 1u, 2u, 0u}, {0xcbaeu, 1u, 4u, 2u}
    };
    RunCommandTilePhase(cpu, timing, sizeof timing / sizeof timing[0],
        Lufia2BattlePrepareCommandTile, 0x81cbafu);
}

#if defined(LUFIA2_HAVE_NATIVE_SELECTED_COMMAND_TILE)
static bool SelectedCommandTileClockSupported(const CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_COMMAND_TILE_WINDOWS)
    if (entry != 0x81cbb8u || !Lufia2DecompOpcodeWindowReady() ||
        Lufia2DecompFrameSpanBudget(entry, 0x81cbddu,
            Lufia2BattleSelectedCommandTileHook) < 17u)
        return false;
    return CommandTileClockContextSupported(cpu, entry, 53u * 8u + 80u) ||
        CommandTileWindowSupported(cpu, entry, 53u * 8u + 80u);
#else
    return entry == 0x81cbb8u &&
        CommandTileClockContextSupported(cpu, entry, 53u * 8u + 80u) &&
        Lufia2DecompFrameRangeAllows(entry, 0x81cbddu, Lufia2BattleCommandTileHookOwned);
#endif
}

void Lufia2BattleSelectedCommandTileHook(CpuState *cpu, uint32_t entry) {
    if (!SelectedCommandTileClockSupported(cpu, entry))
        return;
    static const FixedSpanOpcode timing[] = {
        {0xcbb8u, 2u, 3u, 0u}, {0xcbbau, 2u, 3u, 1u},
        {0xcbbcu, 1u, 2u, 0u}, {0xcbbdu, 1u, 2u, 0u},
        {0xcbbeu, 2u, 2u, 0u}, {0xcbc0u, 1u, 2u, 0u},
        {0xcbc1u, 3u, 4u, 1u}, {0xcbc4u, 2u, 3u, 0u},
        {0xcbc6u, 2u, 4u, 2u}, {0xcbc8u, 4u, 5u, 1u},
        {0xcbccu, 1u, 2u, 0u}, {0xcbcdu, 2u, 2u, 0u},
        {0xcbcfu, 2u, 3u, 1u}, {0xcbd1u, 4u, 5u, 1u},
        {0xcbd5u, 2u, 3u, 1u}, {0xcbd7u, 4u, 5u, 1u},
        {0xcbdbu, 2u, 3u, 1u}
    };
    RunCommandTilePhase(cpu, timing, sizeof timing / sizeof timing[0],
        Lufia2BattlePrepareSelectedCommandTile, 0x81cbddu);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_PARTY_COMMAND_TILES)
static const FixedSpanOpcode party_command_begin[] = {
    {0xcc93u, 3u, 3u, 0u},
    {0xcc96u, 4u, 5u, 1u},
    {0xcc9au, 2u, 3u, 1u},
    {0xcc9cu, 4u, 5u, 1u},
    {0xcca0u, 2u, 3u, 1u},
    {0xcca2u, 4u, 5u, 1u},
    {0xcca6u, 2u, 3u, 1u},
    {0xcca8u, 1u, 2u, 0u},
    {0xcca9u, 1u, 2u, 0u},
    {0xccaau, 1u, 2u, 0u},
    {0xccabu, 1u, 4u, 2u},
};

static const FixedSpanOpcode party_command_next[] = {
    {0xccafu, 1u, 5u, 2u},
    {0xccb0u, 3u, 3u, 0u},
    {0xccb3u, 2u, 3u, 0u},
    {0xcc96u, 4u, 5u, 1u},
    {0xcc9au, 2u, 3u, 1u},
    {0xcc9cu, 4u, 5u, 1u},
    {0xcca0u, 2u, 3u, 1u},
    {0xcca2u, 4u, 5u, 1u},
    {0xcca6u, 2u, 3u, 1u},
    {0xcca8u, 1u, 2u, 0u},
    {0xcca9u, 1u, 2u, 0u},
    {0xccaau, 1u, 2u, 0u},
    {0xccabu, 1u, 4u, 2u},
};

static const FixedSpanOpcode party_command_selected[] = {
    {0xccafu, 1u, 5u, 2u},
    {0xccb0u, 3u, 3u, 0u},
    {0xccb3u, 2u, 2u, 0u},
    {0xccb5u, 2u, 3u, 0u},
    {0xccb7u, 2u, 3u, 1u},
    {0xccb9u, 2u, 2u, 0u},
    {0xccbbu, 1u, 2u, 0u},
    {0xccbcu, 3u, 4u, 1u},
    {0xccbfu, 2u, 3u, 0u},
    {0xccc1u, 2u, 4u, 2u},
    {0xccc3u, 4u, 5u, 1u},
    {0xccc7u, 1u, 2u, 0u},
    {0xccc8u, 2u, 2u, 0u},
    {0xcccau, 2u, 3u, 1u},
    {0xccccu, 4u, 5u, 1u},
    {0xccd0u, 2u, 3u, 1u},
    {0xccd2u, 4u, 5u, 1u},
    {0xccd6u, 2u, 3u, 1u},
};

static bool PartyCommandTileClockContextSupported(const CpuState *cpu,
    uint32_t entry, unsigned clock_reserve) {
#if defined(LUFIA2_HAVE_NATIVE_COMMAND_TILE_WINDOWS)
    if (!Lufia2DecompOpcodeWindowReady())
        return false;
#endif
    return !g_interp_bridge_pc_hook &&
        g_snes && g_snes->apu && g_snes->cart && g_snes->cart->rom &&
        g_snes->cart->type == CART_LOROM && g_snes->cart->romSize > 0xbb668u &&
        g_snes->vPos < 262u &&
#if defined(LUFIA2_HAVE_NATIVE_COMMAND_TILE_WINDOWS)
        (CommandTileClockContextSupported(cpu, entry, clock_reserve) ||
         CommandTileWindowSupported(cpu, entry, clock_reserve));
#else
        CommandTileClockContextSupported(cpu, entry, clock_reserve);
#endif
}

void Lufia2BattlePartyCommandTileHook(CpuState *cpu, uint32_t entry) {
    const unsigned count = sizeof party_command_begin / sizeof *party_command_begin;
    if (entry != 0x81cc93u ||
        !PartyCommandTileClockContextSupported(cpu, entry, 368u) ||
        Lufia2DecompFrameSpanBudget(entry, 0x81ccacu,
            Lufia2BattlePartyCommandTileHook) < count)
        return;
    RunCommandTilePhase(cpu, party_command_begin, count,
        Lufia2BattlePreparePartyCommandTile, 0x81ccacu);
}

void Lufia2BattleContinuePartyCommandTilesHook(CpuState *cpu, uint32_t entry) {
    if (entry != 0x81ccafu ||
        !PartyCommandTileClockContextSupported(cpu, entry, 540u))
        return;
    const unsigned slot = cpu->ram[cpu->S + 1u] |
        (unsigned)cpu->ram[cpu->S + 2u] << 8;
    if (!slot || slot > 15u || slot % 3u ||
        !Lufia2DecompFrameRangeQuiet(0x81cc96u, 0x81ccacu))
        return;
    const bool selected = slot == 15u;
    const FixedSpanOpcode *timing = selected ? party_command_selected : party_command_next;
    const unsigned count = selected
        ? sizeof party_command_selected / sizeof *party_command_selected
        : sizeof party_command_next / sizeof *party_command_next;
    if (Lufia2DecompFrameSpanBudget(entry, 0x81ccd8u,
            Lufia2BattleContinuePartyCommandTilesHook) < count)
        return;
    RunCommandTilePhase(cpu, timing, count,
        Lufia2BattleContinuePartyCommandTiles, selected ? 0x81ccd8u : 0x81ccacu);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_COMMAND_LOOP)
#include "lufia2/battle_command_steps.h"


bool Lufia2BattleCommandLoopHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc == 0x81cbb2u && hook == Lufia2BattleCommandLoopHook;
}

void Lufia2BattleCommandLoopHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2BattleCommandLoopHookOwned(entry, Lufia2BattleCommandLoopHook) ||
        cpu != &g_cpu || cpu->PB != 0x81u || cpu->x_flag ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - 160u ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, 160u, 0x1ffcu, true, false) ||
        !Lufia2DecompFrameRangeAllows(entry, 0x81cbb8u, Lufia2BattleCommandLoopHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, 0x81cbb8u,
            Lufia2BattleCommandLoopHook) < LUFIA2_BATTLE_COMMAND_LOOP_OPCODES)
        return;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= 1364u || (current && current != cpu->master_cycles))
        return;
    const uint64_t start = cpu->master_cycles;
    FixedSpanOpcode timing[LUFIA2_BATTLE_COMMAND_LOOP_OPCODES] = {
        {0xcbb2u, 1u, 5u, 2u}, {0xcbb3u, 3u, 3u, 0u},
        {0xcbb6u, 2u, 2u, 0u}
    };
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u,
        .timing = timing, .count = LUFIA2_BATTLE_COMMAND_LOOP_OPCODES};
    const Lufia2Memory memory = {FixedSpanRead, NULL, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleContinueCommandTiles(&memory, &state);
    timing[2].cycles = state.zero ? 2u : 3u;
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
        (result.pc == 0x81cb99u || result.pc == 0x81cbb8u));
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= 160u);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_DISPLAY_STEPS)
#include "lufia2/battle_display_steps.h"


bool Lufia2BattleDisplayBlockHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x859c68u || pc == 0x859cc4u) &&
        hook == Lufia2BattleDisplayBlockHook;
}

bool Lufia2DecompBattleDisplayHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2BattleDisplayBlockHookOwned(pc, hook);
}

static bool BattleDisplayClockSupported(const CpuState *cpu, uint32_t entry) {
    if (!Lufia2BattleDisplayBlockHookOwned(entry, Lufia2BattleDisplayBlockHook) ||
        cpu != &g_cpu || !cpu->ram || cpu->D || cpu->_flag_D ||
        cpu->PB != 0x85u || cpu->DB != 0x7eu || cpu->m_flag || cpu->x_flag ||
        cpu->Y > 90u || cpu->Y % 6u || cpu->S < 0x1f20u || cpu->S > 0x1ff3u ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u && cpu->host_return_valid != 3u) ||
        g_interp_bridge_pc_hook || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - 320u ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, 320u, 0x1ff3u, true, false) ||
        g_snes->cart->romSize <= 0x29cd6u)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

void Lufia2BattleDisplayBlockHook(CpuState *cpu, uint32_t entry) {
    if (!BattleDisplayClockSupported(cpu, entry) ||
        Lufia2DecompFrameSpanBudget(entry, entry + 18u,
            Lufia2BattleDisplayBlockHook) < LUFIA2_BATTLE_DISPLAY_STEP_OPCODES)
        return;
    FixedSpanOpcode timing[LUFIA2_BATTLE_DISPLAY_STEP_OPCODES];
    for (unsigned i = 0u; i < LUFIA2_BATTLE_DISPLAY_STEP_OPCODES; ++i)
        timing[i] = (FixedSpanOpcode){(uint16_t)(entry + i * 3u), 3u,
            i & 1u ? 7u : 3u, i & 1u ? 2u : 0u};
    const uint64_t start = cpu->master_cycles;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x850000u,
        .timing = timing, .count = LUFIA2_BATTLE_DISPLAY_STEP_OPCODES};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleFinishDisplayBlock(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == LUFIA2_BATTLE_DISPLAY_STEP_OPCODES && !clock.remaining);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == entry + 18u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(cpu->master_cycles - start <= 320u);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
