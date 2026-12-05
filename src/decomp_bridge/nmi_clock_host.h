#ifndef LUFIA2_NMI_CLOCK_HOST_H
#define LUFIA2_NMI_CLOCK_HOST_H

#include "cpu_state.h"
#include "snes/interp816.h"

typedef struct NmiClockHost {
    uint64_t *apu_pending_master;
    uint64_t (*flush_threshold)(void);
    void (*flush_apu)(CpuState *);
    Interp816ReadHandler read;
    Interp816WriteHandler write;
} NmiClockHost;

extern const NmiClockHost lufia2_nmi_clock_host;

#endif
