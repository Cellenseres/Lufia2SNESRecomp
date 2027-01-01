#ifndef LUFIA2_GAMEPAD_H
#define LUFIA2_GAMEPAD_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Gives a controller without a known layout a usual one, so it can be used and
 * rebound like any other. */
void Lufia2GamepadMapUnknown(SDL_JoystickID id);

/* Every connected controller plays; the game has a single player. */
void Lufia2GamepadOpenAll(void);
void Lufia2GamepadCloseAll(void);
void Lufia2GamepadHandleEvent(const SDL_Event *event);

/* SNES pad bits of all controllers, with the buttons chosen in the launcher. */
uint32_t Lufia2GamepadRead(int deadzone);
bool Lufia2GamepadRewindHeld(void);

#ifdef __cplusplus
}
#endif

#endif
