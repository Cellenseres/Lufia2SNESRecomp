#include "battle_sprite_continuation.h"

#include <assert.h>
#include <string.h>

#include "native_rom_control.h"
#include "native_span_bus.h"
#include "render_timing_spans.h"
#include "rom_code_guard.h"
#include "sprite_render_spans.h"
#include "sprite_piece_spans.h"
#include "wram_port_spans.h"

static int RunDirectBattleSpriteRebuildCall(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, pc, opcode, 0x858a2fu, true, true, false);
}

static int RunDirectBattleSpriteModeReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, true, false);
}

static bool ResumeDirectBattleSpriteMode(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x858a2fu;
    if (*pc != entry || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || !cpu->ram ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x819e05u)
        return false;
    static const uint8_t signature[] = {0xadu, 0xabu, 0x15u, 0x3au, 0xf0u, 0x37u, 0x3au, 0xf0u, 0x66u, 0x6bu};
    static const uint8_t lengths[] = {3u, 1u, 2u, 1u, 2u, 1u};
    static const uint8_t cycles[] = {4u, 2u, 2u, 2u, 2u, 6u};
    Interp816 registers = DirectFieldRegisters(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, lengths[index], *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        if (opcode == 0x6bu && Lufia2DirectSpriteOwnerCrossed(cpu->S + 3u))
            return false;
        const unsigned clocks = cycles[index] + (opcode == 0xf0u && cpu->_flag_Z);
        registers = DirectFieldRegisters(cpu, site);
        AdvanceSpriteBoundary(cpu, &registers, pc, site, opcode, clocks, steps, write_epoch, dynamic_epoch,
            opcode == 0x6bu ? RunDirectBattleSpriteModeReturn : Lufia2DecompRunNativeRomControl);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}

static int RunDirectBattleSpriteRecordsCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x858b4bu, true, true, false);
}

static int RunDirectBattleSpriteRecordDrawOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return RunSpriteDirectCall(registers, site, opcode, 0x81bd47u, true);
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectBattleSpriteTileLoop(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    static const struct {
        uint16_t address;
        uint8_t opcode;
        uint8_t length;
        uint8_t min_steps;
        DirectSpanRunner run;
    } tiles[] = {
        {0xbd74u, 0xa5u, 32u, 16u, RunBattleSpriteTileRecord},
        {0xbd94u, 0xe6u, 31u, 16u, RunBattleSpriteTileAdvance},
        {0xbdb3u, 0xa5u, 15u, 8u, RunBattleSpriteTileFinish},
        {0xbd70u, 0xa5u, 4u, 2u, RunBattleSpriteTileSetup},
        {0xbdc2u, 0x86u, 6u, 4u, RunBattleSpriteTileFinish},
        {0xbd4au, 0x6bu, 1u, 1u, RunBattleSpriteTileFar},
    };
    for (;;) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t site = *pc;
        if (cpu->PB != 0x81u || site >> 16 != 0x81u ||
            ((site == 0x81bdc2u || site == 0x81bd4au) && Lufia2DirectSpriteOwnerCrossed(cpu->S + 3u)))
            return false;
        unsigned index = 0u;
        while (index < sizeof tiles / sizeof tiles[0] && (uint16_t)site != tiles[index].address)
            ++index;
        if (index == sizeof tiles / sizeof tiles[0] || cap - *steps < tiles[index].min_steps ||
            !DirectFieldBoundaryReady(cpu, site, tiles[index].length, *steps, cap) ||
            !RunDirectSpan(cpu, pc, tiles[index].opcode, steps,
                write_epoch, dynamic_epoch, tiles[index].run))
            return false;
    }
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectBattleSpriteTileDraw(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81bd47u || cpu->PB != 0x81u || cpu->DB ||
        !DirectFieldBoundaryReady(cpu, *pc, 3u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x20u, steps, write_epoch, dynamic_epoch, RunBattleSpriteTileFar))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x81bd4bu || cap - *steps < 25 || !DirectFieldBoundaryReady(cpu, *pc, 41u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch, RunBattleSpriteTileSetup))
        return false;
    return RunDirectBattleSpriteTileLoop(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static int RunDirectBattleSpriteRosterCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x858c27u, true, true, false);
}

static int RunDirectBattleSpriteSingleCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x858bc0u, true, true, false);
}
#endif


static int RunDirectBattlePartyGridCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, 0x00858d2eu, true, true, false);
}

