#include "menu_counter_caller.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "palette_counter_continuation.h"

bool Lufia2SaveEraseFadeCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || stack < 0x1fedu || stack > 0x1ff2u)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    const uint16_t caller = saved[0] | (uint16_t)saved[1] << 8;
    const uint16_t parent = saved[2] | (uint16_t)saved[3] << 8;
    const uint16_t root = saved[4] | (uint16_t)saved[5] << 8;
    if (stack == 0x1fedu && caller == 0xeb42u)
        return cpu->DB == 0x87u || (cpu->DB == 0x8bu && parent == 0xe994u);
    if (cpu->DB != 0x83u)
        return false;
    return (stack == 0x1ff1u && caller == 0xeb42u && parent == 0xe8bfu && root == 0xe874u) ||
           (stack == 0x1ff2u && caller == 0xeab4u && parent == 0xea37u && root == 0xe95bu);
}

bool Lufia2SaveSelectionUploadCaller(const CpuState *cpu, uint16_t stack) {
    const bool field_save = stack == 0x1fefu && cpu->DB == 0x83u;
    if (!cpu->ram || !(field_save || (stack == 0x1ff4u && cpu->DB == 0x83u) ||
                       (stack == 0x1fedu && cpu->DB == 0x87u)))
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    if (field_save && (Lufia2DecompStackLongReturn(saved + 8u) != 0x838393u ||
        saved[11] != 0x9du || saved[12] != 0x82u))
        return false;
    const uint32_t upload_return = Lufia2DecompStackLongReturn(saved);
    const uint32_t menu_return = Lufia2DecompStackLongReturn(saved + 3u);
    const uint16_t title_return = saved[6] | (uint16_t)saved[7] << 8;
    return title_return == (field_save ? 0xe863u : stack == 0x1ff4u ? 0xe75fu : 0xe78fu) &&
        (((upload_return == 0x868ec6u || upload_return == 0x868eefu) &&
          menu_return == 0x82e8f1u) ||
         (upload_return == 0x868f43u && menu_return == 0x82e8f5u) ||
         (upload_return == 0x868f6du && menu_return == 0x82e8f9u));
}

bool Lufia2EquipmentLayerCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || cpu->DB != 0x83u || stack != 0x1ff0u)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    return saved[0] == 0x4cu && saved[1] == 0xb8u &&
        saved[2] == 0xe3u && saved[3] == 0xb7u &&
        saved[4] == 0xb3u && saved[5] == 0xa4u &&
        saved[6] == 0x98u && saved[7] == 0x9au &&
        Lufia2DecompStackLongReturn(saved + 8u) == 0x8eb014u;
}

