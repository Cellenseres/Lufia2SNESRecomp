#ifndef LUFIA2_MAP_RELOAD_DECOMPRESSION_H
#define LUFIA2_MAP_RELOAD_DECOMPRESSION_H

#include "direct_continuation_runtime.h"

typedef struct MapReloadDecompressionHost {
    bool (*ready)(void);
    bool (*owns_hook)(uint32_t, InterpPreOpcodeHook);
} MapReloadDecompressionHost;

bool Lufia2ResumeMapReloadDecompression(const MapReloadDecompressionHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif
