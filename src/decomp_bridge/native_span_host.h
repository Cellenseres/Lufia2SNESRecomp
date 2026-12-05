#ifndef LUFIA2_NATIVE_SPAN_HOST_H
#define LUFIA2_NATIVE_SPAN_HOST_H

#include "cpu_state.h"
#include "snes/interp816.h"

typedef struct NativeSpanBusHost {
    int *timing_active;
    unsigned *transfer_cycles;
    uint64_t *transfer_master;
    Interp816ReadHandler read;
    Interp816WriteHandler write;
    Interp816WriteWordHandler write_word;
    void (*flush_apu)(CpuState *);
    Interp816ReadWordHandler read_word;
} NativeSpanBusHost;

extern const NativeSpanBusHost lufia2_native_span_bus;

#endif
