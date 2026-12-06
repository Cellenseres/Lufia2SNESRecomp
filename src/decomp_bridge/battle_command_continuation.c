#include "battle_command_continuation.h"
#include "battle_command_selection.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "boundary_opcode.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"
#include "native_wait.h"

bool Lufia2DecompBattleActionCopyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompBattleActionParameterHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompBattleCommandLoopHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompBattleTurnSupportHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompCommandRenderingHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

typedef struct BattleCommandChild {
    uint32_t entry;
    uint8_t frame_size;
} BattleCommandChild;

static BattleCommandChild BattleCommandChildTarget(uint32_t site, uint16_t stack) {
    switch (site) {
    case 0x81c768u: case 0x81c7c4u: return (BattleCommandChild){0x859b67u, 3u};
    case 0x81c7bfu: return (BattleCommandChild){0x81dea9u, 2u};
    case 0x81c7c8u: return (BattleCommandChild){0x859c08u, 3u};
    case 0x81c7e6u: return (BattleCommandChild){0x808e9du, 3u};
    case 0x81c7ecu: return (BattleCommandChild){0x859c92u, 3u};
    case 0x81c7f4u: return (BattleCommandChild){0x859326u, 3u};
    case 0x81c7f8u: return (BattleCommandChild){0x81cb77u, 2u};
    case 0x81c85du: case 0x81c864u: return (BattleCommandChild){0x85dceau, 3u};
    case 0x81cb83u: return (BattleCommandChild){0x81b974u, 2u};
    case 0x81cb86u: return (BattleCommandChild){0x81b9afu, 3u};
    case 0x81cbafu: case 0x81cbddu: return (BattleCommandChild){0x81be58u, 2u};
    case 0x81cbe0u: return (BattleCommandChild){0x859dd4u, 3u};
    case 0x81cbe4u: return (BattleCommandChild){0x81d9d0u, 2u};
    case 0x81cab8u: return (BattleCommandChild){0x85937du, 3u};
    case 0x81cabdu: return (BattleCommandChild){0x81cc2eu, 2u};
    case 0x81cae2u: return (BattleCommandChild){0x8596beu, 3u};
    case 0x81caf3u: case 0x81cc39u: return (BattleCommandChild){0x81df0au, 2u};
    case 0x81cc46u: return (BattleCommandChild){0x81e1b5u, 2u};
    case 0x81cc63u: return (BattleCommandChild){0x81e503u, 2u};
    case 0x81cc74u: return (BattleCommandChild){0x81e4d1u, 2u};
    case 0x81cc8cu: return (BattleCommandChild){0x81b974u, 2u};
    case 0x81cc8fu: return (BattleCommandChild){0x81b9afu, 3u};
    case 0x81cb0fu: return (BattleCommandChild){0x81be58u, 2u};
    case 0x81cb18u: return (BattleCommandChild){0x81c2e3u, 2u};
    case 0x81cb1bu: return (BattleCommandChild){0x81c2fbu, 2u};
    case 0x81cb26u: return (BattleCommandChild){0x858a39u, 3u};
    case 0x81cb2cu: return (BattleCommandChild){0x859b67u, 3u};
    case 0x81cb30u: return (BattleCommandChild){0x859c08u, 3u};
    case 0x81cb44u: return (BattleCommandChild){0x85ec81u, 3u};
    case 0x81cd3bu: return (BattleCommandChild){0x80953bu, 3u};
    case 0x81cd5eu: return (BattleCommandChild){0x81f291u, 3u};
    case 0x81cd90u: case 0x81c89eu: return (BattleCommandChild){0x81d4e0u, 2u};
    case 0x81c87fu: case 0x81cdcbu: case 0x81cea5u: case 0x81d03eu:
        return (BattleCommandChild){0x8592ceu, 3u};
    case 0x81c883u: case 0x81cdcfu: case 0x81cea9u: case 0x81d042u:
        return (BattleCommandChild){0x8592ffu, 3u};
    case 0x81cddbu: case 0x81ceb5u: case 0x81d04eu:
        return (BattleCommandChild){0x81e1b5u, 2u};
    case 0x81cdf8u: case 0x81ced2u: case 0x81d06bu:
        return (BattleCommandChild){0x81e503u, 2u};
    case 0x81cef3u: return (BattleCommandChild){0x81d12fu, 2u};
    case 0x81e1f8u: case 0x81e2dcu: return (BattleCommandChild){0x81e808u, 2u};
    case 0x81e235u: case 0x81e25bu: return (BattleCommandChild){0x81e2c8u, 2u};
    case 0x81e238u: case 0x81e25eu: case 0x81e2a9u:
        return (BattleCommandChild){0x81e308u, 2u};
    case 0x81e318u: return (BattleCommandChild){0x80834cu, 3u};
    case 0x81e32au: return (BattleCommandChild){0x808378u, 3u};
    case 0x81dec6u: return (BattleCommandChild){0x81e3ecu, 2u};
    case 0x81dedcu: case 0x81df8fu: return (BattleCommandChild){0x81e4d1u, 2u};
    case 0x81df85u:
        /* The owning scheduler pairs the window call for these two frames. */
        return (stack == 0x1fd4u || stack == 0x1fd8u)
            ? (BattleCommandChild){0x81e503u, 2u} : (BattleCommandChild){0};
    case 0x81e524u: case 0x81e53bu: return (BattleCommandChild){0x81e542u, 2u};
    case 0x81e532u: return (BattleCommandChild){0x81e570u, 2u};
    case 0x85931bu: return (BattleCommandChild){0x859337u, 3u};
    case 0x859decu: return (BattleCommandChild){0x85ecdbu, 3u};
    case 0x818877u: return (BattleCommandChild){0x85ecf0u, 3u};
    case 0x818894u: return (BattleCommandChild){0x859236u, 3u};
    case 0x81889au: return (BattleCommandChild){0x8596a2u, 3u};
    case 0x81889eu: return (BattleCommandChild){0x81c739u, 2u};
    case 0x8188d0u: return (BattleCommandChild){0x81c240u, 2u};
    case 0x8188a1u: return (BattleCommandChild){0x8596b0u, 3u};
    case 0x8188a5u: return (BattleCommandChild){0x859275u, 3u};
    case 0x8188a9u: return (BattleCommandChild){0x81c294u, 2u};
    case 0x8188b3u: return (BattleCommandChild){0x81c254u, 2u};
    case 0x8188b9u: return (BattleCommandChild){0x85ab78u, 3u};
    case 0x8188bdu: return (BattleCommandChild){0x8589e5u, 3u};
    case 0x8188c1u: return (BattleCommandChild){0x81890au, 2u};
    case 0x81890au: return (BattleCommandChild){0x81c2e3u, 2u};
    case 0x81890du: case 0x81894bu: return (BattleCommandChild){0x81dee9u, 2u};
    case 0x818910u: case 0x818959u: return (BattleCommandChild){0x859dd4u, 3u};
    case 0x81e674u: return (BattleCommandChild){0x81e7d2u, 2u};
    case 0x81e6eeu: case 0x81e711u: case 0x81e735u:
        return (BattleCommandChild){0x81e2afu, 2u};
    case 0x818914u: return (BattleCommandChild){0x85ec81u, 3u};
    case 0x818925u: return (BattleCommandChild){0x85cdaau, 3u};
    case 0x85cdb5u: case 0x85cddfu: return (BattleCommandChild){0x85cdfau, 2u};
    case 0x81892bu: return (BattleCommandChild){0x81a79au, 2u};
    case 0x81a79au: case 0x85cdd0u: return (BattleCommandChild){0x85ccceu, 3u};
    case 0x81a7c1u: return (BattleCommandChild){0x81b2b5u, 3u};
    case 0x81a7f9u: case 0x81a800u: case 0x81a815u: return (BattleCommandChild){0x85cdd0u, 3u};
    case 0x81a80eu: return (BattleCommandChild){0x81b1a3u, 3u};
    case 0x81a823u: return (BattleCommandChild){0x81b1c9u, 3u};
    case 0x81a82cu: return (BattleCommandChild){0x81a832u, 3u};
    case 0x81a832u: return (BattleCommandChild){0x85cd8cu, 3u};
    case 0x81a841u: return (BattleCommandChild){0x81b228u, 2u};
    case 0x81a850u: case 0x81a936u: return (BattleCommandChild){0x81b2b5u, 3u};
    case 0x81a8b3u: case 0x81a949u: case 0x81aa24u: case 0x81aa39u: return (BattleCommandChild){0x81f1c5u, 3u};
    case 0x81a8fcu: case 0x81a928u: case 0x81a95du: case 0x81aa6au: return (BattleCommandChild){0x81fac9u, 3u};
    case 0x81ab19u: return (BattleCommandChild){0x859578u, 3u};
    case 0x81ab23u: return (BattleCommandChild){0x81f45eu, 3u};
    case 0x81ab32u: return (BattleCommandChild){0x81b2b5u, 3u};
    case 0x81ab50u: return (BattleCommandChild){0x81f46bu, 3u};
    case 0x81ab61u: return (BattleCommandChild){0x81fac9u, 3u};
    case 0x81ab65u: return (BattleCommandChild){0x81b057u, 3u};
    case 0x81ab70u: return (BattleCommandChild){0x8594e7u, 3u};
    case 0x81ab7au: return (BattleCommandChild){0x8595feu, 3u};
    case 0x81ab81u: return (BattleCommandChild){0x858a2fu, 3u};
    case 0x81aa2au: return (BattleCommandChild){0x859510u, 3u};
    case 0x81aa53u: return (BattleCommandChild){0x81f15bu, 3u};
    case 0x81a963u: case 0x81aa6eu: return (BattleCommandChild){0x81b057u, 3u};
    case 0x81b06au: return (BattleCommandChild){0x81b2b5u, 3u};
    case 0x81b075u: return (BattleCommandChild){0x85cd8cu, 3u};
    case 0x81b079u: return (BattleCommandChild){0x85ce21u, 3u};
    case 0x81b07du: return (BattleCommandChild){0x85cd9bu, 3u};
    case 0x81b081u: return (BattleCommandChild){0x8595feu, 3u};
    case 0x81b085u: return (BattleCommandChild){0x81b08au, 3u};
    case 0x85ced5u: return (BattleCommandChild){0x80834cu, 3u};
    case 0x85d250u: case 0x85d275u: case 0x85d28eu: case 0x85d2b8u:
    case 0x85d2e2u: case 0x85d30eu:
        return (BattleCommandChild){0x80834cu, 3u};
    case 0x85d324u: case 0x85d409u: case 0x85d43bu: return (BattleCommandChild){0x808299u, 3u};
    case 0x85d361u: case 0x85d3b2u: return (BattleCommandChild){0x80834cu, 3u};
    case 0x85d374u: case 0x85d3c5u: return (BattleCommandChild){0x85dc6fu, 3u};
    case 0x85d538u: return (BattleCommandChild){0x85db6du, 3u};
    case 0x85d546u: case 0x85d5aeu: return (BattleCommandChild){0x80834cu, 3u};
    case 0x85d554u: return (BattleCommandChild){0x85de1eu, 3u};
    case 0x85d569u: return (BattleCommandChild){0x85da5fu, 3u};
    case 0x85d68au: return (BattleCommandChild){0x81f4d5u, 3u};
    case 0x85d6acu: return (BattleCommandChild){0x85d9f0u, 3u};
    case 0x85d6c3u: return (BattleCommandChild){0x81fbdbu, 3u};
    case 0x85d6eeu: return (BattleCommandChild){0x81fb1au, 3u};
    case 0x85cf2eu: return (BattleCommandChild){0x85d025u, 2u};
    case 0x85cf37u: case 0x85cf50u: return (BattleCommandChild){0x85d0cdu, 2u};
    case 0x85cf3cu: case 0x85cf56u: return (BattleCommandChild){0x85d94fu, 2u};
    case 0x85ce56u: return (BattleCommandChild){0x85cf68u, 2u};
    case 0x85ce59u: return (BattleCommandChild){0x85d025u, 2u};
    case 0x85ce61u: return (BattleCommandChild){0x85d0cdu, 2u};
    case 0x85ce64u: return (BattleCommandChild){0x85d94fu, 2u};
    case 0x81a96fu: case 0x81a9c0u: return (BattleCommandChild){0x81f414u, 3u};
    case 0x81a973u: return (BattleCommandChild){0x859510u, 3u};
    case 0x81a97eu: return (BattleCommandChild){0x81f3f4u, 3u};
    case 0x81a98fu: return (BattleCommandChild){0x81b2b5u, 3u};
    case 0x81a9d2u: return (BattleCommandChild){0x81fac9u, 3u};
    case 0x81a9e8u: return (BattleCommandChild){0x81b057u, 3u};
    case 0x81892eu: return (BattleCommandChild){0x8593b7u, 3u};
    case 0x818940u: return (BattleCommandChild){0x81c600u, 2u};
    case 0x818943u: return (BattleCommandChild){0x859099u, 3u};
    case 0x818947u: return (BattleCommandChild){0x858f67u, 3u};
    case 0x81c76cu: return (BattleCommandChild){0x859c7bu, 3u};
    case 0x81c784u: return (BattleCommandChild){0x81b974u, 2u};
    case 0x81c787u: return (BattleCommandChild){0x81b9afu, 3u};
    case 0x81c7a0u: return (BattleCommandChild){0x85a804u, 3u};
    case 0x81c7a4u: return (BattleCommandChild){0x81e872u, 2u};
    case 0x81c7a9u: case 0x81cb4du: return (BattleCommandChild){0x859b0bu, 3u};
    case 0x81c7b3u: return (BattleCommandChild){0x81eb93u, 3u};
    case 0x81c7b7u: case 0x81cb5bu: return (BattleCommandChild){0x858a2fu, 3u};
    case 0x81cb48u: return (BattleCommandChild){0x81e877u, 2u};
    case 0x81cb57u: return (BattleCommandChild){0x81ebf4u, 3u};
    case 0x81cb64u: return (BattleCommandChild){0x858a39u, 3u};
    case 0x81cb68u: return (BattleCommandChild){0x8589e5u, 3u};
    case 0x81c772u: case 0x81c7afu: case 0x81c7bbu: case 0x81c7d4u:
    case 0x81cb53u: case 0x81cb72u: case 0x81cbedu:
        return (BattleCommandChild){0x85ec81u, 3u};
    default: return (BattleCommandChild){0u, 0u};
    }
}

