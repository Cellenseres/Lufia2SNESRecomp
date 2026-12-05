#include "battle_effect_frame.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_counter_continuation.h"
#include "battle_effect_routes.h"
#include "native_rom_control.h"
#include "direct_continuation_runtime.h"

bool Lufia2ResumeBattleEffectFrame(const BattleEffectFrameHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!Lufia2BattleEffectFrameReady(cpu, *pc))
        return false;
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const long cap = timing->step_cap();
    const DirectFieldCallFlow sprites = timing->run_call(cpu, pc, 0x818e92u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, host->effect_call);
    if (sprites == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const BattleUploadRequestsHost *uploads = host->upload_requests;
    if (Lufia2RunBattleUploadRequests(uploads, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result) ||
        Lufia2RunBattleBackgroundFlags(uploads, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x818b95u &&
        Lufia2RunBattleBackgroundFlags(uploads, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x818bbdu)
        return false;
    const DirectFieldCallFlow rebuilt = timing->run_call(cpu, pc, 0x858a2fu, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, host->effect_call);
    if (rebuilt == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (rebuilt == DIRECT_FIELD_CALL_NEXT &&
        Lufia2RunBattleSpriteRefreshRequest(uploads, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x818bc7u || !host->bounce_ready())
        return false;
    const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, host->effect_call);
    if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (frame != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (host->owner_upkeep && *pc == 0x85ec81u &&
        host->owner_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (host->frame_upkeep && cpu->ram && cpu->S <= 0x1ffcu &&
        host->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, cpu->S, 0x818bcau, 0x7eu))
        return true;
    return host->counter_wait_owned && (*pc == 0x85ec94u || *pc == 0x85ec96u) &&
        timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->counter_wait_owned) &&
        timing->finish_wait(cpu, *pc, *steps, cap, result);
}


bool Lufia2ResumeBattleActorPrelude(const BattleEffectFrameHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    const long cap = timing->step_cap();
    if (*pc != 0x818a5cu || !cpu->ram || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        (stack != 0x1fc9u && stack != 0x1fccu && stack != 0x1fcdu) ||
        cpu->ram[stack + 1u] != 0x97u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result, *pc, 0x818a5fu))
        return true;
    if (cpu->DB != 0x81u || cpu->S != stack - 1u)
        return false;

    static const struct { uint32_t site, target; uint8_t frame_size; } calls[] = {
        {0x818a5fu, 0x81c2fbu, 2u}, {0x818a62u, 0x81c30eu, 2u},
        {0x818a66u, 0x859aaau, 3u}, {0x818a6au, 0x858a2fu, 3u},
        {0x818a6eu, 0x859abcu, 3u},
    };
    for (unsigned index = 0u; index < sizeof calls / sizeof calls[0]; ++index) {
        if (*pc == 0x818a65u &&
            timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                result, 0x818a65u, 0x818a66u))
            return true;
        if (*pc != calls[index].site)
            return false;
        const DirectFieldCallFlow child = timing->run_call(cpu, pc, calls[index].target,
            calls[index].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
            Lufia2DecompRunAotCallSite);
        if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (child != DIRECT_FIELD_CALL_NEXT)
            return false;
    }
    if (*pc != 0x818a72u || cpu->S != stack || cpu->DB != 0x7eu)
        return false;
    const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunAotCallSite);
    if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (frame != DIRECT_FIELD_CALL_HANDOFF)
        return false;
    if (host->frame_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack - 3u, 0x818a75u, 0x7eu))
        return true;
    return FinishBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
        host->counter_wait_owned);
}
#endif
