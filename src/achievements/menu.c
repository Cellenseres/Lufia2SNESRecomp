#include "desktop/sdl_compat.h"
#include "menu.h"
#include "client.h"
#include "common/keybinds.h"
#include "config.h"
#include "lufia2_overlay_ui.h"

#include <string.h>

static SDL_Scancode s_key = SDL_SCANCODE_F10;
static int s_selected = -1;

void Lufia2AchievementSetKey(const char *name) {
    if (!name)
        s_key = SDL_SCANCODE_F10;
    else if (!SDL_strcasecmp(name, "None"))
        s_key = SDL_SCANCODE_UNKNOWN;
    else {
        s_key = SDL_GetScancodeFromName(name);
        if (!s_key)
            s_key = SDL_SCANCODE_F10;
    }
}

const char *Lufia2AchievementKeyName(void) {
    return s_key ? SDL_GetScancodeName(s_key) : "None";
}

bool Lufia2AchievementKeyAvailable(SDL_Scancode key) {
    if (!key || key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_BACKSPACE ||
        (key >= SDL_SCANCODE_LCTRL && key <= SDL_SCANCODE_RGUI))
        return false;
    const char *name = SDL_GetScancodeName(key);
    if (!name || !*name || strpbrk(name, "#;"))
        return false;
    for (int i = 0; i < recompui_keybinds_button_count(); i++)
        if (recompui_keybinds_get_button(1, i) == key)
            return false;

    /* Old configurations still map F1 through F10 to disabled slot shortcuts. */
    const int cmd = FindCmdForSdlKey(SDL_GetKeyFromScancode(key, 0, false), 0);
    return cmd == kKeys_Null || (cmd >= kKeys_Load && cmd <= kKeys_Save_Last);
}

bool Lufia2AchievementShortcut(const SDL_Event *event, SDL_Gamepad *pad) {
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        return pad && event->gbutton.which == SDL_GetGamepadID(pad) &&
               event->gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK;

    return event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat &&
           event->key.scancode == s_key &&
           !(event->key.mod & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) &&
           Lufia2AchievementKeyAvailable(s_key);
}

bool Lufia2AchievementMenuOpen(void) {
    if (s_selected >= 0)
        return true;
    if (Lufia2AchievementsSigningIn() || Lufia2AchievementsConnecting())
        Lufia2OverlayUiPush("Connecting to RetroAchievements", 1800);
    else if (!Lufia2AchievementsUser())
        Lufia2OverlayUiPush("Sign in to RetroAchievements in Settings", 2200);
    else if (!Lufia2AchievementsCount() || !Lufia2AchievementsOpenList())
        Lufia2OverlayUiPush("Achievements unavailable", 1800);
    else {
        s_selected = 0;
        return true;
    }
    return false;
}

int Lufia2AchievementMenuSelected(void) {
    return s_selected;
}

void Lufia2AchievementMenuMove(int delta) {
    const int count = (int)Lufia2AchievementsCount();
    if (s_selected >= 0 && count > 0)
        s_selected = (s_selected + delta + count) % count;
}

void Lufia2AchievementMenuClose(void) {
    Lufia2AchievementsCloseList();
    s_selected = -1;
}
