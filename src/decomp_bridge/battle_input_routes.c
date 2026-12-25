#include "battle_input_routes.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_party_command_tiles.h"
#include "direct_continuation_runtime.h"
#include "frame_register_boundaries.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static bool RunBattlePartyInputScalar(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x81ccecu || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long step_cap = timing->step_cap();
    static const struct {
        uint32_t site;
        uint8_t opcode;
        uint8_t operand;
        uint8_t cycles;
    } input[] = {
        {0x81ccecu, 0xa5u, 0xddu, 3u},
        {0x81cceeu, 0x89u, 0xa0u, 2u},
        {0x81ccf0u, 0xd0u, 0x47u, 2u},
        {0x81ccf2u, 0xa5u, 0xdeu, 3u},
        {0x81ccf4u, 0x10u, 0x9du, 2u},
        {0x81cd39u, 0xa9u, 0x02u, 2u},
    };
    for (unsigned index = 0u; index < sizeof input / sizeof input[0]; ++index) {
        const uint32_t site = input[index].site;
        if (*pc == 0x81cd39u && site < *pc)
            continue;
        if (*pc != site || !timing->boundary_ready(cpu, site, 2u, *steps, step_cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, input[index].opcode, 2u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, input[index].operand))
            return false;
        const bool taken = (site == 0x81ccf0u && !cpu->_flag_Z) ||
            (site == 0x81ccf4u && !cpu->_flag_N);
        timing->run_boundary(cpu, &registers, site, input[index].opcode, input[index].cycles + taken,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, step_cap, result))
            return true;
    }
    return false;
}

static bool ResumeBattleResultRoute(const BattleInputRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (host->result_input(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (!host->result_call || *pc != 0x81de9eu || cpu->PB != 0x81u || !cpu->m_flag ||
        cpu->x_flag || cpu->D || cpu->_flag_D || (cpu->DB != 0x81u && cpu->DB != 0x7eu))
        return false;
    const long cap = timing->step_cap();
    const DirectFieldCallFlow flow = timing->run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (flow == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (flow != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (host->result_upkeep && host->result_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (host->counter_wait_owned) {
        while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->counter_wait_owned))
                break;
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
    }
    return false;
}

static bool ResumeBattlePartyTilePass(const BattleInputRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    if (*pc != 0x81ccacu) {
        if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->tile_owned)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        } else if (Lufia2RunPartyCommandTileStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result)) {
            return true;
        }
    }
    if (!host->tile_loop || *pc != 0x81ccacu || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const DirectFieldCallFlow drawn = timing->run_call(cpu, pc, 0x81be58u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (drawn == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc == 0x81ccafu && timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->tile_owned))
        return timing->finish_wait(cpu, *pc, *steps, cap, result);
    return host->tile_loop(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeBattlePartyTiles(const BattleInputRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    for (;;) {
        const uint64_t start = cpu->master_cycles;
        if (ResumeBattlePartyTilePass(host, cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return true;
        if (*pc == 0x81ccd8u && host->tile_loop)
            return host->tile_loop(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
                write_epoch, dynamic_epoch, result);
        if ((*pc != 0x81cc93u && *pc != 0x81ccacu) || cpu->master_cycles <= start)
            return false;
    }
}

static BattleInputRouteFlow RouteResult(bool finished) {
    return finished ? BATTLE_INPUT_ROUTE_FINISHED : BATTLE_INPUT_ROUTE_INCOMPLETE;
}

BattleInputRouteFlow Lufia2RouteBattleInput(const BattleInputRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    switch (*pc) {
    case 0x81cbf1u:
        return RouteResult(host->command_selection(cpu, pc, steps, write_epoch, dynamic_epoch, result));
    case 0x81d64eu:
        if (host->target_input(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return BATTLE_INPUT_ROUTE_FINISHED;
        return RouteResult(host->target_name && *pc == 0x81d589u &&
            host->target_name(cpu, pc, steps, write_epoch, dynamic_epoch, result));
    case 0x81ccecu:
        if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->party_input_owned)) {
            if (timing->finish_wait(cpu, *pc, *steps, timing->step_cap(), result))
                return BATTLE_INPUT_ROUTE_FINISHED;
        } else if (RunBattlePartyInputScalar(cpu, pc, steps, write_epoch, dynamic_epoch, result)) {
            return BATTLE_INPUT_ROUTE_FINISHED;
        }
        if (*pc != 0x81cc93u)
            return BATTLE_INPUT_ROUTE_INCOMPLETE;
        /* fall through */
    case 0x81cc93u:
        return RouteResult(ResumeBattlePartyTiles(host, cpu, pc, steps, write_epoch, dynamic_epoch, result));
    case 0x81ccacu: {
        const uint16_t stack = cpu->S;
        if (!cpu->ram || stack < 0x1f08u || stack > 0x1ffbu ||
            timing->owner_crossed(stack + 2u) ||
            cpu->ram[stack + 3u] != 0xbfu || cpu->ram[stack + 4u] != 0xcau)
            return BATTLE_INPUT_ROUTE_CONTINUE;
        const unsigned slot = cpu->ram[stack + 1u] | (unsigned)cpu->ram[stack + 2u] << 8;
        if (!slot || slot > 15u || slot % 3u)
            return BATTLE_INPUT_ROUTE_CONTINUE;
        return RouteResult(ResumeBattlePartyTiles(host, cpu, pc, steps, write_epoch, dynamic_epoch, result));
    }
    case 0x81dea2u:
        return RouteResult(ResumeBattleResultRoute(host, cpu, pc, steps, write_epoch, dynamic_epoch, result));
    default:
        return BATTLE_INPUT_ROUTE_CONTINUE;
    }
}

#endif