bool Lufia2ResumeBattleCommandPhase(const BattleCommandContinuation *continuation,
    CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *runtime = &lufia2_direct_continuation_runtime;
    const long cap = runtime->step_cap();
    if (*pc == 0x81b0c1u &&
        continuation->resume_presentation(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    const bool collective_selection = *pc == 0x81c826u;
    const bool party_selection = *pc == 0x81ca88u;
    const bool formation_selection = *pc == 0x81c88cu;
    const bool target_selected = *pc == 0x81cd3bu;
    const bool target_commit = Lufia2BattlePartyCommandCommitSite(*pc);
    const bool resume_action = *pc == 0x81ab0cu;
    const bool execute_turn = *pc == 0x818918u || *pc == 0x81892eu || resume_action;
    switch (*pc) {
    case 0x81c760u: case 0x81c776u: case 0x81c7b3u: case 0x81cb48u: case 0x81cb57u:
    case 0x81c7bfu: case 0x81c7d8u: case 0x81c826u: case 0x81c88cu: case 0x81ca88u: case 0x81cd3bu:
    case 0x81cd93u: case 0x81ce61u: case 0x81d004u:
    case 0x81cb76u: case 0x818918u: case 0x81892eu: case 0x81ab0cu:
        break;
    default:
        return false;
    }
    const uint16_t stack = cpu->S;
    const uint16_t command_stack = stack + (resume_action ? 6u : target_selected ? 4u : 0u);
    const uint16_t caller = target_selected || target_commit ? 0xcabfu : execute_turn ? 0x88c3u : 0x88a0u;
    const uint16_t caller_stack = stack + (resume_action ? 6u : target_commit ? 2u : 0u);
    const bool expected_stack = target_commit ? stack == 0x1fd6u || stack == 0x1fd9u :
        command_stack == 0x1fdcu || command_stack == 0x1fdfu || command_stack == 0x1fe0u;
    if (!cpu->ram || !expected_stack ||
        ((collective_selection || party_selection || formation_selection) &&
         !Lufia2BattleCommandMenuCaller(cpu, stack)) ||
        cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        (resume_action && (stack != 0x1fdau ||
            Lufia2DecompStackLongReturn(cpu->ram + stack + 1u) != 0x81a82fu ||
            cpu->ram[stack + 4u] != 0x97u || cpu->ram[stack + 5u] != 0x2du ||
            cpu->ram[stack + 6u] != 0x89u)) ||
        (cpu->ram[caller_stack + 1u] | (uint16_t)cpu->ram[caller_stack + 2u] << 8) != caller)
        return false;

    const bool party_command_phase = target_commit || party_selection || collective_selection;
    while (!runtime->finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        const bool action_clear = execute_turn && site >= 0x85ccceu && site <= 0x85cce2u;
        const bool resolve_action = execute_turn && site >= 0x85d22au && site <= 0x85d710u;
        const bool place_targets = execute_turn && site >= 0x85cf0eu && site <= 0x85cf67u;
        const bool scale_action = execute_turn && site >= 0x85cea7u && site < 0x85cf0eu;
        const bool alternate_action_tail = execute_turn && site >= 0x85ce43u && site <= 0x85ce6eu;
        const bool action_prepare = execute_turn && site >= 0x81a79au && site <= 0x81a863u;
        const bool action_dispatch = execute_turn && (site == 0x81a864u ||
            (site >= 0x81a8a8u && site <= 0x81a9ecu) ||
            (site >= 0x81aa1bu && site <= 0x81aa72u) ||
            (resume_action && site >= 0x81ab0cu && site <= 0x81ab93u && site != 0x81ab6au) ||
            (site >= (resume_action ? 0x81b057u : 0x81b079u) && site <= 0x81b089u));
        const bool action_record = (execute_turn && site >= 0x85cdaau && site <= 0x85ce20u) ||
            (party_command_phase && site >= 0x85cdfau && site <= 0x85ce20u);
        const bool publish_action = party_command_phase && site >= 0x8592ceu && site < 0x859326u;
        const bool action_work = execute_turn && site >= 0x85cd8cu && site < 0x85cdaau;
        BattleCommandHookOwner action_hook = action_record || action_work
            ? Lufia2DecompBattleActionCopyHookOwned : NULL;
        if (resolve_action)
            action_hook = Lufia2DecompBattleActionParameterHookOwned;
        if (action_clear)
            action_hook = continuation->owns_action_clear;
        if (action_hook && runtime->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, action_hook))
            continue;
        if (site == 0x85ec81u) {
            uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u);
            unsigned frame_depth = caller == 0x81cbf0u ? 5u : 3u;
            if (target_selected) {
                if (caller == 0x81d4e4u)
                    frame_depth = 8u;
                else if (caller == 0x81d19du)
                    frame_depth = 7u;
                else
                    frame_depth = 5u;
            }
            const bool action_frame = execute_turn &&
                ((caller == 0x818a5bu && cpu->S == command_stack - 22u && cpu->DB == 0x7eu) ||
                 (caller == 0x859664u && cpu->S == command_stack - 23u && cpu->DB == 0x85u));
            const bool party_display_frame = target_commit && caller == 0x81cb47u &&
                cpu->DB == 0x97u && (cpu->S == 0x1fd9u || cpu->S == 0x1fdcu) &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) == 0x5488a0u &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 7u) ==
                    (cpu->S == 0x1fd9u ? 0x01c188u : 0xff0088u);
            if (!action_frame && !party_display_frame && (cpu->S != stack - frame_depth || cpu->DB != 0x97u))
                return false;
            if (continuation->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, cpu->S, caller, cpu->DB))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site == 0x85ec94u || site == 0x85ec96u || site == 0x85ec98u) {
            if (!runtime->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                    Lufia2NativeCounterWaitHookOwned))
                return false;
            continue;
        }
        if (site >= 0x85ecdbu && site < 0x85ecefu) {
            if (continuation->run_queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc == site)
                return false;
            continue;
        }
        if (site == 0x81be58u && cpu->DB == 0x97u &&
            (cpu->S == 0x1fd6u || cpu->S == 0x1fd8u)) {
            const uint16_t return_slot = cpu->S + 1u;
            const uint16_t saved_return = cpu->ram[return_slot] | (uint16_t)cpu->ram[return_slot + 1u] << 8;
            if (saved_return != 0xcbb1u && saved_return != 0xcbdfu)
                return false;
            if (continuation->run_tile_block(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, 0x97u, saved_return))
                return true;
            if (*pc != (0x810000u | ((uint32_t)saved_return + 1u)))
                return false;
            continue;
        }
        if (site == 0x81cb99u) {
            if (continuation->resume_command_draw(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != site)
                continue;
        }
        if ((site == 0x81cb99u || site == 0x81cbb8u) &&
            runtime->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompCommandTileHookOwned))
            continue;
        if (site == 0x81cbb2u && runtime->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleCommandLoopHookOwned))
            continue;
        if ((site == 0x859ddau || site == 0x859df0u) && continuation->owns_turn_display &&
            runtime->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                continuation->owns_turn_display))
            continue;
        if (site == 0x80834cu && continuation->owns_multiply &&
            runtime->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                continuation->owns_multiply))
            continue;
        const BattleCommandChild child_target = BattleCommandChildTarget(site, cpu->S);
        if (child_target.entry) {
            const DirectFieldCallFlow child = runtime->run_call(cpu, pc, child_target.entry, child_target.frame_size,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_NEXT)
                cpu->PB = (uint8_t)(site >> 16);
            if (child == DIRECT_FIELD_CALL_FINISHED || runtime->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child != DIRECT_FIELD_CALL_NEXT && child != DIRECT_FIELD_CALL_HANDOFF)
                return false;
            continue;
        }
        const uint32_t first_party_site = party_selection ? 0x81ca88u : 0x81ca8bu;
        const bool party_command = party_command_phase &&
            ((site >= first_party_site && site <= 0x81cb47u) ||
             (site >= 0x81cc39u && site < 0x81cc93u));
        const bool command = (site >= 0x81c760u && site < 0x81c7fbu) ||
            (site >= 0x81cb48u && site <= 0x81cbf0u) ||
            (site >= 0x81cd3bu && site <= 0x81cef6u) ||
            publish_action || party_command ||
            (collective_selection && site >= 0x81c826u && site < 0x81c88cu) ||
            (formation_selection && site >= 0x81c88cu && site < 0x81c8a8u) ||
            (target_commit && site >= 0x81d004u && site <= 0x81d080u) ||
            site == 0x81cb76u || (site >= 0x818877u && site <= 0x8188d3u) ||
            (site >= 0x81890au && site <= 0x81895du);
        const bool upload = (site >= 0x859b0bu && site <= 0x859b21u) ||
            (site >= 0x859b67u && site <= 0x859b7du) ||
            (site >= 0x859c08u && site <= 0x859c1eu) ||
            (site >= 0x859c7bu && site <= 0x859ca8u) ||
            (site >= 0x859dd4u && site <= 0x859e04u) || site == 0x85ecefu;
        const bool render = (site >= 0x81dea9u && site <= 0x81dfa1u) ||
            (site >= 0x81e1b5u && site <= 0x81e38eu) ||
            (site >= 0x81e503u && site <= 0x81e592u) ||
            (site >= 0x81e808u && site <= 0x81e834u);
        const bool arithmetic = site >= 0x80834cu && site <= 0x80844fu;
        const bool refresh = continuation->is_turn_refresh_site &&
            continuation->is_turn_refresh_site(site);
        if (!(command || upload || render || arithmetic || refresh || action_record || action_work ||
                action_clear || action_prepare || action_dispatch || resolve_action || place_targets ||
                alternate_action_tail || scale_action))
            return false;
        if (render && runtime->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompCommandRenderingHookOwned))
            continue;
        if ((render || arithmetic || refresh) && runtime->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                Lufia2DecompBattleTurnSupportHookOwned))
            continue;
        if (!continuation->boundary_ready(cpu, site, 1u, *steps, cap,
                action_hook ? action_hook : render ? Lufia2DecompCommandRenderingHookOwned : NULL))
            return false;
        Interp816 registers = runtime->make_registers(cpu, site);
        Lufia2SpanEnableWordWrites(&registers);
        uint8_t opcode;
        if (BoundarySkipsInstruction(&registers) || !runtime->find_opcode(cpu, site, &opcode) ||
            opcode == 0xfcu || opcode == 0x40u ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || runtime->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || runtime->owner_crossed(cpu->S + 3u))))
            return false;
        runtime->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch,
            dynamic_epoch, NULL);
    }
    return true;
}
#endif
