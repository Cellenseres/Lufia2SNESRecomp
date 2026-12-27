#pragma once

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

void Lufia2AchievementSetKey(const char *name);
const char *Lufia2AchievementKeyName(void);
bool Lufia2AchievementKeyAvailable(SDL_Scancode key);
bool Lufia2AchievementCaptureKey(const SDL_Event *event);
bool Lufia2AchievementShortcut(const SDL_Event *event, SDL_Gamepad *pad);

bool Lufia2AchievementMenuOpen(void);
int Lufia2AchievementMenuSelected(void);
void Lufia2AchievementMenuMove(int delta);
void Lufia2AchievementMenuClose(void);

#ifdef __cplusplus
}
#endif
