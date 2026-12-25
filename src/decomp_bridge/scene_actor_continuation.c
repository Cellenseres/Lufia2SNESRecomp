#include "scene_actor_continuation.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <string.h>

#include "direct_rom_tail.h"

#if defined(LUFIA2_HAVE_DIRECT_SCENE_REBUILD_FLAGS)
#include "buffer_span_bus.h"
#include "field_scene_boundaries.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_span_clock.h"
#endif

#if defined(LUFIA2_HAVE_DIRECT_SCENE_REBUILD_FLAGS)
bool Lufia2DecompActorFinePositionHookOwned(uint32_t, InterpPreOpcodeHook);
bool Lufia2DecompActorScenePresentationHookOwned(uint32_t, InterpPreOpcodeHook);

static bool SceneRomMatches(const Interp816 *registers, uint32_t site,
    const uint8_t *signature, unsigned length) {
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, site, signature[0], length, &offset);
    return cart && !Lufia2CodeDiffers(cart, offset, signature, length);
}

static bool RunSceneFinePositionAtVideoEdge(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x83a746u;
    if (*pc != entry || cpu->PB != 0x83u || cpu->DB != 0x83u ||
        !cpu->ram || !cpu->m_flag || cpu->D || cpu->_flag_D ||
        (!cpu->x_flag && (cpu->ram[0xa8u] || cpu->ram[0xaau])))
        return false;
    const unsigned slot = cpu->ram[0xa7u];
    if (slot >= 40u)
        return false;
    static const uint8_t signature[] = {
        0xa6u, 0xa7u, 0x7bu, 0xbdu, 0xbau, 0x06u, 0xc2u, 0x20u, 0x0au, 0x0au,
        0x0au, 0x0au, 0x48u, 0xe2u, 0x20u, 0x7bu, 0xbdu, 0xe2u, 0x06u, 0xc2u,
        0x20u, 0x0au, 0x0au, 0x0au, 0x0au, 0xa6u, 0xa9u, 0x9fu, 0x3eu, 0xdeu,
        0x7fu, 0x68u, 0x9fu, 0xaeu, 0xddu, 0x7fu, 0xe2u, 0x20u,
    };
    static const uint8_t lengths[] = {2u, 1u, 3u, 2u, 1u, 1u, 1u, 1u, 1u, 2u, 1u, 3u, 2u, 1u, 1u, 1u, 1u, 2u, 4u, 1u, 4u, 2u};
    static const uint8_t cycles[] = {3u, 2u, 4u, 3u, 2u, 2u, 2u, 2u, 4u, 3u, 2u, 4u, 3u, 2u, 2u, 2u, 2u, 3u, 6u, 5u, 6u, 3u};
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    if (!SceneRomMatches(&registers, entry, signature, sizeof signature))
        return false;
    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        const unsigned length = lengths[index];
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, length, *steps, cap))
            return false;
        registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        const unsigned instruction_cycles = cycles[index] + (site == 0x83a756u && slot >= 0x1eu) +
            (!registers.xf && (site == 0x83a746u || site == 0x83a75fu));
        lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, signature[position], instruction_cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        position += length;
    }
    return false;
}

bool Lufia2ResumeDirectSceneFinePosition(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83a746u || !cpu->ram ||
        cpu->S != (cpu->x_flag ? 0x1ff6u : 0x1ffau) ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) !=
            (cpu->x_flag ? 0x83a877u : 0x838583u))
        return false;
    if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompActorFinePositionHookOwned) &&
        RunSceneFinePositionAtVideoEdge(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83a76cu || cpu->S != (cpu->x_flag ? 0x1ff6u : 0x1ffau))
        return false;
    static const DirectRomStep tail[] = {
        {0x83a76cu, 0u, 0x6bu, 1u, 6u},
    };
    return Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        tail, sizeof tail / sizeof tail[0]);
}

bool Lufia2DecompActorSceneValueHookOwned(uint32_t, InterpPreOpcodeHook);

static int RunDirectSceneRebuildOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunSceneRebuildSpan(registers, registers->mem, pc, opcode);
}