static bool ResumeDirectEquipmentLayerReturn(const MenuCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = host->timing;
    if (cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        timing->owner_crossed(cpu->S + 2u) || !timing->boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = timing->make_registers(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    timing->run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x82b84du || !timing->boundary_ready(cpu, *pc, 3u, *steps, cap))
        return false;
    registers = timing->make_registers(cpu, *pc);
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, *pc, 0x20u, 3u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xe0u) || Lufia2CodeByteDiffers(cart, offset + 2u, 0x9au) ||
        BoundarySkipsInstruction(&registers))
        return false;
    timing->run_accounted_span(cpu, &registers, pc, 0x20u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return *pc == 0x829ae0u &&
        host->counter_child(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2MenuMapReloadCaller(const CpuState *cpu, uint16_t stack) {
    return cpu->ram && cpu->DB == 0x83u && stack == 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0x6bu && cpu->ram[0x1ff6u] == 0xa4u &&
        cpu->ram[0x1ff7u] == 0x98u && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

bool Lufia2StatusLayerCaller(const CpuState *cpu, uint16_t stack) {
    return cpu->ram && cpu->DB == 0x83u && stack == 0x1ff2u &&
        cpu->ram[0x1ff3u] == 0xd7u && cpu->ram[0x1ff4u] == 0xb7u &&
        cpu->ram[0x1ff5u] == 0xb3u && cpu->ram[0x1ff6u] == 0xa4u &&
        cpu->ram[0x1ff7u] == 0x98u && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}


bool Lufia2ResumeMenuCounterCaller(const MenuCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = host->timing;
    if (host->palette_panel && (*pc == 0x82810bu ||
            (*pc == 0x828068u && cpu->S == 0x1feeu && cpu->DB == 0x83u)))
        return host->palette_panel(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (*pc == 0x8280a4u && cpu->ram && cpu->PB == 0x82u && cpu->DB == 0x83u &&
        cpu->S == 0x1ff6u && cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        cpu->ram[0x1ff7u] == 0x8eu && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u)
        return host->counter_child(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result);
    const bool palette_caller = *pc == 0x828068u && cpu->DB == 0x83u && cpu->S == 0x1ff2u;
    const bool primary_palette = palette_caller && cpu->ram && Lufia2PaletteCounterCaller(cpu) &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u) == 0x829a65u;
    if (palette_caller && !primary_palette)
        return host->palette_caller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    if (host->map_reload && *pc == 0x8283b4u) {
        if (host->status_layer && Lufia2StatusLayerCaller(cpu, cpu->S))
            return host->status_layer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (Lufia2MenuMapReloadCaller(cpu, cpu->S))
            return host->map_reload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (Lufia2EquipmentLayerCaller(cpu, cpu->S))
            return ResumeDirectEquipmentLayerReturn(host, cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        return host->save_layer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
               host->name_layer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    }
    if (host->name_field && *pc == 0x82e8c6u)
        return host->name_field(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    const bool save_selection = *pc == 0x828068u && Lufia2SaveSelectionUploadCaller(cpu, cpu->S);
    const bool field_save_selection = save_selection && cpu->S == 0x1fefu;
    const bool erase_fade = *pc == 0x82f00cu && Lufia2SaveEraseFadeCaller(cpu, cpu->S);
    if (!cpu->ram || (cpu->DB != 0x87u && !save_selection && !erase_fade && !primary_palette) || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D)
        return false;
    const bool nested_menu = *pc == 0x828068u && cpu->S == 0x1fedu &&
        (Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868ec6u ||
         Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868eefu ||
         Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x868f43u);
    bool select_graphics = false;
    if (*pc == 0x828068u && cpu->S == 0x1fe9u) {
        const uint32_t saved_return = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
        select_graphics = saved_return == 0x868103u || saved_return == 0x86812cu || saved_return == 0x868155u;
    }
    if (!nested_menu && !erase_fade && !select_graphics && !save_selection && !primary_palette &&
        ((*pc != 0x828068u && *pc != 0x8280a4u) || cpu->S != 0x1ff1u))
        return false;
    for (;;) {
        const uint32_t site = *pc;
        if (site == 0x829a66u && primary_palette)
            return host->palette_caller(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        uint32_t target = 0u;
        uint8_t call_frame = 3u;
        switch (site) {
        case 0x868025u: case 0x868028u: case 0x86802bu:
            if (select_graphics) {
                target = site == 0x868025u ? 0x868157u :
                    site == 0x868028u ? 0x86817au : 0x8681d0u;
                call_frame = 2u;
            }
            break;
        case 0x86802eu:
            if (select_graphics)
                target = 0x868dbbu;
            break;
        case 0x868112u: case 0x86813bu:
            if (select_graphics)
                target = 0x808e9du;
            break;
        case 0x868129u: case 0x868152u:
            if (select_graphics)
                target = 0x828044u;
            break;
        case 0x868ed5u: target = 0x808e9du; break;
        case 0x82f009u:
            if (erase_fade) { target = 0x8293c2u; call_frame = 2u; }
            break;
        case 0x82f011u:
            if (erase_fade) { target = 0x82838fu; call_frame = 2u; }
            break;
        case 0x868eecu: target = 0x828044u; break;
        case 0x82e8f2u: if (save_selection) target = 0x868f1bu; break;
        case 0x82e8f6u: if (save_selection) target = 0x868f45u; break;
        case 0x82e8fau: if (save_selection) target = 0x8690c0u; break;
        case 0x82e8feu: if (save_selection) target = 0x8690e6u; break;
        case 0x82e902u: if (save_selection) target = 0x8690f9u; break;
        case 0x82e90au: if (save_selection) { target = 0x8289a4u; call_frame = 2u; } break;
        case 0x82e90du: if (save_selection) target = 0x868e79u; break;
        case 0x82e760u: if (save_selection) target = 0x8ee6eau; break;
        case 0x82e76au: if (save_selection) { target = 0x828069u; call_frame = 2u; } break;
        case 0x82e796u: if (save_selection) { target = 0x828069u; call_frame = 2u; } break;
        case 0x82e86au: if (field_save_selection) { target = 0x828069u; call_frame = 2u; } break;
        case 0x82e872u: if (field_save_selection) { target = 0x82e8b2u; call_frame = 2u; } break;
        case 0x82d6c2u: target = 0x868f1bu; break;
        case 0x82d6c6u: target = 0x868f45u; break;
        case 0x82d6cau: target = 0x868f6fu; break;
        case 0x82d6ceu: target = 0x8690c0u; break;
        case 0x82d6d2u: target = 0x8690e6u; break;
        case 0x82d6d6u: target = 0x8690f9u; break;
        case 0x82d6dau: target = 0x86911fu; break;
        case 0x82d6ebu: target = 0x8293cfu; call_frame = 2u; break;
        case 0x82d6eeu: target = 0x8289a4u; call_frame = 2u; break;
        case 0x82d6f1u: target = 0x868e79u; break;
        case 0x82d6f5u: target = 0x82da8fu; call_frame = 2u; break;
        case 0x82d71du: target = 0x8299f3u; call_frame = 2u; break;
        case 0x82daa1u: target = 0x82d721u; call_frame = 2u; break;
        case 0x82daa4u: target = 0x82d749u; call_frame = 2u; break;
        case 0x82daa7u: target = 0x82dad8u; call_frame = 2u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, call_frame,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x868ed5u && primary_palette) {
                if (host->counter_child(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x868ed9u)
                    continue;
            }
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x82daa7u && *pc == 0x82faf4u)
                return host->shop_quantity(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, result);
            if (host->menu_wait && child == DIRECT_FIELD_CALL_HANDOFF && select_graphics &&
                (*pc == 0x868b4cu || *pc == 0x868b4eu))
                return host->menu_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child == DIRECT_FIELD_CALL_HANDOFF && site == 0x82f009u) {
                while (*pc >= 0x8293c2u && *pc <= 0x8293c6u) {
                    if (host->save_wait_hook && *pc <= 0x8293c4u && timing->run_hook(cpu, pc, steps, write_epoch,
                            dynamic_epoch, host->save_wait_hook)) {
                        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                            return true;
                        continue;
                    }
                    if (*pc != 0x8293c6u || !timing->run_hook(cpu, pc, steps, write_epoch,
                            dynamic_epoch, host->world_wait_hook))
                        return false;
                    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                        return true;
                }
            }
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        const bool short_return = site == 0x8280a4u ||
            (site == 0x82e916u && save_selection) ||
            (site == 0x868156u && select_graphics && cpu->S == 0x1fecu &&
             cpu->ram[0x1fedu] == 0x24u && cpu->ram[0x1feeu] == 0x80u) ||
            (site == 0x868032u && select_graphics && cpu->S == 0x1feeu) ||
            (site == 0x82d720u && cpu->S == 0x1ff3u &&
             cpu->ram[0x1ff4u] == 0xa0u && cpu->ram[0x1ff5u] == 0xdau);
        const bool long_return = site == 0x828068u || site == 0x868ef0u ||
            site == 0x868f44u || site == 0x868f6eu || site == 0x868ff5u ||
            (site == 0x82e87au && field_save_selection);
        const bool setup = (site >= 0x868ec7u && site < 0x868ed5u) ||
            (site >= 0x868ed9u && site < 0x868eecu) ||
            (site >= 0x82d6deu && site < 0x82d6ebu) || site == 0x82d71bu ||
            (select_graphics && ((site >= 0x868104u && site < 0x868112u) ||
             (site >= 0x868116u && site < 0x868129u) ||
             (site >= 0x86812du && site < 0x86813bu) ||
             (site >= 0x86813fu && site < 0x868152u)));
        const bool selection_setup = save_selection &&
            ((site >= 0x82e906u && site < 0x82e90au) || (site >= 0x82e911u && site < 0x82e916u) ||
             (site >= 0x82e764u && site < 0x82e76au) || (site >= 0x82e790u && site < 0x82e796u));
        const bool field_selection_setup = field_save_selection &&
            ((site >= 0x82e864u && site < 0x82e86au) || (site >= 0x82e86du && site < 0x82e872u) ||
             (site >= 0x82e875u && site < 0x82e87au));
        const unsigned pulls = long_return ? 3u : short_return ? 2u : 0u;
        const uint8_t fade_opcode = !erase_fade ? 0u :
            site == 0x82f00cu ? 0xadu : site == 0x82f00fu ? 0xd0u : 0u;
        if ((!pulls && !setup && !selection_setup && !field_selection_setup && !fade_opcode) || (pulls && (cpu->S > 0x1fffu - pulls ||
             timing->owner_crossed(cpu->S + pulls))) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (pulls && opcode != (long_return ? 0x6bu : 0x60u)) ||
            (fade_opcode && opcode != fade_opcode) ||
            (!pulls && !fade_opcode && opcode != 0xa9u && opcode != 0x85u &&
                opcode != 0xa2u && opcode != 0x86u &&
             !((selection_setup || field_selection_setup) && (opcode == 0x8du || opcode == 0x8eu))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}
#endif
