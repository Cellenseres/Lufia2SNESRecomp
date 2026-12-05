#ifndef LUFIA2_SOUND_CLOCK_HOST_H
#define LUFIA2_SOUND_CLOCK_HOST_H

#include <stdbool.h>
#include <stdint.h>

typedef struct Lufia2SoundClockHost {
    const double *apu_per_master;
    bool (*record_continuous_read)(uint32_t, uint8_t);
} Lufia2SoundClockHost;

extern const Lufia2SoundClockHost lufia2_sound_clock_host;

#endif
