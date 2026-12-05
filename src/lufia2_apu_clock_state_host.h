#ifndef LUFIA2_APU_CLOCK_STATE_HOST_H
#define LUFIA2_APU_CLOCK_STATE_HOST_H

#include <stdbool.h>

struct RtlApuFrameClock;

typedef struct Lufia2ApuClockStateHost {
    struct RtlApuFrameClock *clock;
    bool *extended_timing;
} Lufia2ApuClockStateHost;

extern const Lufia2ApuClockStateHost lufia2_apu_clock_state_host;

#endif
