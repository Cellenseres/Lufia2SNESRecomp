#pragma once

#include <stdbool.h>
#include <stdint.h>

/* SNES pad bits held on the touch controls. */
uint32_t Lufia2AndroidTouchButtons(void);
bool Lufia2AndroidTurboHeld(void);
/* True once per tap on the menu button. */
bool Lufia2AndroidTakeMenuTap(void);
void Lufia2AndroidSetGameRunning(bool running);
