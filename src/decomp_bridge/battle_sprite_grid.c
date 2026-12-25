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

static int RunDirectBattlePartyGridDrawCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return RunSpriteDirectCall(registers, site, opcode, 0x81be54u, true);
}

static int RunDirectBattlePartyGridBlockCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return RunSpriteDirectCall(registers, site, opcode, 0x81be58u, false);
}

static int RunDirectBattlePartyGridExitOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, true, false);
}

static int RunDirectBattleSpriteRefreshReturnOpcode(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, false, true, false);
}

static bool ResumeDirectBattleSpriteRefreshReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t exit_site = 0x00858a95u;
    const uint32_t caller = cpu->ram && cpu->S <= 0x1ffcu ?
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) : 0u;
    if (*pc != exit_site || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || (caller != 0x819e05u && caller != 0x8195abu) ||
        Lufia2DirectSpriteOwnerCrossed(cpu->S + 3u) ||
        !DirectFieldBoundaryReady(cpu, exit_site, 1u, *steps, cap))
        return false;
    Interp816 registers = DirectFieldRegisters(cpu, exit_site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, exit_site, 0x6bu, 1u, &offset))
        return false;
    AdvanceSpriteBoundary(cpu, &registers, pc, exit_site, 0x6bu, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectBattlePartyGridExitOpcode);
    if (caller == 0x8195abu)
        return FinishDirectWait(cpu, *pc, *steps, cap, result);
    static const struct {
        uint32_t site;
        uint16_t operand;
        uint8_t opcode;
        uint8_t length;
        uint8_t cycles;
    } requests[] = {
        {0x00819e06u, 0x00ffu, 0xa9u, 2u, 2u},
        {0x00819e08u, 0x15aeu, 0x8du, 3u, 4u},
        {0x00819e0bu, 0x00ffu, 0xa9u, 2u, 2u},
        {0x00819e0du, 0x12f3u, 0x8fu, 4u, 5u},
    };
    for (unsigned index = 0u; index < sizeof requests / sizeof requests[0]; ++index) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t site = requests[index].site;
        const unsigned length = requests[index].length;
        if (*pc != site || cpu->PB != 0x81u || cpu->DB != 0x81u || !cpu->m_flag ||
            !DirectFieldBoundaryReady(cpu, site, length, *steps, cap))
            return false;
        Interp816 request = DirectFieldRegisters(cpu, site);
        unsigned offset;
        const uint8_t opcode = requests[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&request, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte) {
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)((uint32_t)requests[index].operand >> (8u * (byte - 1u)))))
                return false;
        }
        AdvanceSpriteBoundary(cpu, &request, pc, site, opcode, requests[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    }
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t restore_effect_index = 0x00819e11u;
    if (*pc != restore_effect_index || cpu->PB != 0x81u || cpu->DB != 0x81u ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->S > 0x1ffbu ||
        cpu->ram[cpu->S + 3u] != 0xa6u || cpu->ram[cpu->S + 4u] != 0x8au ||
        Lufia2DirectSpriteOwnerCrossed(cpu->S + 4u) ||
        !DirectFieldBoundaryReady(cpu, restore_effect_index, 1u, *steps, cap))
        return false;
    Interp816 return_regs = DirectFieldRegisters(cpu, restore_effect_index);
    unsigned return_offset;
    if (!Lufia2DecompPlainRomOpcode(&return_regs, restore_effect_index, 0x7au, 1u, &return_offset))
        return false;
    AdvanceSpriteBoundary(cpu, &return_regs, pc, restore_effect_index, 0x7au, 5u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t effect_return = 0x00819e12u;
    if (*pc != effect_return || !DirectFieldBoundaryReady(cpu, effect_return, 1u, *steps, cap))
        return false;
    return_regs = DirectFieldRegisters(cpu, effect_return);
    if (!Lufia2DecompPlainRomOpcode(&return_regs, effect_return, 0x60u, 1u, &return_offset))
        return false;
    AdvanceSpriteBoundary(cpu, &return_regs, pc, effect_return, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, RunDirectBattleSpriteRefreshReturnOpcode);
    return FinishDirectWait(cpu, *pc, *steps, cap, result);
}

bool Lufia2RunBattleTimedTileBlock(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint8_t caller_bank, uint16_t saved_return) {
    static const struct {
        uint32_t site;
        uint8_t opcode;
        uint8_t length;
        uint8_t instructions;
        DirectSpanRunner span;
    } tiles[] = {
        {0x0081be58u, 0x8bu, 24u, 14u, RunBattleTileBlockBoundaries},
        {0x0081be70u, 0xa5u, 9u, 5u, RunBattleTileBlockColumn},
        {0x0081be79u, 0xc2u, 23u, 12u, RunBattleTilePair},
        {0x0081be90u, 0x69u, 21u, 11u, RunBattleTilePairAdvance},
        {0x0081bea5u, 0x85u, 21u, 11u, RunBattleTileBlockRow},
        {0x0081bebau, 0xabu, 2u, 2u, RunBattleTileBlockBoundaries},
    };
    for (;;) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t site = *pc;
        const bool at_entry = site == 0x81be58u;
        if (cpu->PB != 0x81u || cpu->DB != (at_entry ? caller_bank : 0x7eu))
            return false;
        if (at_entry || site == 0x81bebau) {
            const unsigned return_slot = cpu->S + (at_entry ? 1u : 2u);
            if (!cpu->ram || return_slot >= 0x1fffu || Lufia2DirectSpriteOwnerCrossed(return_slot + 1u) ||
                (cpu->ram[return_slot] | (uint16_t)cpu->ram[return_slot + 1u] << 8) != saved_return)
                return false;
        }
        unsigned index = 0u;
        while (index < sizeof tiles / sizeof tiles[0] && site != tiles[index].site)
            ++index;
        if (index == sizeof tiles / sizeof tiles[0] || cap - *steps < tiles[index].instructions ||
            !DirectFieldBoundaryReady(cpu, site, tiles[index].length, *steps, cap) ||
            !RunDirectSpan(cpu, pc, tiles[index].opcode, steps,
                write_epoch, dynamic_epoch, tiles[index].span))
            return false;
    }
}

