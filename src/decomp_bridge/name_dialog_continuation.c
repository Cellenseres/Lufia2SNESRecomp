#include "name_dialog_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "common_cpu_infra.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static bool ResumeNameConfirmation(const NameDialogHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if ((*pc != 0x82eb9fu && *pc != 0x82ebbfu) || !cpu->ram || cpu->PB != 0x82u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !((stack == 0x1ff1u && cpu->DB == 0x83u) ||
          (stack == 0x1fedu && cpu->DB == 0x87u)) ||
        cpu->ram[stack + 1u] != 0x45u || cpu->ram[stack + 2u] != 0xebu ||
        (stack == 0x1ff1u && (cpu->ram[stack + 3u] != 0xbfu || cpu->ram[stack + 4u] != 0xe8u)) ||
        (stack == 0x1fedu && (cpu->ram[stack + 3u] != 0x94u || cpu->ram[stack + 4u] != 0xe9u)))
        return false;
    const long cap = timing->step_cap();
    while (!timing->finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        if (site == 0x868b48u && host->resume_sprite_frame)
            return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (site == 0x868b55u && host->resume_sprite_frame)
            return host->resume_sprite_frame(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        uint32_t target = 0u;
        uint8_t width = 2u;
        switch (site) {
        case 0x82ebb8u: target = 0x82895bu; break;
        case 0x82ebbbu: target = 0x868b55u; width = 3u; break;
        case 0x82eb55u: target = 0x82efc5u; break;
        case 0x82eb5bu: target = 0x8288a0u; break;
        case 0x82eb61u: target = 0x8090c9u; width = 3u; break;
        case 0x82eb74u: target = 0x80953bu; width = 3u; break;
        case 0x82eb7eu: target = 0x829330u; break;
        case 0x8090d3u: target = 0x8eba0du; width = 3u; break;
        case 0x8090d7u: target = 0x85c954u; width = 3u; break;
        case 0x8090dcu: target = 0x809184u; break;
        case 0x85c9afu: case 0x85c9b7u: case 0x85c9bfu: case 0x85c9c7u:
        case 0x85c9cfu: case 0x85c9d7u: case 0x85c9dfu:
            target = 0x85ca22u; break;
        case 0x85c9e7u: target = 0x85cb7bu; break;
        case 0x85ca16u: target = 0x85de6cu; width = 3u; break;
        case 0x85ca22u: target = 0x85cc69u; break;
        case 0x85cac4u: case 0x85cacau: case 0x85cad0u: case 0x85cad6u:
        case 0x85cadcu: case 0x85cae2u: case 0x85cae8u: case 0x85caecu:
            target = 0x85cbd2u; break;
        case 0x809186u: case 0x8090fcu: target = 0x8091d3u; break;
        case 0x809192u: case 0x8091a5u: target = 0x808299u; width = 3u; break;
        case 0x80919bu: target = 0x8082e7u; width = 3u; break;
        case 0x8091b9u: target = 0x8090fcu; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, width,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = (uint8_t)(site >> 16);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            continue;
        }
        const bool name = site >= 0x82eb46u && site <= 0x82ebd0u;
        const bool save_record = (site >= 0x85c954u && site <= 0x85cccdu) ||
            (site >= 0x85de6cu && site <= 0x85de8du);
        const bool save_file = (site >= 0x8090c9u && site <= 0x8090e4u) ||
            (site >= 0x8090fcu && site <= 0x80911bu) ||
            (site >= 0x809184u && site <= 0x8091deu);
        if ((!name && !save_record && !save_file) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        if (site == 0x85c954u && (cpu->S != stack - 12u ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x8090dau))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u))))
            return false;
        const DirectAccountedSpan span = save_record ? host->run_save_buffer : NULL;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, span);
    }
    return true;
}

static bool ResumeAlternateNameMenu(const NameDialogHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    while (cpu->S == stack + 2u) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x82e96bu, 0x82e988u))
            return true;
        const uint32_t site = *pc;
        if (site != 0x82e981u && site != 0x82e984u)
            return false;
        const bool update_frame = site == 0x82e984u;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc,
            update_frame ? 0x868b55u : 0x82895bu, update_frame ? 3u : 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && update_frame && *pc == 0x868b48u)
            return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
        cpu->PB = 0x82u;
    }
    return false;
}

