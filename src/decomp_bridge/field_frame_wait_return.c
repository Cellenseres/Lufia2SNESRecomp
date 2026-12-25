#include "field_frame_wait_return.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_effect_routes.h"
#include "battle_input_routes.h"
#include "direct_continuation_runtime.h"
#include "field_map_routes.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "menu_frame_waits.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "patches/native_patches.h"

#include <string.h>

static int RunWorldFrameSpriteCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunDirectCall(registers, site, opcode, 0x8699bfu, false);
}

static bool RunWorldWaitLoop(const FieldFrameWaitHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = 0x86929fu;
    if (*pc != site || cpu->PB != 0x86u ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 2u, *steps, step_cap))
        return false;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x80u, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xbbu))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, site, 0x80u, 3u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameRegisterBoundary);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (host->decision_owned && *pc == 0x86925cu &&
        lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->decision_owned)) {
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc != 0x869264u ||
            !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->decision_owned))
            return false;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    if (host->run_world_owner &&
        (*pc == 0x86925cu || *pc == 0x869276u || *pc == 0x86927fu))
        return host->run_world_owner(cpu, pc, steps, step_cap, result) == WORLD_FRAME_OWNER_FINISHED;
    return false;
}

static int RunCaveFrameReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, true, true);
}


bool Lufia2RunCaveFrameTail(FieldFrameWaitChild swirl, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x848d42u;
    if (*pc != entry || cpu->PB != 0x84u || cpu->DB != 0x7eu || cpu->D ||
        !cpu->m_flag || cpu->x_flag ||
        g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;
    static const uint8_t signature[] = {
        0xa5u, 0x00u, 0xc9u, 0x40u, 0xf0u, 0x03u, 0x82u, 0x1au, 0xffu, 0xabu, 0x6bu,
    };
    static const struct {
        uint8_t offset;
        uint8_t length;
        uint8_t cycles;
    } tail[] = {
        {0u, 2u, 3u}, {2u, 2u, 2u}, {4u, 2u, 2u},
        {6u, 3u, 4u}, {9u, 1u, 4u}, {10u, 1u, 6u},
    };
    const Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry,
        signature[0], sizeof signature, &rom_offset);
    if (!cart || Lufia2CodeDiffers(cart, rom_offset, signature, sizeof signature))
        return false;

    for (unsigned index = 0; index < sizeof tail / sizeof tail[0]; ++index) {
        const uint32_t site = entry + tail[index].offset;
        if (site == 0x848d48u && *pc == 0x848d4bu)
            continue;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, tail[index].length, *steps, step_cap))
            return false;
        const uint8_t opcode = signature[tail[index].offset];
        const bool returning = opcode == 0x6bu;
        if (returning && (cpu->S > 0x1ffcu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u)))
            return false;
        if (opcode == 0xabu && cpu->S > 0x1ffeu)
            return false;
        Interp816 boundary = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        const unsigned cycles = tail[index].cycles + (opcode == 0xf0u && cpu->_flag_Z);
        lufia2_direct_continuation_runtime.run_boundary(cpu, &boundary, site, opcode, cycles,
            steps, write_epoch, dynamic_epoch, returning ?
                RunCaveFrameReturn : Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)boundary.k << 16) | boundary.pc;
        ++*steps;
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
        if (*pc == 0x848c65u)
            return swirl(cpu, pc, steps, step_cap,
                write_epoch, dynamic_epoch, result);
    }
    return false;
}

