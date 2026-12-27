#include "unlock.h"

#include <SDL3/SDL.h>

enum { MAX_RATE = 48000, DURATION_MS = 900 };
static int16_t s_chime[MAX_RATE * DURATION_MS / 1000];
static int s_length, s_position;
static SDL_AtomicInt s_pending;
static bool s_enabled = true;

bool Lufia2UnlockSoundEnabled(void) {
    return s_enabled;
}

void Lufia2UnlockSetSoundEnabled(bool enabled) {
    s_enabled = enabled;
}

static float Bell(float t) {
    if (t <= 0.0f)
        return 0.0f;
    const float phase = t * 2.0f * SDL_PI_F;
    const float attack = SDL_min(t * 250.0f, 1.0f);
    return attack * (SDL_sinf(phase * 1046.0f) * SDL_expf(-7.5f * t) +
                     SDL_sinf(phase * 1569.0f) * SDL_expf(-10.0f * t) * 0.55f +
                     SDL_sinf(phase * 2711.0f) * SDL_expf(-17.0f * t) * 0.32f);
}

void Lufia2UnlockSoundInit(int rate) {
    s_length = rate > 0 && rate <= MAX_RATE ? rate * DURATION_MS / 1000 : 0;
    s_position = s_length;
    SDL_SetAtomicInt(&s_pending, 0);
    for (int i = 0; i < s_length; ++i) {
        const float t = (float)i / rate;
        const float shimmer = Bell(t - 0.025f) + 0.65f * Bell((t - 0.098f) * 1.502f);
        s_chime[i] = (int16_t)(shimmer * 4100.0f * (1.0f - t / 0.9f));
    }
}

void Lufia2UnlockPlaySound(void) {
    if (s_enabled)
        SDL_SetAtomicInt(&s_pending, 1);
}

/* The audio thread owns the cursor. Fade the game mix before the first strike
 * and restore it gradually, leaving the final volume control to the host. */
void Lufia2UnlockMix(int16_t *stereo, int frames) {
    if (SDL_GetAtomicInt(&s_pending) && SDL_SetAtomicInt(&s_pending, 0))
        s_position = 0;
    for (int i = 0; i < frames && s_position < s_length; ++i, ++s_position) {
        const float progress = (float)s_position / s_length;
        const float duck = SDL_min(1.0f, SDL_min(progress * 36.0f, (1.0f - progress) * 1.5f));
        for (int channel = 0; channel < 2; ++channel) {
            const int sample = *stereo * (1.0f - 0.58f * duck) + s_chime[s_position];
            *stereo++ = (int16_t)SDL_clamp(sample, INT16_MIN, INT16_MAX);
        }
    }
}
