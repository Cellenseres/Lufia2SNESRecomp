#include "menu_map_reload.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "inventory_span_dispatch.h"
#include "menu_display_opcode.h"
#include "native_rom_control.h"

static bool IsMapReloadSite(uint32_t site, bool from_menu) {
    return (site >= 0x8385dcu && site <= 0x838645u) ||
        (site >= 0x83b5d3u && site <= 0x83b66du) ||
        (site >= 0x80e722u && site <= (from_menu ? 0x80e7deu : 0x80e72fu)) ||
        (site >= 0x80e844u && site <= 0x80e897u) ||
        (site >= 0x8eba81u && site <= 0x8ebae6u) ||
        (site >= 0x83ab61u && site <= 0x83ab7bu) ||
        site == 0x83057du || site == 0x830580u ||
        (site >= 0x80ef8eu && site <= 0x80f058u) ||
        (site >= 0x80f2f3u && site <= 0x80f337u) ||
        (site >= 0x808e9du && site < 0x808eefu) ||
        (from_menu && ((site >= 0x83b007u && site <= 0x83b15du) ||
                      (site >= 0x80e8adu && site <= 0x80e911u)));
}

static bool ReadMenuReloadOpcode(CpuState *cpu, uint32_t site, long steps, long cap,
    Interp816 *registers, uint8_t *opcode) {
    return lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, steps, cap) &&
        lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, registers, opcode) &&
        MenuDisplayOpcodeAllowed(cpu, *opcode, 0x1fffu);
}

static int RunMenuReloadSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (Lufia2DecompIsInventorySpritePc(site)) {
        const int cycles = Lufia2DecompRunInventorySpriteSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    return lufia2_direct_continuation_runtime.run_continuation(registers, cpu, site, dynamic_epoch, write_epoch,
        true, room, steps);
}

bool Lufia2ResumeMenuMapReload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, MapDecompressionContinuation resume_decompression,
    MenuReloadEventTimer resume_event_timer) {
    if (cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    while (!lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site >= 0x808eefu && site <= 0x808f92u)
            return resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (site == 0x80cbaeu) {
            if (resume_event_timer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x83b66bu)
                return false;
            continue;
        }
        const bool menu_exit = site == 0x8283b4u || site == 0x82a46cu ||
            (site >= 0x829a99u && site <= 0x829aa2u) ||
            (site >= 0x868dbbu && site <= 0x868dd6u) ||
            (site >= 0x8eb015u && site <= 0x8eb019u);
        const bool reload = IsMapReloadSite(site, true);
        Interp816 registers;
        uint8_t opcode;
        if ((!menu_exit && !reload) || !ReadMenuReloadOpcode(cpu, site, *steps, cap, &registers, &opcode))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunMenuReloadSpan);
    }
    return true;
}

bool Lufia2ResumeSelectFieldReload(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, MapDecompressionContinuation resume_decompression,
    MenuReloadEventTimer resume_event_timer) {
    if (!cpu->ram || *pc != 0x868296u || cpu->S != 0x1fe9u ||
        cpu->PB != 0x86u || cpu->DB != 0x7eu || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1feau] != 0xe9u || cpu->ram[0x1febu] != 0x81u)
        return false;
    while (!lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x86802eu || site == 0x80bbceu) {
            const uint32_t target = site == 0x86802eu ? 0x868dbbu : 0x8385dcu;
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            cpu->PB = (uint8_t)(*pc >> 16);
            continue;
        }
        if (site >= 0x808eefu && site <= 0x808f92u)
            return resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (site == 0x80cbaeu && resume_event_timer) {
            if (resume_event_timer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x83b66bu)
                return false;
            continue;
        }
        const bool menu_exit = (site >= 0x868296u && site <= 0x868297u) ||
            (site >= 0x8681eau && site <= 0x8681fau) || site == 0x868032u ||
            (site >= 0x80bbb9u && site < 0x80bbceu);
        const bool reload = IsMapReloadSite(site, false);
        Interp816 registers;
        uint8_t opcode;
        if ((!menu_exit && !reload) || !ReadMenuReloadOpcode(cpu, site, *steps, cap, &registers, &opcode))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, menu_exit ? NULL : RunMenuReloadSpan);
    }
    return true;
}
#endif
