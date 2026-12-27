#include "unlock.h"
#include "effect.h"

#include <SDL3/SDL.h>

enum { MAX_RATE = 48000, DURATION_MS = 800 };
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

bool Lufia2UnlockSoundInit(int rate, const uint8_t *image, size_t size) {
    s_length = s_position = 0;
    SDL_SetAtomicInt(&s_pending, 0);
    if (!s_enabled)
        return true;
    if (rate <= 0 || rate > MAX_RATE)
        return false;

    int16_t mono[LUFIA2_EFFECT_FRAMES];
    if (!Lufia2RenderUnlockEffect(image, size, mono))
        return false;
    const SDL_AudioSpec source = {SDL_AUDIO_S16, 1, LUFIA2_EFFECT_RATE};
    const SDL_AudioSpec target = {SDL_AUDIO_S16, 1, rate};
    Uint8 *converted = NULL;
    int bytes = 0;
    if (!SDL_ConvertAudioSamples(&source, (const Uint8 *)mono, sizeof(mono),
                                 &target, &converted, &bytes))
        return false;
    const int lead = rate / 50;
    if (bytes > 0 && (size_t)bytes <= sizeof(s_chime) - lead * sizeof(*s_chime)) {
        SDL_memset(s_chime, 0, lead * sizeof(*s_chime));
        SDL_memcpy(s_chime + lead, converted, bytes);
        s_length = s_position = lead + bytes / (int)sizeof(*s_chime);
    }
    SDL_free(converted);
    return s_length > 0;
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
        const float duck = SDL_min(1.0f, SDL_min(progress * 40.0f, (1.0f - progress) * 1.6f));
        for (int channel = 0; channel < 2; ++channel) {
            const int sample = *stereo * (1.0f - 0.58f * duck) + s_chime[s_position];
            *stereo++ = (int16_t)SDL_clamp(sample, INT16_MIN, INT16_MAX);
        }
    }
}
