#include "battle_effect_frame.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "battle_effect_routes.h"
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

#endif