static bool ResumeDirectSceneActorPresentation(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x83a8a2u;
    const unsigned span_length = 0x83a8deu - site;
    if (*pc != site || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ff9u ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0xa7u] >= 40u || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 58u ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, span_length, *steps, cap))
        return false;
    static const uint8_t signature[] = {
        0x90u, 0x04u, 0xa6u, 0xa9u, 0x80u, 0x13u, 0xa6u, 0xa7u, 0xe0u, 0x04u,
        0xb0u, 0x30u, 0x8au, 0x9fu, 0xa6u, 0xe5u, 0x7fu, 0xa6u, 0xa9u, 0xafu,
        0xfeu, 0xd0u, 0x7fu, 0xf0u, 0x0eu, 0xa9u, 0xf8u, 0x9fu, 0x8cu, 0xdcu,
        0x7fu, 0xa9u, 0xffu, 0x9fu, 0x8du, 0xdcu, 0x7fu, 0x80u, 0x09u, 0x7bu,
        0x9fu, 0x8cu, 0xdcu, 0x7fu, 0x9fu, 0x8du, 0xdcu, 0x7fu, 0xa9u, 0xf0u,
        0x9fu, 0x1cu, 0xddu, 0x7fu, 0xa9u, 0xffu, 0x9fu, 0x1du, 0xddu, 0x7fu,
    };
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    if (!SceneRomMatches(&registers, site, signature, sizeof signature))
        return false;
    const unsigned cycles = registers.c ? 39u : cpu->ram[0xa7u] >= 4u ? 11u :
        cpu->ram[0x1d0feu] ? 58u : 54u;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, signature[0], cycles,
        steps, write_epoch, dynamic_epoch, RunDirectSceneRebuildOpcode);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;

    for (unsigned phase = 0u; phase < 8u; ++phase) {
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (cpu->PB != 0x83u || cpu->S != 0x1ff9u)
            return false;
        const uint32_t current_site = *pc;
        uint32_t target;
        uint8_t frame_size = 3u;
        switch (current_site) {
        case 0x83a8deu: case 0x83a90au: case 0x83a96fu:
            if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorScenePresentationHookOwned))
                return false;
            continue;
        case 0x83a92cu: case 0x83a961u:
            if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2DecompActorSceneValueHookOwned))
                return false;
            continue;
        case 0x83a906u: target = 0x80c01du; break;
        case 0x83a95eu: target = 0x83a97eu; frame_size = 2u; break;
        case 0x83a96bu: target = 0x83d416u; break;
        default: return false;
        }
        const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, frame_size,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
        if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
        if (current_site == 0x83a906u && *pc == 0x83a90au && cpu->PB == 0x80u)
            cpu->PB = 0x83u;
    }
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

