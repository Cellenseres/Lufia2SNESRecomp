#ifndef LUFIA2_FIELD_MAP_ROUTES_H
#define LUFIA2_FIELD_MAP_ROUTES_H

#include "map_graphics_continuation.h"

typedef bool (*FieldMapTimedContinuation)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef enum FieldMapRouteFlow {
    FIELD_MAP_ROUTE_CONTINUE,
    FIELD_MAP_ROUTE_INCOMPLETE,
    FIELD_MAP_ROUTE_FINISHED,
} FieldMapRouteFlow;

typedef struct FieldMapRouteHost {
    MapDecompressionContinuation resume_decompression;
    FieldMapTimedContinuation resume_palette_upload;
    FieldMapTimedContinuation resume_scene_palette;
    FieldMapTimedContinuation resume_reload_caller;
} FieldMapRouteHost;

FieldMapRouteFlow Lufia2RouteFieldMap(const FieldMapRouteHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
