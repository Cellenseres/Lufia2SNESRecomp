#ifndef LUFIA2_MENU_MAP_RELOAD_H
#define LUFIA2_MENU_MAP_RELOAD_H

#include "map_graphics_continuation.h"

typedef bool (*MenuReloadEventTimer)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

bool Lufia2ResumeMenuMapReload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, MapDecompressionContinuation resume_decompression,
    MenuReloadEventTimer resume_event_timer);
bool Lufia2ResumeSelectFieldReload(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, MapDecompressionContinuation resume_decompression,
    MenuReloadEventTimer resume_event_timer);

#endif
