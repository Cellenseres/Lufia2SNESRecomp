#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { LUFIA2_BADGE_SIZE = 24, LUFIA2_UNLOCK_MS = 5000 };

typedef struct {
    char title[128];
    char description[512];
    const uint32_t *badge;
    unsigned points;
    unsigned elapsed_ms;
    bool preview;
} Lufia2Unlock;

struct rc_client_achievement_t;
void Lufia2UnlockEnqueue(const struct rc_client_achievement_t *achievement, bool preview);
bool Lufia2UnlockPending(void);
const Lufia2Unlock *Lufia2UnlockCurrent(void);
void Lufia2UnlockClear(void);

bool Lufia2UnlockSoundEnabled(void);
void Lufia2UnlockSetSoundEnabled(bool enabled);
bool Lufia2UnlockSoundInit(int rate, const uint8_t *image, size_t size);
void Lufia2UnlockPlaySound(void);
void Lufia2UnlockMix(int16_t *stereo, int frames);

#ifdef __cplusplus
}
#endif
