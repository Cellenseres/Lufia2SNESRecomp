#include "field_player_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_item_notice_frame.h"
#include "boundary_opcode.h"
#include "direct_rom_tail.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#if defined(LUFIA2_HAVE_DIRECT_PLAYER_SLOT_CONTINUATION)
bool Lufia2ResumeFieldPlayerTerrainActor(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const bool indexed_call = *pc == 0x83dccdu;
    const bool wide_accumulator = !cpu->m_flag;
    if ((!indexed_call && *pc != 0x83ddcau && *pc != 0x83dde9u) || !cpu->ram || cpu->S != 0x1ff9u ||
        cpu->PB != 0x83u || cpu->DB != 0x91u || wide_accumulator != indexed_call || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ffau] != 0x83u ||
        cpu->ram[0x1ffbu] != 0xceu || cpu->ram[0x1ffcu] != 0xbbu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838080u)
        return false;

    static const uint16_t movement_handlers[] = {0xdd24u, 0xdd32u, 0xdd20u, 0xdd36u};
    static const struct { uint32_t start, end; } regions[] = {
        {0x83d5c3u, 0x83d5e0u}, {0x83d5fdu, 0x83d60fu},
        {0x83da71u, 0x83da9au}, {0x83dde9u, 0x83de11u},
        {0x83f9b6u, 0x83f9d0u}, {0x83fa12u, 0x83fa3fu},
        {0x83d9c6u, 0x83dab3u}, {0x83dc45u, 0x83dd44u},
        {0x83ddcau, 0x83ddd0u}, {0x83fb12u, 0x83fb28u},
    };
    for (;;) {
        const uint32_t site = *pc;
        if (site == 0x83bbcfu) {
            if (cpu->S != 0x1ffcu)
                return false;
            const DirectFieldCallFlow actors = lufia2_field_player_continuation_host.run_actor_slots(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
            return actors == DIRECT_FIELD_CALL_FINISHED ||
                lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result) ||
                (actors == DIRECT_FIELD_CALL_NEXT && *pc == 0x838081u &&
                    lufia2_direct_continuation_runtime.run_services(cpu, pc, steps, write_epoch, dynamic_epoch, result));
        }

        uint32_t target = 0u;
        uint8_t frame_size = 2u;
        uint8_t opcode = 0u;
        switch (site) {
        case 0x83ddfbu: target = 0x83fa12u; frame_size = 3u; break;
        case 0x83fa1bu: target = 0x83f9b6u; break;
        case 0x83d5fdu: target = 0x83da8au; break;
        case 0x83d600u: target = 0x83da71u; break;
        case 0x83dc75u: target = 0x83d9c6u; break;
        case 0x83da4du: target = 0x83da5bu; break;
        case 0x83da6au: target = 0x83fb12u; frame_size = 3u; break;
        case 0x83dccdu:
            if (cpu->S != 0x1ff9u || cpu->m_flag || cpu->x_flag || (cpu->X & 1u) ||
                cpu->X / 2u >= sizeof movement_handlers / sizeof *movement_handlers)
                return false;
            opcode = 0xfcu;
            break;
        case 0x83f9cfu: case 0x83fa3eu: case 0x83da99u: case 0x83da89u:
        case 0x83da5au: case 0x83da70u: case 0x83dd43u: case 0x83d60eu: case 0x83fb27u: case 0x83dd31u: {
            const bool long_return = site == 0x83fb27u || site == 0x83fa3eu;
            if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + (long_return ? 3u : 2u)))
                return false;
            const DirectRomStep tail = {site, 0u, long_return ? 0x6bu : 0x60u, 1u, 6u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        default:
            for (unsigned index = 0u; index < sizeof regions / sizeof regions[0]; ++index) {
                if (site < regions[index].start || site >= regions[index].end)
                    continue;
                if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                        result, regions[index].start, regions[index].end))
                    return true;
                break;
            }
            if (*pc == site)
                return false;
            continue;
        }

        if (target) {
            const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (flow == DIRECT_FIELD_CALL_FINISHED)
                return true;
            if (flow != DIRECT_FIELD_CALL_DECLINED) {
                if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                if (*pc == site)
                    return false;
                continue;
            }
            opcode = frame_size == 2u ? 0x20u : 0x22u;
        }
        const unsigned length = frame_size + 1u;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        uint8_t native_opcode;
        if (!cart || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap) ||
            BoundarySkipsInstruction(&registers) ||
            !lufia2_direct_continuation_runtime.find_opcode(cpu, site, &native_opcode) || native_opcode != opcode)
            return false;
        if (target) {
            if (cart->rom[offset + 1u] != (uint8_t)target ||
                cart->rom[offset + 2u] != (uint8_t)(target >> 8) ||
                (frame_size == 3u && cart->rom[offset + 3u] != (uint8_t)(target >> 16)))
                return false;
        } else {
            const unsigned index_address = 0xdd18u + cpu->X;
            const unsigned target_offset = (offset & ~0x7fffu) | (index_address & 0x7fffu);
            const uint16_t handler = movement_handlers[cpu->X / 2u];
            if (cart->rom[offset + 1u] != 0x18u || cart->rom[offset + 2u] != 0xddu ||
                target_offset + 1u >= cart->romSize ||
                cart->rom[target_offset] != (uint8_t)handler || cart->rom[target_offset + 1u] != handler >> 8)
                return false;
        }
        registers.write_word = lufia2_field_player_continuation_host.write_word;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == site)
            return false;
    }
}
#endif