static bool ResumeWorldFrameWait(const FieldFrameWaitHost *host, CpuState *cpu, uint32_t *pc,
    long step_cap, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (RunWorldWaitLoop(host, cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x869282u || cpu->PB != 0x86u || cpu->DB != 0x86u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x86e11fu, 2u,
        steps, step_cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (flow == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (flow != DIRECT_FIELD_CALL_NEXT || *pc != 0x869285u || !cpu->m_flag || cpu->x_flag)
        return false;
    if (host->run_world_owner) {
        const WorldFrameOwnerFlow owner = host->run_world_owner(cpu, pc, steps, step_cap, result);
        if (owner != WORLD_FRAME_OWNER_DECLINED)
            return owner == WORLD_FRAME_OWNER_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result);
    }
    const DirectFieldCallFlow sprites = lufia2_direct_continuation_runtime.run_call(cpu, pc, 0x8699bfu, 2u,
        steps, step_cap, write_epoch, dynamic_epoch, result, RunWorldFrameSpriteCall);
    return sprites == DIRECT_FIELD_CALL_FINISHED ||
        lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result);
}

bool Lufia2RunFieldFrameWaitReturn(const FieldFrameWaitHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t site = *pc;
    if (g_interp_bridge_pc_hook || Lufia2NativeObserversActive())
        return false;

    uint32_t return_site = site;
    switch (site) {
    case 0x8293ccu: case 0x8293cdu: return_site = 0x8293ceu; break;
    case 0x868b52u: return_site = 0x868b54u; break;
    case 0x869756u: return_site = 0x869757u; break;
    case 0x839012u:
        if (!host->field_return_ready(cpu))
            return false;
        break;
    case 0x8293ceu: case 0x848d53u: case 0x868b54u: case 0x869757u: break;
    default: return false;
    }
    if (*pc != return_site) {
        if (!Lufia2DecompFrameRangeAllows(site, return_site, Lufia2DecompFrameRestoreHookOwned))
            return false;
        if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompFrameRestoreHookOwned))
            Lufia2RestoreWaitRegisters(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    if (*pc != return_site || cpu->S > 0x1ffdu ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, step_cap))
        return false;

    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &rom_offset))
        return false;
    lufia2_direct_continuation_runtime.run_boundary(cpu, &registers, *pc, 0x60u, 6u,
        steps, write_epoch, dynamic_epoch, Lufia2DecompRunFrameWaitBoundary);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, step_cap, result))
        return true;
    if (host->select_poll && return_site == 0x868b54u &&
        (*pc == 0x868333u || *pc == 0x868352u || *pc == 0x8682fcu))
        return host->select_poll(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
    if (return_site == 0x8293ceu)
        return host->menu_counter(cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x848d42u)
        return Lufia2RunCaveFrameTail(host->cave_swirl, cpu, pc, steps, step_cap,
            write_epoch, dynamic_epoch, result);
    if (host->world_wait && *pc == 0x86929fu)
        return ResumeWorldFrameWait(host, cpu, pc, step_cap, steps, write_epoch, dynamic_epoch, result);
    return host->sprite_return &&
        host->sprite_return(cpu, pc, steps, step_cap, write_epoch, dynamic_epoch, result);
}


WorldFrameOwnerFlow Lufia2RunWorldFrameOwnerBounded(FieldWorldFrameOwner run_owner, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, int *result) {
    if (cap - *steps < 32)
        return WORLD_FRAME_OWNER_DECLINED;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
    return run_owner(cpu, &registers, pc, steps, false, true, result);
}

bool Lufia2RunFieldSchedulerWait(const FieldSchedulerWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (host->resume_text_recovery && (*pc == 0x80bf0du || *pc == 0x80bf0fu) &&
        host->resume_text_recovery(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (host->resume_sprite_frame && *pc == 0x868b7au)
        return host->resume_sprite_frame(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result);

    const FieldMapRouteFlow map = Lufia2RouteFieldMap(host->field_map, cpu, pc, steps,
        write_epoch, dynamic_epoch, result);
    if (map != FIELD_MAP_ROUTE_CONTINUE)
        return map == FIELD_MAP_ROUTE_FINISHED;
    if (host->resume_battle_input && *pc == 0x85ec9au) {
        if (host->resume_battle_input(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        const BattleInputRouteFlow input = Lufia2RouteBattleInput(host->battle_input,
            cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (input != BATTLE_INPUT_ROUTE_CONTINUE)
            return input == BATTLE_INPUT_ROUTE_FINISHED;
        return Lufia2ResumeBattleEffectRoutes(host->battle_effect, cpu, pc, steps,
            write_epoch, dynamic_epoch, result);
    }
    if (host->menu_input && (*pc == 0x828b40u || *pc == 0x828b0cu || *pc == 0x828b1cu || *pc == 0x828b20u))
        return host->menu_input(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result);
    if (host->menu_wait && (*pc == 0x868b48u || *pc == 0x868b49u || *pc == 0x868b4au || *pc == 0x868b4cu)) {
        if (host->menu_wait(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result))
            return true;
        if (*pc != 0x868b4eu)
            return false;
    }
    if (host->world_ready && *pc == 0x86929cu && host->world_ready() && *steps >= 0) {
        const long cap = timing->step_cap();
        const WorldFrameOwnerFlow wait = Lufia2RunWorldFrameOwnerBounded(host->run_world_owner,
            cpu, pc, steps, cap, result);
        if (wait != WORLD_FRAME_OWNER_DECLINED &&
            (wait == WORLD_FRAME_OWNER_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result)))
            return true;
        if (host->run_world_boundary && *pc == 0x86929cu && cpu->PB == 0x86u && cpu->DB == 0x86u &&
            cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
            const DirectFieldCallFlow call = timing->run_call(cpu, pc, 0x86974fu, 2u,
                steps, cap, write_epoch, dynamic_epoch, result, host->run_world_boundary);
            if (call == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
        if (*pc != 0x869752u && *pc != 0x869754u)
            return false;
    }
    if (*pc == 0x848d42u)
        return Lufia2RunCaveFrameTail(host->cave_swirl, cpu, pc, steps, timing->step_cap(),
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x839012u)
        return host->frame_return(cpu, pc, steps, timing->step_cap(), write_epoch, dynamic_epoch, result);
    return Lufia2RunFrameCounterWait(host->counter_wait, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
