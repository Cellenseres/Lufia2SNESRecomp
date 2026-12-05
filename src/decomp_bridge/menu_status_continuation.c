#include "menu_status_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "frame_return_host.h"
#include "inventory_span_dispatch.h"
#include "menu_display_opcode.h"
#include "menu_frame_continuation.h"

static int RunDirectStatusLayerSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    if (site >= 0x808878u && site <= 0x808e15u) {
        const int cycles = Lufia2RunMenuWindowStringBatch(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    if (Lufia2DecompIsInventorySpritePc(site)) {
        const int cycles = Lufia2DecompRunInventorySpriteSpan(registers, cpu, site, opcode,
            dynamic_epoch, write_epoch, room, steps);
        if (cycles)
            return cycles;
    }
    return lufia2_direct_continuation_runtime.run_continuation(registers, cpu, site, dynamic_epoch, write_epoch,
        true, room, steps);
}

bool Lufia2ResumeMenuStatusLayer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const MenuStatusHost *host) {
    if (cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    while (!lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        const bool portrait = site == 0x8283b4u || (site >= 0x82b7d8u && site <= 0x82b7e4u) ||
            (site >= 0x829f0cu && site < 0x829f6fu) ||
            (site >= 0x829214u && site < 0x82922du) ||
            (site >= 0x868d47u && site < 0x868dbbu);
        const bool status = (site >= 0x82a318u && site < 0x82a432u) ||
            (site >= 0x828028u && site < 0x828044u) ||
            (site >= 0x829971u && site < 0x82999bu) ||
            (site >= 0x82f703u && site < 0x82f9f0u) ||
            (site >= 0x81f194u && site <= 0x81f2e6u) ||
            (site >= 0x8294c0u && site <= 0x82950du);
        const bool text = site >= 0x808878u && site <= 0x808e15u;
        bool (*owns_hook)(uint32_t, InterpPreOpcodeHook) = NULL;
        if (site == 0x81f194u || site == 0x81f19du)
            owns_hook = host->item_hook;
        if (site == 0x82a3b4u || site == 0x82a3f0u)
            owns_hook = host->equipment_hook;
        if (site == 0x82803du)
            owns_hook = host->palette_hook;
        if ((!portrait && !status && !text) ||
            !host->boundary_ready(cpu, site, 1u, *steps, cap, owns_hook))
            return false;
        if (site == 0x82803du && host->palette_hook && host->has_hook(site, host->palette_hook))
            host->correct_palette_sound(cpu, site);
        if (owns_hook == host->item_hook &&
            lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook))
            continue;
        if (site == 0x808922u && lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch,
                dynamic_epoch, host->number_hook))
            continue;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            !MenuDisplayOpcodeAllowed(cpu, opcode, 0x1fffu))
            return false;
        if (owns_hook == host->equipment_hook &&
            host->has_hook(site, host->equipment_hook)) {
            if (*steps < 0 || cap - *steps < 16 || *lufia2_frame_return_host.continuous_read_epoch > UINT64_MAX - 16u)
                return false;
            if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->equipment_hook))
                continue;
            registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
            registers.write_word = host->write_word;
        }
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, RunDirectStatusLayerSpan);
    }
    return true;
}
#endif