bool Lufia2ResumeFieldPlayerTerrainOffset(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83f9d4u || !cpu->ram || cpu->PB != 0x83u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const bool item_notice = Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fe4u) &&
        cpu->ram[0x1fe5u] == 0x73u && cpu->ram[0x1fe6u] == 0xfbu &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fe7u) == 0x838284u;
    if (!item_notice && Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x838080u)
        return false;
    const bool terrain_script = cpu->S == 0x1ff1u && cpu->DB == 0x91u &&
        cpu->ram[0x1ff2u] == 0x55u && cpu->ram[0x1ff3u] == 0xf7u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff4u) == 0x83f696u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff7u) == 0x83ddc9u;
    const bool object_tiles = cpu->S == 0x1ff0u && cpu->DB == 0x7fu &&
        cpu->ram[0x1ff1u] == 0xd6u && cpu->ram[0x1ff2u] == 0xf8u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff5u) == 0x83f7c8u &&
        cpu->ram[0x1ff8u] == 0xe8u && cpu->ram[0x1ff9u] == 0xddu;
    if (!terrain_script && !object_tiles && !item_notice)
        return false;

    for (;;) {
        const uint32_t site = *pc;
        const uint64_t before = cpu->master_cycles;
        uint32_t target;
        uint8_t frame_size = 2u;
        switch (site) {
        case 0x83f8e1u: target = 0x83f9d9u; break;
        case 0x83f8ffu: case 0x83f919u: target = 0x83f91fu; break;
        case 0x83f7c9u: target = 0x83f933u; break;
        case 0x83f7ccu: target = 0x83f7dfu; break;
        case 0x83f7cfu: target = 0x83f7d4u; frame_size = 3u; break;
        case 0x83f7f2u: target = 0x80e722u; frame_size = 3u; break;
        case 0x83f933u: target = 0x83f611u; break;
        case 0x83f936u: target = 0x838e85u; frame_size = 3u; break;
        case 0x83f9d9u: target = 0x83f9f7u; break;
        case 0x83f760u: case 0x83f77du: target = 0x83f784u; break;
        case 0x83f697u: target = 0x83f933u; break;
        case 0x83f6acu: target = 0x83f6cau; break;
        case 0x83f91eu: case 0x83f932u: case 0x83f7d3u: case 0x83f7f7u:
        case 0x83f7deu: case 0x83f97bu:
        case 0x83f9edu: case 0x83fa11u: case 0x83f783u: case 0x83f6afu: {
            const bool long_return = site == 0x83f783u || site == 0x83f6afu ||
                site == 0x83f91eu || site == 0x83f7deu;
            if (lufia2_direct_continuation_runtime.owner_crossed(cpu->S + (long_return ? 3u : 2u)))
                return false;
            const DirectRomStep tail = {site, 0u, long_return ? 0x6bu : 0x60u, 1u, 6u};
            if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &tail, 1u))
                return true;
            if (cpu->master_cycles == before)
                return false;
            continue;
        }
        default: {
            uint32_t first, end;
            if (site >= 0x83f9d4u && site < 0x83fa12u) {
                first = 0x83f9d4u; end = 0x83fa12u;
            } else if (site >= 0x83f756u && site < 0x83f784u) {
                first = 0x83f756u; end = 0x83f784u;
            } else if (site >= 0x83f697u && site < 0x83f6b0u) {
                first = 0x83f697u; end = 0x83f6b0u;
            } else if (object_tiles && site >= 0x83f8d7u && site < 0x83f97cu) {
                first = 0x83f8d7u; end = 0x83f97cu;
            } else if (object_tiles && site >= 0x83f7c9u && site < 0x83f7f8u) {
                first = 0x83f7c9u; end = 0x83f7f8u;
            } else {
                return false;
            }
            if (lufia2_direct_continuation_runtime.run_instructions(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result, first, end))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        }
        const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED ||
            lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_DECLINED || cpu->master_cycles == before)
            return false;
    }
}

#endif
