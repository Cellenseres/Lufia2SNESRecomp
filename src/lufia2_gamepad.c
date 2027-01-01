#include "desktop/sdl_compat.h"
#include "lufia2_gamepad.h"

#include "config.h"
#include "snesrecomp_platform/host_boot.h"

#include <stdio.h>

enum {
    MAX_PADS = 16,
    TRIGGER_PRESSED = 16384,
    STICK_LEFT = kGamepadBtn_Count,
    STICK_RIGHT,
    STICK_UP,
    STICK_DOWN,
    FIRST_ANALOG = kGamepadBtn_L2,
};

_Static_assert((int)kGamepadBtn_A == (int)SDL_GAMEPAD_BUTTON_SOUTH &&
               (int)kGamepadBtn_DpadRight == (int)SDL_GAMEPAD_BUTTON_DPAD_RIGHT &&
               (int)kGamepadBtn_DpadRight + 1 == (int)FIRST_ANALOG,
               "config.h and SDL list the buttons in the same order");

typedef struct {
    SDL_Gamepad *handle;
    /* Controls that have been down since the controller was opened. A stuck
     * axis or the button that pressed Play must not reach the game. */
    uint32_t stuck;
} Pad;

static Pad s_pads[MAX_PADS];

/* In the order of the Controls line in config.ini. */
static const uint16_t kSnesButtons[] = {
    SNESRECOMP_PAD_UP, SNESRECOMP_PAD_DOWN, SNESRECOMP_PAD_LEFT, SNESRECOMP_PAD_RIGHT,
    SNESRECOMP_PAD_SELECT, SNESRECOMP_PAD_START, SNESRECOMP_PAD_A, SNESRECOMP_PAD_B,
    SNESRECOMP_PAD_X, SNESRECOMP_PAD_Y, SNESRECOMP_PAD_L, SNESRECOMP_PAD_R,
};

void Lufia2GamepadMapUnknown(SDL_JoystickID id) {
    if (SDL_IsGamepad(id))
        return;
    switch (SDL_GetJoystickTypeForID(id)) {
    case SDL_JOYSTICK_TYPE_WHEEL:
    case SDL_JOYSTICK_TYPE_FLIGHT_STICK:
    case SDL_JOYSTICK_TYPE_THROTTLE:
    case SDL_JOYSTICK_TYPE_GUITAR:
    case SDL_JOYSTICK_TYPE_DRUM_KIT:
        return;
    default:
        break;
    }

    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    if (!joystick)
        return;
#if defined(__ANDROID__)
    /* Android numbers plain buttons from 20 and turns the hat into buttons. */
    const int first = 20;
    const char *dpad = "dpup:b11,dpdown:b12,dpleft:b13,dpright:b14,";
#else
    const int first = 0;
    const char *dpad = SDL_GetNumJoystickHats(joystick) > 0
        ? "dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2," : "";
#endif
    const int buttons = SDL_GetNumJoystickButtons(joystick) - first;
    const bool sticks = SDL_GetNumJoystickAxes(joystick) >= 2;
    SDL_CloseJoystick(joystick);
    if (buttons < 4 || (!sticks && !*dpad))
        return;

    static const char *const kOrder[] = {
        "x", "a", "b", "y", "leftshoulder", "rightshoulder",
        "lefttrigger", "righttrigger", "back", "start", "leftstick", "rightstick",
    };
    char guid[33], mapping[512];
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(id), guid, sizeof(guid));
    const char *name = SDL_GetJoystickNameForID(id);
    char label[64];
    SDL_strlcpy(label, name && *name ? name : "Controller", sizeof(label));
    for (char *c = label; *c; c++)
        if (*c == ',')
            *c = ' ';
    SDL_snprintf(mapping, sizeof(mapping), "%s,%s,%s%s", guid, label, dpad,
                 sticks ? "leftx:a0,lefty:a1," : "");
    for (int i = 0; i < buttons && i < (int)SDL_arraysize(kOrder); i++) {
        char entry[32];
        SDL_snprintf(entry, sizeof(entry), "%s:b%d,", kOrder[i], first + i);
        SDL_strlcat(mapping, entry, sizeof(mapping));
    }
    if (SDL_AddGamepadMapping(mapping) >= 0)
        fprintf(stderr, "[input] usual layout for unknown controller: %s\n", label);
}

