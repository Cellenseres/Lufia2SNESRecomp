#include "field_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "actor_record_continuation.h"

bool Lufia2RunFieldContinuation(const FieldContinuationHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const FieldFramePreludeFlow prelude = Lufia2RunFieldFramePrelude(&host->prelude, cpu, pc, steps,
        write_epoch, dynamic_epoch, result);
    if (prelude != FIELD_FRAME_PRELUDE_CONTINUE)
        return prelude == FIELD_FRAME_PRELUDE_FINISHED;
    const FieldRegionRouteFlow region = Lufia2RunFieldRegionRoutes(&host->region, cpu, pc, steps,
        write_epoch, dynamic_epoch, result);
    if (region != FIELD_REGION_ROUTE_CONTINUE)
        return region == FIELD_REGION_ROUTE_FINISHED;
    if (*pc >= 0x83ae00u && *pc < 0x83b100u && host->route_fade) {
        const FieldFadeFlow fade = host->route_fade(&host->fade, cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (fade != FIELD_FADE_CONTINUE)
            return fade == FIELD_FADE_FINISHED;
    }
    if (Lufia2FieldStatusItemRequestMatches(cpu, *pc) && host->resume_status_item)
        return host->resume_status_item(host->region.frame_tail, cpu, pc, steps,
            write_epoch, dynamic_epoch, result);
    if (*pc == 0x83ab4fu)
        Lufia2ResumeNestedActorRecord(cpu, pc, steps, write_epoch, dynamic_epoch);
    if (host->dispatch_player && Lufia2FieldPlayerPage(*pc)) {
        const FieldPlayerFlow player = host->dispatch_player(cpu, pc, steps, write_epoch, dynamic_epoch, result);
        if (player != FIELD_PLAYER_DECLINED)
            return player == FIELD_PLAYER_FINISHED;
    }
    if (*pc == 0x83bc20u && host->resume_player_epilogue &&
        host->resume_player_epilogue(host->run_actor_slots, cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc == 0x838081u && host->resume_frame_services &&
        host->resume_frame_services(cpu, pc, steps, write_epoch, dynamic_epoch, result))
        return true;
    if (host->run_screen) {
        const FieldScreenRouteFlow screen = host->run_screen(&host->screen, cpu, pc, steps,
            write_epoch, dynamic_epoch, result);
        if (screen != FIELD_SCREEN_ROUTE_CONTINUE)
            return screen == FIELD_SCREEN_ROUTE_FINISHED;
    }
    return host->contact.contact && Lufia2RunFieldContactRoutes(&host->contact, cpu, pc, steps, write_epoch, dynamic_epoch, result);
}
#endif
