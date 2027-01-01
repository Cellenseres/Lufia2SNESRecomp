#pragma once

#include <SDL3/SDL.h>

void Lufia2LauncherInputEvent(const SDL_Event *event);

/* Hands the controllers to ImGui. Returns false while they must not move the
 * focus. Call it once per frame, after the launcher opened new controllers. */
bool Lufia2LauncherInputFrame(bool listening);

/* ImGui only moves sideways between controls at the same height. When there is
 * none, these two repeat the move towards the next card. */
void Lufia2LauncherBeginCards();
void Lufia2LauncherEndCards();

/* The B button leaves a page, unless it just closed a list or a dialog. */
bool Lufia2LauncherBackPressed();

/* A phone or a couch has no Esc key to stop waiting for a button. */
bool Lufia2LauncherListenExpired(bool listening, int control);
int Lufia2LauncherListenSeconds();