int Lufia2RunBattlePartyGridFill(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first) {
    (void)dynamic_epoch;
    (void)write_epoch;
    /* Match the scheduler's step count after a port fill. */
    *tail_steps = 2;
    return Lufia2RunWramPortFill(registers, cpu, pc, opcode, probe_first);
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
static bool RunDirectSpriteSlotSpan(CpuState *cpu, uint32_t *pc, uint8_t opcode,
    unsigned length, long min_steps, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, DirectSpanRunner runner) {
    return cpu->PB == 0x85u && !cpu->DB && cap - *steps >= min_steps &&
        DirectFieldBoundaryReady(cpu, *pc, length, *steps, cap) &&
        RunDirectSpan(cpu, pc, opcode, steps, write_epoch, dynamic_epoch, runner);
}

static DirectFieldCallFlow RunDirectSpriteSlotDraw(CpuState *cpu, uint32_t *pc, uint32_t target,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (cpu->PB != 0x85u || cpu->DB || !cpu->m_flag || cpu->x_flag || !Lufia2DirectSpriteBounceEnabled())
        return DIRECT_FIELD_CALL_DECLINED;
    const uint32_t return_pc = *pc + 4u;
    const DirectFieldCallFlow flow = RunDirectFieldCall(cpu, pc, target, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattleSpriteRecordDrawOpcode);
    if (flow == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return DIRECT_FIELD_CALL_FINISHED;
    if (flow == DIRECT_FIELD_CALL_HANDOFF) {
        if (RunDirectBattleSpriteTileDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return DIRECT_FIELD_CALL_FINISHED;
    } else if (flow == DIRECT_FIELD_CALL_NEXT && *pc == return_pc) {
        cpu->PB = (uint8_t)(return_pc >> 16);
    } else {
        return DIRECT_FIELD_CALL_DECLINED;
    }
    return *pc == return_pc ? DIRECT_FIELD_CALL_NEXT : DIRECT_FIELD_CALL_DECLINED;
}

static bool RunOccupiedSpriteRosterSlot(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint16_t stack = cpu->S;
    if (*pc != 0x858c40u || cpu->PB != 0x85u || cpu->DB ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        stack < 0x1f00u || stack > 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + stack + 2u) != 0x858a77u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + stack + 5u);
    if (caller != 0x819e05u &&
        (caller != 0x8195abu || Lufia2DecompStackLongReturn(cpu->ram + stack + 8u) != 0xa64f8fu))
        return false;
    if (Lufia2RunDirectInstructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, 0x858c40u, 0x858c76u))
        return true;
    if (*pc != 0x858c76u || cpu->S != stack - 2u)
        return false;
    const DirectFieldCallFlow drawn = RunDirectSpriteSlotDraw(cpu, pc, 0x81bd47u,
        steps, cap, write_epoch, dynamic_epoch, result);
    if (drawn == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != 0x858c7au || cpu->S != stack - 2u)
        return false;
    return Lufia2RunDirectInstructions(cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result, 0x858c7au, 0x858c82u);
}

static const SpriteLoopRuntime sprite_loop_runtime = {
    .finish_wait = FinishDirectWait,
    .owner_crossed = Lufia2DirectSpriteOwnerCrossed,
    .run_span = RunDirectSpriteSlotSpan,
    .draw_slot = RunDirectSpriteSlotDraw,
    .run_occupied_roster_slot = RunOccupiedSpriteRosterSlot,
};
#endif

bool Lufia2ResumeBattleSpriteRecords(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x858a6cu;
    if (*pc != site || cpu->PB != 0x85u || cpu->DB != 0x81u || !cpu->m_flag ||
        cpu->x_flag || !DirectFieldBoundaryReady(cpu, site, 4u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x22u, 4u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x4bu) ||
        Lufia2CodeByteDiffers(cart, offset + 2u, 0x8bu) || Lufia2CodeByteDiffers(cart, offset + 3u, 0x85u))
        return false;
    AdvanceSpriteBoundary(cpu, &registers, pc, site, 0x22u, 8u, steps, write_epoch, dynamic_epoch,
        RunDirectBattleSpriteRecordsCall);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_MENU_BUTTON_SPANS)
    const uint32_t entry = 0x858b4bu;
    if (*pc != entry || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        cap - *steps < 10 || !DirectFieldBoundaryReady(cpu, entry, 18u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch, RunBattleTilemapSetup))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t selection = 0x858b5du;
    if (*pc != selection || cpu->PB != 0x85u || cpu->DB ||
        cap - *steps < 4 || !DirectFieldBoundaryReady(cpu, selection, 10u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch, RunBattleSpriteSelection))
        return false;
    if (Lufia2RunSpriteSlotLoop(&sprite_loop_runtime, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    const uint32_t single = 0x858a70u;
    if (*pc != single || cpu->PB != 0x85u || cpu->DB != 0x81u || !cpu->m_flag ||
        cpu->x_flag || !DirectFieldBoundaryReady(cpu, single, 4u, *steps, cap))
        return false;
    Interp816 single_registers = DirectFieldRegisters(cpu, single);
    Interp816 called = single_registers;
    called.sp -= 3u;
    called.pc = 0x8bc0u;
    if (!Lufia2DecompNeedsTimedCall(single, 0x858bc0u, &called))
        return false;
    unsigned single_offset;
    const Cart *single_cart = Lufia2DecompPlainRomOpcode(&single_registers, single, 0x22u, 4u, &single_offset);
    if (!single_cart || Lufia2CodeByteDiffers(single_cart, single_offset + 1u, 0xc0u) ||
        Lufia2CodeByteDiffers(single_cart, single_offset + 2u, 0x8bu) || Lufia2CodeByteDiffers(single_cart, single_offset + 3u, 0x85u))
        return false;
    AdvanceSpriteBoundary(cpu, &single_registers, pc, single, 0x22u, 8u, steps, write_epoch, dynamic_epoch,
        RunDirectBattleSpriteSingleCall);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t setup = 0x858bc0u;
    if (*pc != setup || cpu->PB != 0x85u || cpu->DB != 0x81u || cap - *steps < 7 ||
        !DirectFieldBoundaryReady(cpu, setup, 13u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapSetup))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t select = 0x858bcdu;
    if (*pc != select || cpu->PB != 0x85u || cpu->DB || cap - *steps < 4 ||
        !DirectFieldBoundaryReady(cpu, select, 10u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattleSingleSpriteStart))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t layout_entry = 0x858bd7u;
    if (*pc != layout_entry || cpu->PB != 0x85u || cpu->DB || cap - *steps < 16 ||
        !DirectFieldBoundaryReady(cpu, layout_entry, 32u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x7bu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapLayout))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t style = 0x858bf7u;
    if (*pc != style || cpu->PB != 0x85u || cpu->DB || cap - *steps < 12 ||
        !DirectFieldBoundaryReady(cpu, style, 27u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapFixedStyle))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t tile_select = 0x858c12u;
    if (*pc != tile_select || cpu->PB != 0x85u || cpu->DB || cap - *steps < 3 ||
        !DirectFieldBoundaryReady(cpu, tile_select, 6u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xa5u, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapSelect))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t tile_call = 0x858c18u;
    if (*pc != tile_call || cpu->PB != 0x85u || cpu->DB ||
        !cpu->m_flag || cpu->x_flag || !Lufia2DirectSpriteBounceEnabled())
        return false;
    const DirectFieldCallFlow single_draw = RunDirectFieldCall(cpu, pc, 0x81bd47u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattleSpriteRecordDrawOpcode);
    if (single_draw == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (single_draw == DIRECT_FIELD_CALL_HANDOFF) {
        if (RunDirectBattleSpriteTileDraw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    } else if (single_draw != DIRECT_FIELD_CALL_NEXT || *pc != 0x858c1cu) {
        return false;
    } else {
        cpu->PB = (uint8_t)(*pc >> 16);
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t skip = 0x858c1cu;
    if (*pc != skip || cpu->PB != 0x85u || cpu->DB ||
        !DirectFieldBoundaryReady(cpu, skip, 2u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x80u, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapSelect))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t publish_entry = 0x858c22u;
    if (*pc != publish_entry || cpu->PB != 0x85u || cpu->DB || cap - *steps < 3 ||
        Lufia2DirectSpriteOwnerCrossed(cpu->S + 4u) ||
        !DirectFieldBoundaryReady(cpu, publish_entry, 5u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8du, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapReturn))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t roster_call = 0x858a74u;
    if (*pc != roster_call || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || !Lufia2DirectSpriteBounceEnabled())
        return false;
    const DirectFieldCallFlow roster = RunDirectFieldCall(cpu, pc, 0x858c27u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattleSpriteRosterCall);
    if (roster == DIRECT_FIELD_CALL_FINISHED || FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t roster_setup = 0x858c27u;
    if (roster != DIRECT_FIELD_CALL_HANDOFF || *pc != roster_setup || cpu->PB != 0x85u ||
        cpu->DB != 0x81u || cap - *steps < 10 ||
        !DirectFieldBoundaryReady(cpu, roster_setup, 20u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapSetup))
        return false;
    if (Lufia2RunSpriteRosterLoop(&sprite_loop_runtime, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    const uint32_t frame_select = 0x00858a78u;
    if (*pc != frame_select || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        cap - *steps < 2 ||
        !DirectFieldBoundaryReady(cpu, frame_select, 5u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattleSpriteSelection))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t party_grid_call = 0x00858a7du;
    if (*pc != party_grid_call || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || !Lufia2DirectSpriteBounceEnabled())
        return false;
    const DirectFieldCallFlow party_grid = RunDirectFieldCall(cpu, pc, 0x00858d2eu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattlePartyGridCall);
    if (party_grid == DIRECT_FIELD_CALL_FINISHED ||
        FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t party_grid_setup = 0x00858d2eu;
    if (party_grid != DIRECT_FIELD_CALL_HANDOFF || *pc != party_grid_setup ||
        cpu->PB != 0x85u || cpu->DB != 0x81u || cap - *steps < 9 ||
        !DirectFieldBoundaryReady(cpu, party_grid_setup, 20u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x8bu, steps, write_epoch, dynamic_epoch,
            RunBattlePartyGridSetup))
        return false;
    const uint32_t party_grid_fill = 0x00858d42u;
    while (*pc == party_grid_fill) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (!DirectFieldBoundaryReady(cpu, party_grid_fill, 9u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0x9cu, steps, write_epoch, dynamic_epoch,
                Lufia2RunBattlePartyGridFill))
            return false;
    }
    return Lufia2ResumeBattlePartyGridRecords(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
#else
    return false;
#endif
}

bool Lufia2ResumeBattleSpriteRebuild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x819df6u || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || !cpu->ram ||
        cpu->S < 0x1f03u || cpu->S > 0x1ffcu ||
        cpu->ram[cpu->S + 1u] != 0xa6u || cpu->ram[cpu->S + 2u] != 0x8au)
        return false;
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } rebuild[] = {
        {0x819df6u, 0xc3u, 0xa7u, 2u, 6u},
        {0x819df8u, 0x20u, 0xc2u, 2u, 3u},
        {0x819dfau, 0xc3u, 0xe6u, 2u, 7u},
        {0x819dfcu, 0x20u, 0xe2u, 2u, 3u},
        {0x819dfeu, 0x00u, 0x5au, 1u, 4u},
        {0x819dffu, 0x15abu, 0x8du, 3u, 4u},
    };
    for (unsigned index = 0u; index < sizeof rebuild / sizeof rebuild[0]; ++index) {
        const uint32_t site = rebuild[index].site;
        const unsigned length = rebuild[index].length;
        if (*pc != site || !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, rebuild[index].opcode, length, &offset);
        if (!cart)
            return false;
        if (index == 0u) {
            const uint32_t address = (uint32_t)cpu->ram[0xc5u] << 16 |
                (uint16_t)cpu->ram[0xc4u] << 8 | cpu->ram[0xc3u];
            if (!Lufia2DecompIsLoRomDataByte(cart, address))
                return false;
        }
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(rebuild[index].operand >> (8u * (byte - 1u)))))
                return false;
        AdvanceSpriteBoundary(cpu, &registers, pc, site, rebuild[index].opcode, rebuild[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
    }
    const uint32_t call = 0x819e02u;
    if (*pc != call || !DirectFieldBoundaryReady(cpu, call, 4u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, call);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, call, 0x22u, 4u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x2fu) ||
        Lufia2CodeByteDiffers(cart, offset + 2u, 0x8au) || Lufia2CodeByteDiffers(cart, offset + 3u, 0x85u))
        return false;
    AdvanceSpriteBoundary(cpu, &registers, pc, call, 0x22u, 8u, steps, write_epoch, dynamic_epoch,
        RunDirectBattleSpriteRebuildCall);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    if (ResumeDirectBattleSpriteMode(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    return Lufia2ResumeBattleSpriteRecords(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