static void Open(SDL_JoystickID id) {
    Pad *unused = NULL;
    for (int i = 0; i < MAX_PADS; i++) {
        if (s_pads[i].handle && SDL_GetGamepadID(s_pads[i].handle) == id)
            return;
        if (!s_pads[i].handle && !unused)
            unused = &s_pads[i];
    }
    if (!unused || !(unused->handle = SDL_OpenGamepad(id)))
        return;
    unused->stuck = UINT32_MAX;
    const char *name = SDL_GetGamepadName(unused->handle);
    fprintf(stderr, "[input] gamepad: %s\n", name ? name : "(unknown)");
}

void Lufia2GamepadOpenAll(void) {
    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    for (int i = 0; ids && i < count; i++) {
        Lufia2GamepadMapUnknown(ids[i]);
        if (SDL_IsGamepad(ids[i]))
            Open(ids[i]);
    }
    SDL_free(ids);
}

void Lufia2GamepadCloseAll(void) {
    for (int i = 0; i < MAX_PADS; i++) {
        if (s_pads[i].handle)
            SDL_CloseGamepad(s_pads[i].handle);
        s_pads[i].handle = NULL;
    }
}

void Lufia2GamepadHandleEvent(const SDL_Event *event) {
    if (event->type == SDL_EVENT_JOYSTICK_ADDED) {
        Lufia2GamepadMapUnknown(event->jdevice.which);
    } else if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        Open(event->gdevice.which);
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (int i = 0; i < MAX_PADS; i++) {
            if (s_pads[i].handle && SDL_GetGamepadID(s_pads[i].handle) == event->gdevice.which) {
                SDL_CloseGamepad(s_pads[i].handle);
                s_pads[i].handle = NULL;
            }
        }
    }
}

static uint32_t Held(Pad *pad, int deadzone) {
    SDL_Gamepad *handle = pad->handle;
    uint32_t held = 0;
    for (int i = 0; i < FIRST_ANALOG; i++)
        if (SDL_GetGamepadButton(handle, (SDL_GamepadButton)i))
            held |= 1u << i;
    if (SDL_GetGamepadAxis(handle, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > TRIGGER_PRESSED)
        held |= 1u << kGamepadBtn_L2;
    if (SDL_GetGamepadAxis(handle, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > TRIGGER_PRESSED)
        held |= 1u << kGamepadBtn_R2;
    const Sint16 x = SDL_GetGamepadAxis(handle, SDL_GAMEPAD_AXIS_LEFTX);
    const Sint16 y = SDL_GetGamepadAxis(handle, SDL_GAMEPAD_AXIS_LEFTY);
    if (x < -deadzone) held |= 1u << STICK_LEFT;
    if (x >  deadzone) held |= 1u << STICK_RIGHT;
    if (y < -deadzone) held |= 1u << STICK_UP;
    if (y >  deadzone) held |= 1u << STICK_DOWN;
    pad->stuck &= held;
    return held & ~pad->stuck;
}

uint32_t Lufia2GamepadRead(int deadzone) {
    if (deadzone < 0 || deadzone > 32767)
        deadzone = 10000;
    uint32_t input = 0;
    for (int i = 0; i < MAX_PADS; i++) {
        if (!s_pads[i].handle)
            continue;
        const uint32_t held = Held(&s_pads[i], deadzone);
        for (int button = 0; button < kGamepadBtn_Count; button++) {
            if (!(held & (1u << button)))
                continue;
            const int cmd = FindCmdForGamepadButton(button, held);
            if (cmd >= kKeys_Controls && cmd <= kKeys_Controls_Last)
                input |= kSnesButtons[cmd - kKeys_Controls];
        }
        if (held & (1u << STICK_LEFT))  input |= SNESRECOMP_PAD_LEFT;
        if (held & (1u << STICK_RIGHT)) input |= SNESRECOMP_PAD_RIGHT;
        if (held & (1u << STICK_UP))    input |= SNESRECOMP_PAD_UP;
        if (held & (1u << STICK_DOWN))  input |= SNESRECOMP_PAD_DOWN;
    }
    return input;
}

bool Lufia2GamepadRewindHeld(void) {
    for (int i = 0; i < MAX_PADS; i++)
        if (s_pads[i].handle &&
            SDL_GetGamepadButton(s_pads[i].handle, SDL_GAMEPAD_BUTTON_BACK) &&
            SDL_GetGamepadButton(s_pads[i].handle, SDL_GAMEPAD_BUTTON_RIGHT_STICK))
            return true;
    return false;
}
