#include "client.h"
#include "menu.h"
#include "credentials.h"
#include "unlock.h"
#include "lufia2_game_data.h"

#include "imgui.h"

static char s_password[256];
static bool s_capturing;
static bool s_key_conflict;

bool Lufia2AchievementCaptureKey(const SDL_Event *event) {
    if (!s_capturing)
        return false;
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
        event->type == SDL_EVENT_WINDOW_FOCUS_LOST ||
        event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        s_capturing = false;
    if (event->type != SDL_EVENT_KEY_DOWN)
        return false;
    if (event->key.repeat)
        return true;

    const SDL_Scancode key = event->key.scancode;
    if (key == SDL_SCANCODE_BACKSPACE)
        Lufia2AchievementSetKey("None");
    else if (key != SDL_SCANCODE_ESCAPE) {
        if ((event->key.mod & (SDL_KMOD_SHIFT | SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) ||
            !Lufia2AchievementKeyAvailable(key)) {
            s_key_conflict = true;
            return true;
        }
        Lufia2AchievementSetKey(SDL_GetScancodeName(key));
    }
    s_capturing = false;
    return true;
}

void Lufia2AchievementsClearPassword(void) {
    Lufia2ClearSecret(s_password, sizeof(s_password));
}

void Lufia2AchievementsDrawSettings(void) {
    static char username[64];
    static bool remember;
    ImGui::PushID("retroachievements");
    const char *user = Lufia2AchievementsUser();
    if (user)
        ImGui::Text("Signed in as %s (Casual mode)", user);
    else if (!Lufia2AchievementsSigningIn())
        ImGui::TextWrapped("Sign in to earn achievements in Casual mode.");
    if (Lufia2LanguageIsJapanese()) {
        ImGui::TextWrapped("Achievements aren't available for the Japanese version yet.");
    } else if (Lufia2FrueEnabled()) {
        Lufia2FruePatch patch = Lufia2FrueSelected();
        if (patch == LUFIA2_FRUE_82 && Lufia2FoomyEnabled() &&
            Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_FOOMY))
            patch = LUFIA2_FRUE_FOOMY;
        if (!Lufia2AchievementsHasPatchHash(patch))
            ImGui::TextWrapped("Choose US ROM next to Frue Lufia to check your patch.");
    }
    if (user) {
        if (ImGui::Button("Sign out")) {
            Lufia2AchievementsLogout();
            username[0] = 0;
            remember = false;
        }
    } else if (Lufia2AchievementsSigningIn()) {
        ImGui::TextUnformatted("Signing in...");
    } else {
        ImGui::InputText("Username", username, sizeof(username));
        bool enter = ImGui::InputText("Password", s_password, sizeof(s_password),
                                      ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::Checkbox("Remember me on this device", &remember);
        bool ready = username[0] && s_password[0];
        ImGui::BeginDisabled(!ready);
        if ((ImGui::Button("Sign in") || enter) && ready) {
            Lufia2AchievementsLogin(username, s_password, remember);
            Lufia2AchievementsClearPassword();
        }
        ImGui::EndDisabled();
        if (Lufia2AchievementsHasToken() && ImGui::Button("Forget saved login"))
            Lufia2AchievementsLogout();
    }
    if (const char *message = Lufia2AchievementsStatus())
        ImGui::TextWrapped("%s", message);
    bool sound = Lufia2UnlockSoundEnabled();
    if (ImGui::Checkbox("Play achievement sound", &sound))
        Lufia2UnlockSetSoundEnabled(sound);
    ImGui::TextUnformatted("Achievement list");
    ImGui::SameLine();
    const char *binding = Lufia2AchievementKeyName();
    if (ImGui::Button(s_capturing ? "Press a key..." : binding, ImVec2(110, 0))) {
        s_capturing = true;
        s_key_conflict = false;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("or L3");
    if (s_capturing)
        ImGui::TextWrapped("%s", s_key_conflict ? "Choose a single unused key." :
                           "Esc cancels. Backspace clears the shortcut.");
    else if (SDL_strcmp(binding, "None") && !Lufia2AchievementKeyAvailable(SDL_GetScancodeFromName(binding)))
        ImGui::TextWrapped("This key is already in use. Choose another key.");
    ImGui::PopID();
}