bool Lufia2ResumeBattlePartyGridRecords(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t party_grid_select = 0x00858d4bu;
    if (*pc != party_grid_select || cpu->PB != 0x85u || cpu->DB != 0x85u ||
        cap - *steps < 8 ||
        !DirectFieldBoundaryReady(cpu, party_grid_select, 16u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xadu, steps, write_epoch, dynamic_epoch,
            RunBattlePartyGridSetup))
        return false;
    const uint32_t slot_check = 0x00858d5bu;
    const uint32_t slot_advance = 0x00858db5u;
    for (unsigned slot = 0u; slot < 6u && *pc == slot_check; ++slot) {
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->PB != 0x85u || cpu->DB != 0x7eu || cap - *steps < 2 ||
            !DirectFieldBoundaryReady(cpu, slot_check, 5u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xb9u, steps, write_epoch, dynamic_epoch,
                RunBattlePartyTilemapSlot))
            return false;
        if (*pc == 0x00858d60u) {
            static const struct {
                uint32_t site;
                uint8_t opcode;
                uint8_t length;
                uint8_t instructions;
                DirectSpanRunner span;
            } record[] = {
                {0x00858d60u, 0x5au, 32u, 17u, RunBattlePartyTilemapRecord},
                {0x00858d80u, 0x8fu, 28u, 12u, RunBattlePartyTilemapMultiply},
                {0x00858d9cu, 0xb9u, 20u, 10u, RunBattlePartyTilemapAttributes},
            };
            for (unsigned index = 0u; index < sizeof record / sizeof record[0]; ++index) {
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                const uint32_t site = record[index].site;
                if (*pc != site || cpu->PB != 0x85u || cpu->DB != 0x7eu ||
                    cap - *steps < record[index].instructions ||
                    !DirectFieldBoundaryReady(cpu, site, record[index].length, *steps, cap) ||
                    !RunDirectSpan(cpu, pc, record[index].opcode, steps,
                        write_epoch, dynamic_epoch, record[index].span))
                    return false;
            }
            if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            const uint32_t draw_call = 0x00858db0u;
            if (*pc != draw_call || cpu->PB != 0x85u || cpu->DB != 0x7eu ||
                !cpu->m_flag || cpu->x_flag || !Lufia2DirectSpriteBounceEnabled())
                return false;
            const DirectFieldCallFlow draw = RunDirectFieldCall(cpu, pc, 0x0081be54u, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattlePartyGridDrawCall);
            if (draw == DIRECT_FIELD_CALL_FINISHED ||
                FinishDirectWait(cpu, *pc, *steps, cap, result))
                return true;
            if (draw == DIRECT_FIELD_CALL_HANDOFF) {
                const uint32_t draw_entry = 0x0081be54u;
                if (draw != DIRECT_FIELD_CALL_HANDOFF || *pc != draw_entry ||
                    cpu->PB != 0x81u || cpu->DB != 0x7eu)
                    return false;
                const DirectFieldCallFlow block = RunDirectFieldCall(cpu, pc, 0x0081be58u, 2u,
                    steps, cap, write_epoch, dynamic_epoch, result, RunDirectBattlePartyGridBlockCall);
                if (block == DIRECT_FIELD_CALL_FINISHED ||
                    FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
                const bool timed_block = block == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x0081be58u;
                if (timed_block &&
                    Lufia2RunBattleTimedTileBlock(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                        result, 0x7eu, 0xbe56u))
                    return true;
                const uint32_t tile_block_return = 0x0081be57u;
                if ((!timed_block && block != DIRECT_FIELD_CALL_NEXT) || *pc != tile_block_return ||
                    cpu->PB != 0x81u || cpu->DB != 0x7eu || Lufia2DirectSpriteOwnerCrossed(cpu->S + 3u) ||
                    !DirectFieldBoundaryReady(cpu, tile_block_return, 1u, *steps, cap) ||
                    !RunDirectSpan(cpu, pc, 0x6bu, steps, write_epoch, dynamic_epoch,
                        RunBattleSpriteTileFar))
                    return false;
                if (FinishDirectWait(cpu, *pc, *steps, cap, result))
                    return true;
            } else if (draw != DIRECT_FIELD_CALL_NEXT || *pc != 0x00858db4u) {
                return false;
            } else {
                cpu->PB = (uint8_t)(*pc >> 16);
            }
            const uint32_t restore_slot_index = 0x00858db4u;
            if (*pc != restore_slot_index || cpu->PB != 0x85u || cpu->DB != 0x7eu ||
                cpu->x_flag || cpu->S > 0x1ffdu || Lufia2DirectSpriteOwnerCrossed(cpu->S + 2u) ||
                !DirectFieldBoundaryReady(cpu, restore_slot_index, 1u, *steps, cap))
                return false;
            Interp816 registers = DirectFieldRegisters(cpu, restore_slot_index);
            unsigned offset;
            if (!Lufia2DecompPlainRomOpcode(&registers, restore_slot_index, 0x7au, 1u, &offset))
                return false;
            AdvanceSpriteBoundary(cpu, &registers, pc, restore_slot_index, 0x7au, 5u,
                steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        }
        if (*pc != slot_advance)
            break;
        if (FinishDirectWait(cpu, *pc, *steps, cap, result))
            return true;
        if (cap - *steps < 8 ||
            !DirectFieldBoundaryReady(cpu, slot_advance, 14u, *steps, cap) ||
            !RunDirectSpan(cpu, pc, 0xc2u, steps, write_epoch, dynamic_epoch,
                RunBattlePartyTilemapSlot))
            return false;
    }

    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t party_grid_return = 0x00858dc3u;
    if (*pc != party_grid_return || cpu->PB != 0x85u ||
        (cpu->DB != 0x85u && cpu->DB != 0x7eu) ||
        cap - *steps < 2 || Lufia2DirectSpriteOwnerCrossed(cpu->S + 4u) ||
        !DirectFieldBoundaryReady(cpu, party_grid_return, 2u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0xabu, steps, write_epoch, dynamic_epoch,
            RunBattleTilemapReturn))
        return false;
    if (FinishDirectWait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t empty_grid_skip = 0x00858a81u;
    if (*pc != empty_grid_skip || cpu->PB != 0x85u || cpu->DB != 0x81u ||
        !DirectFieldBoundaryReady(cpu, empty_grid_skip, 2u, *steps, cap) ||
        !RunDirectSpan(cpu, pc, 0x80u, steps, write_epoch, dynamic_epoch,
            RunBattleSpriteSelection))
        return false;
    return ResumeDirectBattleSpriteRefreshReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
