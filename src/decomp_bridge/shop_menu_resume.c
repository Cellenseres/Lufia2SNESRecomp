#include "shop_menu_resume.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "native_rom_control.h"

static bool RunShopScalar(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, bool returning, bool near_call) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    Interp816 registers;
    uint8_t opcode;
    if (!timing->read_accounted_opcode(cpu, *pc, &registers, &opcode) ||
        (opcode == 0x60u) != returning || (opcode == 0x20u && !near_call) ||
        opcode == 0x22u || opcode == 0xfcu || opcode == 0x6bu || opcode == 0x40u)
        return false;
    timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
    return true;
}

bool Lufia2ResumeShopQuantity(ShopMenuWait resume_wait, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!cpu->ram || *pc != 0x82faf4u || cpu->S != 0x1fefu || cpu->PB != 0x82u ||
        cpu->DB != 0x87u || cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ff0u] != 0xd4u || cpu->ram[0x1ff1u] != 0xe3u ||
        cpu->ram[0x1ff2u] != 0xf0u || cpu->ram[0x1ff3u] != 0xdau)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target;
        unsigned frame_size = 2u;
        switch (site) {
        case 0x82e3ccu: target = 0x82fb1fu; frame_size = 3u; break;
        case 0x82e3d2u: target = 0x82faf4u; break;
        case 0x82e42fu: target = 0x828c85u; break;
        case 0x82daf1u: target = 0x82dc69u; break;
        case 0x82daaau: target = 0x828704u; break;
        case 0x82daafu: target = 0x828b08u; break;
        default: target = 0u; break;
        }
        if (target) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
            if (resume_wait && child == DIRECT_FIELD_CALL_HANDOFF && site == 0x82daaau && *pc == 0x868b48u &&
                cpu->S == 0x1fe5u && cpu->ram[0x1fe6u] == 0x6eu && cpu->ram[0x1fe7u] == 0x8bu)
                return resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_DECLINED || site != 0x82e3d2u)
                return false;
        }
        const bool returning = site == 0x82fb01u || site == 0x82fb03u ||
            site == 0x82e432u || site == 0x82daf4u;
        const bool within_list = (site >= 0x82faf4u && site < 0x82fb04u) ||
            (site >= 0x82e3c5u && site < 0x82e432u) || (site >= 0x82daaau && site < 0x82dab2u);
        if ((!within_list && !returning) || (returning && (cpu->S > 0x1ffdu ||
             timing->owner_crossed(cpu->S + 2u))) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        if (!RunShopScalar(cpu, pc, steps, cap, write_epoch, dynamic_epoch, returning, site == 0x82e3d2u))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

bool Lufia2ResumeShopChoice(ShopMenuWait resume_wait, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (!cpu->ram || *pc != 0x82db35u || cpu->S != 0x1ff3u || cpu->DB != 0x87u ||
        (uint8_t)cpu->A != 1u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff4u) != 0xf7db02u)
        return false;
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target;
        switch (site) {
        case 0x82db32u: target = 0x828b08u; break;
        case 0x82db6fu: target = 0x82dc10u; break;
        case 0x82dbedu: target = 0x828c43u; break;
        default: target = 0u; break;
        }
        if (target) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (resume_wait && child == DIRECT_FIELD_CALL_HANDOFF && site == 0x82db32u && *pc == 0x868b48u &&
                cpu->S == 0x1fe7u && cpu->ram[0x1fe8u] == 0x6eu && cpu->ram[0x1fe9u] == 0x8bu &&
                Lufia2DecompStackLongReturn(cpu->ram + 0x1fefu) == 0x828b3fu)
                return resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        if (((site < 0x82db35u || site > 0x82db75u) && (site < 0x82dbf0u || site >= 0x82dc10u)) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        if (!RunShopScalar(cpu, pc, steps, cap, write_epoch, dynamic_epoch, false, false))
            return false;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

#endif
