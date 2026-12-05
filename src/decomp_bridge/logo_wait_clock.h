#ifndef LUFIA2_LOGO_WAIT_CLOCK_H
#define LUFIA2_LOGO_WAIT_CLOCK_H

#include "cpu_state.h"
#include "snes/interp816.h"

typedef struct LogoWaitHost {
    const int *bridge_depth;
    const int *bus_timing_active;
    const uint64_t *deadline;
    uint64_t *read_epoch;
    uint64_t *apu_pending_master;
    bool (*blocked_by_hook)(void);
    unsigned (*region_speed)(uint32_t);
    uint8_t (*read)(void *, uint32_t);
    void (*flush_apu)(CpuState *);
} LogoWaitHost;

bool Lufia2ApplyLogoWaitBatch(CpuState *cpu, Interp816 *registers, long *steps,
    long step_cap, const LogoWaitHost *host);
bool Lufia2RunLogoWaitBatch(CpuState *, Interp816 *, long *, long);
uint64_t lufia2_logo_wait_pairs_count(void);

#endif