static bool ResumeDirectSceneActorDelay(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x83a87cu || cpu->PB != 0x83u || cpu->S != 0x1ff9u ||
        !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            Lufia2DecompActorScenePresentationHookOwned))
        return false;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83a89fu || cpu->S != 0x1ff9u)
        return false;
    const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83a97eu, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    return child == DIRECT_FIELD_CALL_NEXT &&
        ResumeDirectSceneActorPresentation(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeDirectSceneRebuildFlags(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x83a852u;
    if (*pc != site || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ff9u ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0xa7u] >= 40u || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 34u)
        return false;
    static const uint8_t signature[] = {
        0xa6u, 0xa7u, 0xbdu, 0x22u, 0x06u, 0x29u, 0x7fu, 0x9du, 0x22u, 0x06u,
        0xbdu, 0x6au, 0x06u, 0x29u, 0x06u, 0x9du, 0x6au, 0x06u, 0xbdu, 0xd2u, 0x05u,
    };
    if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, sizeof signature, *steps, cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    if (!SceneRomMatches(&registers, site, signature, sizeof signature))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, signature[0], 29u,
        steps, write_epoch, dynamic_epoch, RunDirectSceneRebuildOpcode);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83a867u || cpu->S != 0x1ff9u)
        return false;
    const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83a9d0u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x83a86bu || cpu->S != 0x1ff9u ||
        cpu->PB != 0x83u || !cpu->m_flag || !cpu->x_flag)
        return false;

    static const DirectRomStep activate[] = {
        {0x83a86bu, 0x20u, 0xa9u, 2u, 2u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            activate, sizeof activate / sizeof activate[0]))
        return true;
    const uint32_t store = 0x83a86du;
    if (*pc != store || !cpu->m_flag || !lufia2_direct_continuation_runtime.boundary_ready(cpu, store, 4u, *steps, cap))
        return false;
    registers = lufia2_direct_continuation_runtime.make_registers(cpu, store);
    static const uint8_t store_signature[] = {0x9fu, 0x16u, 0xe3u, 0x7fu};
    if (!SceneRomMatches(&registers, store, store_signature, sizeof store_signature))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, store, 0x9fu, 5u, steps,
        write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;

    static const struct {
        uint32_t site, target;
        uint8_t frame_size;
    } calls[] = {
        {0x83a871u, 0x83a6dfu, 2u},
        {0x83a874u, 0x83a746u, 3u},
        {0x83a878u, 0x83aa30u, 3u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (*pc != calls[index].site || cpu->S != 0x1ff9u || cpu->PB != 0x83u)
            return false;
        const DirectFieldCallFlow follow_up = lufia2_direct_continuation_runtime.run_call(cpu, pc, calls[index].target,
            calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunNativeRomControl);
        if (follow_up == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (follow_up == DIRECT_FIELD_CALL_HANDOFF && calls[index].site == 0x83a874u && *pc == 0x83a746u) {
            if (Lufia2ResumeDirectSceneFinePosition(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == 0x83a878u)
                continue;
        }
        if (follow_up != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    return ResumeDirectSceneActorDelay(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
static bool ResumeDirectSceneActorScan(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, SceneActorRecordContinuation resume_record) {
    const uint32_t scan = 0x83a83bu;
    if (*pc != scan || cpu->PB != 0x83u || cpu->DB != 0x83u || !cpu->ram ||
        cpu->S != 0x1ff9u || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->X >= 40u || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 25u)
        return false;
    static const uint8_t scan_signature[] = {
        0xbdu, 0xd2u, 0x05u, 0xc9u, 0xfeu, 0xd0u, 0x03u, 0x82u, 0x2eu, 0x01u,
        0xc9u, 0xffu, 0xd0u, 0x03u, 0x82u, 0x27u, 0x01u,
    };
    static const uint8_t advance_signature[] = {
        0xcau, 0x30u, 0x03u, 0x82u, 0xc2u, 0xfeu,
    };
    if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, scan, sizeof scan_signature, *steps, cap) ||
        !Lufia2DecompFrameRangeQuiet(0x83a973u, 0x83a979u))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, scan);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, scan, scan_signature[0],
        sizeof scan_signature, &offset);
    const unsigned advance_offset = 0xa973u - 0xa83bu;
    if (!cart || cart->romSize - offset < advance_offset + sizeof advance_signature ||
        Lufia2CodeDiffers(cart, offset, scan_signature, sizeof scan_signature) ||
        Lufia2CodeDiffers(cart, offset + advance_offset, advance_signature, sizeof advance_signature))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, scan, scan_signature[0], 0u,
        steps, write_epoch, dynamic_epoch, RunDirectSceneRebuildOpcode);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != 0x83a84cu)
        return false;
    static const DirectRomStep store_actor[] = {
        {0x83a84cu, 0xa7u, 0x86u, 2u, 3u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            store_actor, sizeof store_actor / sizeof store_actor[0]))
        return true;
    if (*pc != 0x83a84eu)
        return false;
    const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83ab4fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83ab4fu && cpu->S == 0x1ff6u)
        resume_record(cpu, pc, steps, cap, write_epoch, dynamic_epoch, 0x1ff9u, 0x83a852u);
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeDirectSceneActorRebuild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, SceneActorRecordContinuation resume_record) {
    for (unsigned phase = 0u; phase < 80u; ++phase) {
        const uint32_t scene_pc = *pc;
        const uint64_t clock = cpu->master_cycles;
        if (scene_pc == 0x83a852u) {
            if (ResumeDirectSceneRebuildFlags(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
        } else if (scene_pc == 0x83a83bu) {
            if (ResumeDirectSceneActorScan(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, resume_record))
                return true;
        } else {
            break;
        }
        if (*pc == scene_pc && cpu->master_cycles == clock)
            return false;
    }
    if (*pc != 0x83a979u || cpu->PB != 0x83u || cpu->S != 0x1ff9u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 2u) != 0x838561u)
        return false;
    const DirectFieldCallFlow child = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x83a998u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
    if (child == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (child != DIRECT_FIELD_CALL_NEXT || *pc != 0x83a97cu || cpu->S != 0x1ff9u)
        return false;
    static const DirectRomStep tail[] = {
        {0x83a97cu, 0u, 0x28u, 1u, 4u},
        {0x83a97du, 0u, 0x6bu, 1u, 6u},
    };
    return Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        tail, sizeof tail / sizeof tail[0]);
}

#endif

bool Lufia2ResumeDirectMapTransitionActorFlags(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x838584u || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ffdu ||
        !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const DirectRomStep first[] = {
        {0x838584u, 39u, 0xa2u, 3u, 3u},
    };
    static const DirectRomStep clear_flag[] = {
        {0x838587u, 0x0736u, 0xbdu, 3u, 4u},
        {0x83858au, 0xdfu, 0x29u, 2u, 2u},
        {0x83858cu, 0x0736u, 0x9du, 3u, 6u},
        {0x83858fu, 0u, 0xcau, 1u, 2u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            first, sizeof first / sizeof first[0]))
        return true;
    while (*pc == 0x838587u && cpu->X < 40u) {
        if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                clear_flag, sizeof clear_flag / sizeof clear_flag[0]))
            return true;
        if (*pc != 0x838590u)
            return false;
        const DirectRomStep branch = {0x838590u, 0xf5u, 0x10u, 2u, cpu->X == 0xffffu ? 2u : 3u};
        if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &branch, 1u))
            return true;
    }
    return false;
}
#endif