static bool ResumeNameCounterCaller(const NameDialogHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    const bool secondary = *pc == 0x82eb0bu;
    if ((!secondary && *pc != 0x82ecccu) || !cpu->ram ||
        cpu->PB != 0x82u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !((stack == 0x1fefu && cpu->DB == 0x87u) ||
          (secondary && stack == 0x1ff3u && cpu->DB == 0x83u)))
        return false;
    const uint16_t caller = cpu->ram[stack + 1u] | (uint16_t)cpu->ram[stack + 2u] << 8;
    if (caller != (secondary ? (stack == 0x1fefu ? 0xe994u : 0xe8bfu) : 0xe96au))
        return false;

    const uint32_t loop = secondary ? 0x82eb08u : 0x82ecc9u;
    const uint32_t end = secondary ? 0x82eb9au : 0x82ecf3u;
    while (cpu->S == stack) {
        if (timing->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, loop, end))
            return true;
        const uint32_t site = *pc;
        uint32_t target;
        unsigned frame_size = 2u;
        if (!secondary && site == 0x82ece9u) {
            if (timing->owner_crossed(stack + 2u) ||
                !timing->boundary_ready(cpu, site, 1u, *steps, cap))
                return false;
            Interp816 registers = timing->make_registers(cpu, site);
            unsigned offset;
            if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x60u, 1u, &offset))
                return false;
            timing->run_boundary(cpu, &registers, site, 0x60u, 6u,
                steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
            *pc = ((uint32_t)registers.k << 16) | registers.pc;
            ++*steps;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (*pc != 0x82e96bu || cpu->S != stack + 2u)
                return false;
            return ResumeAlternateNameMenu(host, cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, stack);
        }
        switch (site) {
        case 0x82ecc9u: case 0x82eb08u: target = 0x828b08u; break;
        case 0x82eb2au: target = 0x82895bu; break;
        case 0x82eb2du: target = 0x868b55u; frame_size = 3u; break;
        case 0x82eb87u: case 0x82eceau: target = 0x868b32u; frame_size = 3u; break;
        case 0x82eb8du: case 0x82eceeu: target = 0x82838fu; break;
        case 0x82eb91u: target = 0x82f3ddu; break;
        case 0x82eb94u: target = 0x82f3fcu; break;
        case 0x82ecdeu: target = 0x80953bu; frame_size = 3u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (child == DIRECT_FIELD_CALL_NEXT)
            cpu->PB = 0x82u;
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x868b48u &&
            (target == 0x828b08u || target == 0x868b32u || target == 0x868b55u))
            return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }

    return false;
}

bool Lufia2ResumeNameMenuBuffer(const NameDialogHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (cpu != &g_cpu || !cpu->ram || cpu->PB != 0x82u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !((stack == 0x1febu && cpu->DB == 0x87u) ||
          (stack == 0x1fefu && cpu->DB == 0x83u)) ||
        cpu->ram[stack + 1u] != 0x98u || cpu->ram[stack + 2u] != 0xf0u || host->menu_buffer_observed())
        return false;
    const long cap = timing->step_cap();
    for (;;) {
        const uint32_t site = *pc;
        if (timing->finish_wait(cpu, site, *steps, cap, result))
            return true;
        const bool buffer = site >= 0x82f685u && site <= 0x82f6a3u && cpu->S == stack;
        const bool parent = site >= 0x82f099u && site <= 0x82f0a1u && cpu->S == stack + 2u &&
            cpu->ram[stack + 3u] == 0x42u && cpu->ram[stack + 4u] == 0xebu;
        if (!buffer && !parent)
            return false;
        if (site == 0x82f09bu || site == 0x82f09eu) {
            const uint32_t target = site == 0x82f09bu ? 0x8293f6u : 0x828704u;
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = 0x82u;
            continue;
        }
        const bool returning = site == 0x82f6a3u || site == 0x82f0a1u;
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap) ||
            (returning && timing->owner_crossed(cpu->S + 2u)))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x6bu || opcode == 0x40u || (opcode == 0x60u && !returning))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, host->run_menu_buffer);
    }
}

bool Lufia2ResumeNameWait(const NameDialogHost *host, bool check_confirmation, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if ((*pc == 0x82ecccu || *pc == 0x82eb0bu) &&
        ResumeNameCounterCaller(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    return check_confirmation &&
        ResumeNameConfirmation(host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
