#include "client.h"
#include "credentials.h"
#include "lufia2_game_data.h"

#include "imgui.h"

static char s_password[256];

void Lufia2AchievementsClearPassword(void) {
    Lufia2ClearSecret(s_password, sizeof(s_password));
}

void Lufia2AchievementsDrawSettings(void) {
    static char username[64];
    static bool remember;
    ImGui::PushID("retroachievements");
    ImGui::TextWrapped("Casual mode only. Sign in to sync unlocks and share your game activity.");
    if (Lufia2LanguageIsJapanese()) {
        ImGui::TextWrapped("The Japanese program uses a separate memory layout and has no linked set yet.");
    } else if (Lufia2FrueEnabled()) {
        Lufia2FruePatch patch = Lufia2FrueSelected();
        if (patch == LUFIA2_FRUE_82 && Lufia2FoomyEnabled() &&
            Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_FOOMY))
            patch = LUFIA2_FRUE_FOOMY;
        if (!Lufia2AchievementsHasPatchHash(patch))
            ImGui::TextWrapped("Choose US ROM next to Frue Lufia on the main page to identify your patches.");
        else
            ImGui::TextWrapped("RetroAchievements checks the selected patch at launch. "
                               "Frue Lufia 8.1 has a linked set.");
    } else {
        ImGui::TextWrapped("US and German ROMs share one set. Spanish and Dutch text can use "
                           "an imported US base. Select older imports again once.");
    }
    if (const char *user = Lufia2AchievementsUser()) {
        ImGui::Text("Signed in as %s", user);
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
    ImGui::PopID();
}
