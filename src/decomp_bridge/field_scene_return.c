#include "field_scene_return.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "direct_continuation_runtime.h"
#include "map_reload_presentation.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_wait.h"

typedef bool (*SceneDisplayResume)(const FieldSceneDisplayHost *, CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);

static bool ResumeSceneWait(const FieldSceneDisplayHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint32_t first_poll, SceneDisplayResume resume) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    /* The paired display builder can leave its program bank cached. */
    if (*pc == first_poll && cpu->S == 0x1ffcu && cpu->PB == 0x80u)
        cpu->PB = 0x8eu;
    while (*pc == first_poll || *pc == first_poll + 3u) {
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2NativeSceneWaitHookOwned))
            return false;
    }
    return *pc == first_poll + 5u && resume(host, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeFieldSceneFade(const FieldSceneDisplayHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x8eb2ebu || !cpu->ram || cpu->S != 0x1ffcu ||
        cpu->PB != 0x8eu || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || timing->owner_crossed(0x1fffu) ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x83806cu)
        return false;

    static const struct { uint32_t site; uint16_t operand; uint8_t opcode, length; } tail[] = {
        {0x8eb2ebu, 0x0010u, 0xe2u, 2u},
        {0x8eb2edu, 0u, 0x6bu, 1u},
        {0x83806du, 0xff94u, 0x82u, 3u},
    };
    const long cap = timing->step_cap();
    for (unsigned index = 0u; index < sizeof tail / sizeof tail[0]; ++index) {
        const uint32_t site = tail[index].site;
        const unsigned length = tail[index].length;
        if (*pc != site || !timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const uint8_t opcode = tail[index].opcode;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        uint8_t native_opcode;
        if (!cart || BoundarySkipsInstruction(&registers) ||
            !timing->find_opcode(cpu, site, &native_opcode) || native_opcode != opcode)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte) {
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(tail[index].operand >> (8u * (byte - 1u)))))
                return false;
        }
        registers.write_word = host->write_word;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return *pc == 0x838004u && cpu->S == 0x1fffu &&
        host->resume_field_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

bool Lufia2ResumeFieldSceneBrightness(const FieldSceneDisplayHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x8eb2c2u || !cpu->ram || cpu->S != 0x1ffcu ||
        cpu->PB != 0x8eu || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x83806cu)
        return false;

    const long cap = timing->step_cap();
    while (*pc >= 0x8eb2c2u && *pc < 0x8eb2e6u) {
        const uint32_t site = *pc;
        if (site == 0x8eb2ceu || site == 0x8eb2e2u) {
            const uint32_t target = site == 0x8eb2ceu ? 0x808285u : 0x80ed9cu;
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED ||
                timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF &&
                Lufia2ResumeDirectReloadTilemap(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != site + 4u || cpu->S != 0x1ffcu)
                return false;
            continue;
        }
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x8eb2c2u, 0x8eb2e6u))
            return true;
        if (*pc == site)
            return false;
    }

    return ResumeSceneWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        0x8eb2e6u, Lufia2ResumeFieldSceneFade);
}

bool Lufia2ResumeFieldSceneDisplay(const FieldSceneDisplayHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x838069u || cpu->S != 0x1fffu || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;

    const long cap = timing->step_cap();
    const DirectFieldCallFlow scene = timing->run_call(cpu, pc, 0x8eb28fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
    if (scene == DIRECT_FIELD_CALL_FINISHED ||
        timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (scene != DIRECT_FIELD_CALL_HANDOFF ||
        (*pc != 0x80cbaeu && *pc != 0x80cc25u) || cpu->S != 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffau) != 0x8eb2aeu ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffdu) != 0x83806cu)
        return false;
    if (host->resume_event_timer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x8eb2afu || cpu->S != 0x1ffcu)
        return false;

    while (*pc >= 0x8eb2afu && *pc < 0x8eb2bdu) {
        const uint32_t site = *pc;
        if (site == 0x8eb2b2u || site == 0x8eb2b9u) {
            const DirectFieldCallFlow upload = timing->run_call(cpu, pc, 0x80f47au, 3u,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (upload == DIRECT_FIELD_CALL_FINISHED ||
                timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (upload != DIRECT_FIELD_CALL_NEXT || *pc != site + 4u)
                return false;
            continue;
        }
        if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x8eb2afu, 0x8eb2bdu))
            return true;
        if (*pc == site)
            return false;
    }

    return ResumeSceneWait(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        0x8eb2bdu, Lufia2ResumeFieldSceneBrightness);
}
#endif
