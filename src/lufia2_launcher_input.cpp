#include "lufia2_launcher_input.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_sdl3.h"
#include "lufia2_gamepad.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace {
constexpr Uint64 kListenMs = 5000;
constexpr int kStick = 16384;

/* Controllers that pressed a button or let go of the stick. Virtual devices
 * with an axis stuck at its limit never do, and must not move the focus. */
std::vector<SDL_JoystickID> s_used;
std::vector<SDL_JoystickID> s_pushed;
std::vector<SDL_Gamepad *> s_pads;
bool s_wait_for_release;
bool s_back_taken;
bool s_next_card;
bool s_stick[4];
Uint64 s_listen_end;
int s_listen_control;

void add_once(std::vector<SDL_JoystickID> &ids, SDL_JoystickID id) {
    if (std::find(ids.begin(), ids.end(), id) == ids.end())
        ids.push_back(id);
}

bool any_button_held() {
    for (SDL_Gamepad *pad : s_pads)
        for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; ++button)
            if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(button)))
                return true;
    return false;
}

/* ImGui moves the focus with the D-pad only. */
void move_with_stick(bool allowed) {
    static const ImGuiKey keys[4] = {
        ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_UpArrow, ImGuiKey_DownArrow};
    bool held[4] = {};
    for (SDL_Gamepad *pad : s_pads) {
        const int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
        const int y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
        const bool sideways = std::abs(x) > std::abs(y);
        held[0] |= sideways && x < -kStick;
        held[1] |= sideways && x > kStick;
        held[2] |= !sideways && y < -kStick;
        held[3] |= !sideways && y > kStick;
    }
    for (int i = 0; i < 4; ++i) {
        const bool down = allowed && held[i];
        if (down != s_stick[i])
            ImGui::GetIO().AddKeyEvent(keys[i], down);
        s_stick[i] = down;
    }
}

/* Closing a list over cards that pass the focus on leaves ImGui in the wrong
 * card, and the focus would jump to Play. */
void keep_focus_behind_popups() {
    static ImGuiWindow *window;
    static ImGuiID item;
    static bool was_open;
    ImGuiContext &g = *ImGui::GetCurrentContext();
    const bool open = g.OpenPopupStack.Size > 0;
    if (!open && was_open && window && window->WasActive && item &&
        g.NavCursorVisible && g.NavWindow != window) {
        ImGui::FocusWindow(window);
        ImGui::SetNavID(item, ImGuiNavLayer_Main, window->NavRootFocusScopeId, window->NavRectRel[0]);
        g.NavInitRequest = false;
        g.NavInitResult.ID = 0;
    }
    if (!open) {
        window = g.NavWindow;
        item = g.NavId;
    }
    was_open = open;
}
}

void Lufia2LauncherInputEvent(const SDL_Event *event) {
    if (event->type == SDL_EVENT_JOYSTICK_ADDED)
        Lufia2GamepadMapUnknown(event->jdevice.which);
    else if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        add_once(s_used, event->gbutton.which);
    else if (event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
             (event->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX ||
              event->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)) {
        const SDL_JoystickID id = event->gaxis.which;
        if (std::abs(event->gaxis.value) > kStick)
            add_once(s_pushed, id);
        else if (std::abs(event->gaxis.value) < kStick / 2 &&
                 std::find(s_pushed.begin(), s_pushed.end(), id) != s_pushed.end())
            add_once(s_used, id);
    }
}

bool Lufia2LauncherInputFrame(bool listening) {
    std::vector<SDL_Gamepad *> pads;
    for (SDL_JoystickID id : s_used)
        if (SDL_Gamepad *pad = SDL_GetGamepadFromID(id))
            pads.push_back(pad);
    if (pads != s_pads) {
        s_pads = pads;
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual,
                                      s_pads.data(), static_cast<int>(s_pads.size()));
    }
    /* The button that was just assigned must not press the focused control. */
    s_wait_for_release = listening || (s_wait_for_release && any_button_held());
    const bool allowed = !s_pads.empty() && !s_wait_for_release;
    move_with_stick(allowed);
    keep_focus_behind_popups();
    s_back_taken = ImGui::IsAnyItemActive() || ImGui::IsPopupOpen(
        nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    /* The launcher marks the focus from the start, but ImGui ignores the confirm
     * button until its own marker is on. */
    if (allowed && any_button_held())
        ImGui::SetNavCursorVisible(true);
    return allowed;
}

void Lufia2LauncherBeginCards() {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    if (!s_next_card || !g.NavWindow || !g.NavMoveScoringItems)
        return;
    ImRect from = g.NavWindow->InnerRect;
    if (g.NavMoveDir == ImGuiDir_Right)
        from.Min.x = from.Max.x;
    else
        from.Max.x = from.Min.x;
    g.NavScoringRect = from;
}

void Lufia2LauncherEndCards() {
    ImGuiContext &g = *ImGui::GetCurrentContext();
    const bool sideways = g.NavMoveDir == ImGuiDir_Left || g.NavMoveDir == ImGuiDir_Right;
    s_next_card = !s_next_card && sideways && g.NavWindow && g.NavId &&
                  g.OpenPopupStack.Size == 0 && ImGui::NavMoveRequestButNoResultYet();
    if (s_next_card)
        ImGui::NavMoveRequestForward(g.NavMoveDir, g.NavMoveClipDir, g.NavMoveFlags, g.NavMoveScrollFlags);
}

bool Lufia2LauncherBackPressed() {
    return !s_back_taken && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
}

bool Lufia2LauncherListenExpired(bool listening, int control) {
    const Uint64 now = SDL_GetTicks();
    if (!listening) {
        s_listen_end = 0;
        return false;
    }
    if (!s_listen_end || control != s_listen_control) {
        s_listen_end = now + kListenMs;
        s_listen_control = control;
    }
    return now >= s_listen_end;
}

int Lufia2LauncherListenSeconds() {
    const Uint64 now = SDL_GetTicks();
    return now < s_listen_end ? static_cast<int>((s_listen_end - now + 999) / 1000) : 0;
}
