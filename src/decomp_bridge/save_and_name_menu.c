#include "save_and_name_menu.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "menu_counter_caller.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

bool Lufia2SaveLayerCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || stack < 0x1febu || stack > 0x1ff6u)
        return false;
    const uint8_t *saved = cpu->ram + stack + 1u;
    const uint16_t caller = saved[0] | (uint16_t)saved[1] << 8;
    const uint16_t parent = saved[2] | (uint16_t)saved[3] << 8;
    if (caller == 0xf013u && Lufia2SaveEraseFadeCaller(cpu, stack + 2u))
        return true;
    if (cpu->DB == 0x83u) {
        const uint16_t root = saved[4] | (uint16_t)saved[5] << 8;
        return (stack == 0x1ff6u && caller == 0xe94cu && parent == 0xe8bfu && root == 0xe775u) ||
               (stack == 0x1ff4u && caller == 0xea0eu && parent == 0xe95bu && root == 0xe8bfu);
    }
    if (cpu->DB != 0x87u)
        return false;
    if (stack == 0x1febu)
        return caller == 0xf013u && parent == 0xeb42u;
    if (stack == 0x1fedu)
        return (caller == 0xeb8fu && parent == 0xe994u) ||
               (caller == 0xecf0u && parent == 0xe96au);
    if (stack == 0x1fefu)
        return caller == 0xe98eu && parent == 0xe8bfu;
    return stack == 0x1ff1u && caller == 0xe8c2u && parent == 0xe7a3u;
}

bool Lufia2ResumeSaveLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const SaveMenuWaits *waits) {
    if (*pc != 0x8283b4u || !Lufia2SaveLayerCaller(cpu, cpu->S) ||
        cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;

    while (!lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (waits->resume_wait && site >= 0x8293c2u && site <= 0x8293cau) {
            if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    site <= 0x8293c4u ? waits->save_hook : waits->world_hook))
                continue;
            return false;
        }
        uint32_t target = 0u;
        uint8_t frame_size = 2u;
        switch (site) {
        case 0x82e8c0u: target = 0x82838fu; break;
        case 0x82e8c3u: target = 0x8293c2u; break;
        case 0x82e94du: target = 0x82f481u; break;
        case 0x82e950u: target = 0x82eef7u; break;
        case 0x82e956u: target = 0x82ef25u; break;
        case 0x82e959u: target = 0x82e9d5u; break;
        case 0x82ea11u: target = 0x829971u; break;
        case 0x82ebf7u: target = 0x82f0a2u; break;
        case 0x82ebfau: target = 0x82f0f6u; break;
        case 0x82ebfdu: target = 0x82f117u; break;
        case 0x82ec02u: target = 0x8293f6u; break;
        case 0x82ec05u: target = 0x828704u; break;
        case 0x82ec0au: target = 0x828b08u; break;
        case 0x82e95fu: case 0x82f024u: target = 0x82e917u; break;
        case 0x82e962u: target = 0x82f139u; break;
        case 0x82e965u: target = 0x828704u; break;
        case 0x82e968u: target = 0x82ecc7u; break;
        case 0x82e98fu: target = 0x82f660u; break;
        case 0x82e992u: target = 0x82eaf4u; break;
        case 0x82eaf4u: target = 0x82f20au; break;
        case 0x82eaf7u: target = 0x82e998u; break;
        case 0x82eafau: target = 0x82f481u; break;
        case 0x82eafdu: target = 0x82eef7u; break;
        case 0x82eb03u: target = 0x82ef25u; break;
        case 0x82eb08u: target = 0x828b08u; break;
        case 0x82f017u: target = 0x829214u; frame_size = 3u; break;
        case 0x82f01eu: target = 0x82922du; frame_size = 3u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_NEXT)
                continue;
            if (child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            if (*pc == 0x8293c2u || *pc == 0x8293c8u || *pc == 0x8293cau || *pc == 0x82eaf4u)
                continue;
            if (waits->resume_wait && *pc == 0x868b48u)
                return waits->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
            return false;
        }
        const bool returning = site == 0x8283b4u || site == 0x82e95cu || site == 0x82e997u ||
            site == 0x82eb90u || site == 0x82ecf2u || site == 0x82f026u;
        const bool title_setup = site == 0x82e953u || site == 0x82ea0fu ||
            (site >= 0x82ea14u && site <= 0x82ea1au) ||
            (site >= 0x82ebf2u && site < 0x82ebf7u) ||
            site == 0x82ec00u || site == 0x82ec08u;
        const bool setup = title_setup || site == 0x82e95du || site == 0x82e96bu || site == 0x82e995u ||
            site == 0x82eb00u || site == 0x82eb06u || site == 0x82ecf1u ||
            site == 0x82f014u || site == 0x82f01bu || site == 0x82f022u;
        if ((!returning && !setup) ||
            (returning && (cpu->S > 0x1ffdu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u))) ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!lufia2_direct_continuation_runtime.read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (returning && opcode != 0x60u) ||
            (setup && !(title_setup && (opcode == 0x64u || opcode == 0xadu ||
                opcode == 0x8du || opcode == 0xaeu ||
                (site == 0x82ea1au && (opcode == 0x4cu || opcode == 0x82u)))) && opcode != 0xa2u && opcode != 0xa9u && opcode != 0x38u &&
             opcode != 0x80u && opcode != 0xb0u))
            return false;
        lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, NULL);
    }
    return true;
}

bool Lufia2ResumeNameEntryLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    SaveMenuContinuation resume_name_counter) {
    if (*pc != 0x8283b4u || !cpu->ram || cpu->S != 0x1ff8u ||
        cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || cpu->ram[0x1ff9u] != 0xc2u ||
        cpu->ram[0x1ffau] != 0xe8u || cpu->ram[0x1ffbu] != 0x75u ||
        cpu->ram[0x1ffcu] != 0xe7u || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 2u) ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    unsigned offset;
    if (BoundarySkipsInstruction(&registers) ||
        !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &offset))
        return false;
    lufia2_direct_continuation_runtime.run_accounted_span(cpu, &registers, pc, 0x60u, steps, cap,
        write_epoch, dynamic_epoch, NULL);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x82e8c3u || cpu->S != 0x1ffau)
        return false;
    const DirectFieldCallFlow frame = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x8293c2u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (frame == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return frame == DIRECT_FIELD_CALL_HANDOFF &&
        resume_name_counter(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif
