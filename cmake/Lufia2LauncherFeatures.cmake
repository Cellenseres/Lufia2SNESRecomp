include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/Lufia2GameData.cmake")

# Keep fetched UI sources untouched.
function(lufia2_target_launcher_features target)
    set(_overlay
        "${CMAKE_BINARY_DIR}/generated/snesrecomp-platform/recomp-ui/common/backends/imgui/launcher_imgui.cpp")
    file(READ "${_overlay}" _source)
    set(_anchor "    if (hotkeys_p && !stacked_hotkeys) hotkeys_p->draw(m, &th);")
    set(_features [=[
    if (begin_panel("lufia2_features")) {
        eyebrow("LUFIA II RECOMP FEATURES");
        bool fix_sound_menu = Lufia2SoundMenuFixEnabled();
        if (ImGui::Checkbox("Fix Sound menu corruption (Level 0 bug)", &fix_sound_menu))
            Lufia2SoundMenuSetFixEnabled(fix_sound_menu);
        ImGui::TextWrapped(
            "Keeps left/right in CONFIG > MUSIC on Stereo and Mono. "
            "Prevents the original US game's party-data corruption.");
        const char *language = Lufia2LanguageSelected();
        if (Lufia2LanguageAvailable(language) &&
            ImGui::BeginCombo("Game text", Lufia2LanguageLabel(language))) {
            const int count = Lufia2LanguageRefresh(LUFIA2_GAME_DATA_DIRECTORY);
            for (int i = 0; i < count; ++i) {
                const char *name = Lufia2LanguageName(i);
                if (ImGui::Selectable(Lufia2LanguageLabel(name), strcmp(name, language) == 0))
                    Lufia2LanguageSelect(name);
            }
            ImGui::EndCombo();
        }
        static bool frue_rejected = false;
        const bool frue_available = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY);
        bool frue = Lufia2FrueEnabled() && frue_available;
        if (ImGui::Checkbox("Frue Lufia Experience", &frue)) {
            Lufia2FrueSetEnabled(frue);
            if (frue && !frue_available) {
                Lufia2FrueSetEnabled(false);
                ui_pick_file(m, "Select Frue Lufia 8.2", {"*.zip", "*.ips"},
                             "Frue Lufia 8.2 (ZIP or IPS)", [](const char *path) {
                    if (!path)
                        return;
                    frue_rejected = !Lufia2FrueImport(LUFIA2_GAME_DATA_DIRECTORY, path);
                    Lufia2FrueSetEnabled(!frue_rejected);
                });
            }
        }
        ImGui::TextWrapped(
            "Balance changes and fixes of the Frue Lufia 8.2 patch by Artemis. "
            "English also gets its new translation.");
        if (frue_rejected)
            ImGui::TextWrapped("This file is not Frue Lufia 8.2.");
        else if (!frue_available)
            ImGui::TextWrapped("Asks once for the patch, as ZIP or IPS file.");
    }
    end_panel();
    ImGui::Spacing();
    if (hotkeys_p && !stacked_hotkeys) hotkeys_p->draw(m, &th);
]=])
    string(FIND "${_source}" "${_anchor}" _pos)
    if(_pos EQUAL -1)
        message(FATAL_ERROR "The pinned recomp-ui Settings context changed")
    endif()
    string(REPLACE "${_anchor}" "${_features}" _source "${_source}")
    set(_reset "            launcher_model_restore_defaults(m);")
    string(FIND "${_source}" "${_reset}" _pos)
    if(_pos EQUAL -1)
        message(FATAL_ERROR "The pinned recomp-ui Defaults context changed")
    endif()
    string(REPLACE "${_reset}"
        "${_reset}\n            Lufia2SoundMenuSetFixEnabled(true);\n            Lufia2LanguageSelect(\"\");\n            Lufia2LanguageRefresh(LUFIA2_GAME_DATA_DIRECTORY);\n            Lufia2FrueSetEnabled(false);"
        _source "${_source}")
    file(WRITE "${_overlay}"
        "#include \"patches/lufia2_sound_menu.h\"\n#include \"src/lufia2_game_data.h\"\n${_source}")
    lufia2_target_game_data(${target})
endfunction()
