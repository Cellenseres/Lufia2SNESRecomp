#include "field_map_routes.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "actor_record_continuation.h"
#include "direct_continuation_runtime.h"
#include "map_reload_presentation.h"

FieldMapRouteFlow Lufia2RouteFieldMap(const FieldMapRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc >= 0x808eefu && *pc <= 0x808f92u) {
        if (host->resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
            return FIELD_MAP_ROUTE_FINISHED;
        if (host->resume_palette_upload(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
                write_epoch, dynamic_epoch, result))
            return FIELD_MAP_ROUTE_FINISHED;
        if (*pc != 0x80f24fu && (*pc < 0x80f05cu || *pc >= 0x80f081u))
            return FIELD_MAP_ROUTE_INCOMPLETE;
    }
    if (*pc >= 0x80f05cu && *pc < 0x80f081u) {
        if (Lufia2ResumeDirectMapTilesetUpload(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
                write_epoch, dynamic_epoch, result))
            return FIELD_MAP_ROUTE_FINISHED;
        if (*pc != 0x80f081u)
            return FIELD_MAP_ROUTE_INCOMPLETE;
    }
    if ((*pc >= 0x80f081u && *pc <= 0x80f1eeu) || (*pc >= 0x83abe9u && *pc <= 0x83abf3u)) {
        if (Lufia2ResumeDirectMapObjectPass(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
                write_epoch, dynamic_epoch, result))
            return FIELD_MAP_ROUTE_FINISHED;
        if (*pc < 0x80f1f0u || *pc > 0x80f2f2u)
            return FIELD_MAP_ROUTE_INCOMPLETE;
    }
    if ((*pc >= 0x80f1f0u && *pc <= 0x80f2f2u) || (*pc >= 0x80f338u && *pc <= 0x80f35au)) {
        if (host->resume_scene_palette(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
                write_epoch, dynamic_epoch, result))
            return FIELD_MAP_ROUTE_FINISHED;
    }
    if (Lufia2ResumeMapReloadPresentation(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result, Lufia2ResumeActorRecord))
        return FIELD_MAP_ROUTE_FINISHED;
    if (host->resume_reload_caller && *pc >= 0x83859au && *pc <= 0x8385cdu) {
        const bool finished = host->resume_reload_caller(cpu, pc, steps, lufia2_direct_continuation_runtime.step_cap(),
            write_epoch, dynamic_epoch, result);
        return finished ? FIELD_MAP_ROUTE_FINISHED : FIELD_MAP_ROUTE_INCOMPLETE;
    }
    return FIELD_MAP_ROUTE_CONTINUE;
}
#endif
