#ifndef LUFIA2_MAP_GRAPHICS_CONTINUATION_H
#define LUFIA2_MAP_GRAPHICS_CONTINUATION_H

#include "cpu_state.h"

typedef bool (*MapDecompressionContinuation)(CpuState *, uint32_t *, long *,
    uint64_t *, uint64_t *, int *);

bool Lufia2ResumeDirectMapTilesetUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeDirectMapObjectPass(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeDirectMapReloadClears(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    MapDecompressionContinuation resume_decompression);

#endif
