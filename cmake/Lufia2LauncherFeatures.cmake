include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/Lufia2Achievements.cmake")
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
        const bool frue_installed = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY);
        bool frue = Lufia2FrueEnabled() && frue_installed;
        ImGui::BeginDisabled(!frue_installed);
        if (ImGui::Checkbox("Frue Lufia Experience", &frue))
            Lufia2FrueSetEnabled(frue);
        ImGui::EndDisabled();
        ImGui::TextWrapped(
            "Balance changes and fixes of the Frue Lufia 8.2 patch by Artemis. "
            "English also gets its new translation.");
        const bool foomy_installed = Lufia2FoomyAvailable(LUFIA2_GAME_DATA_DIRECTORY);
        bool foomy = Lufia2FoomyEnabled() && foomy_installed;
        ImGui::BeginDisabled(!frue || !foomy_installed);
        if (ImGui::Checkbox("The Wrath of Foomy", &foomy))
            Lufia2FoomySetEnabled(foomy);
        ImGui::EndDisabled();
        ImGui::TextWrapped("Foomy replaces the last boss and is much harder. Needs Frue Lufia.");
        if (!frue_installed || !foomy_installed)
            ImGui::TextWrapped("Install the patch on the main page first.");
    }
    end_panel();
    ImGui::Spacing();
    if (begin_panel("lufia2_achievements")) {
        eyebrow("RETROACHIEVEMENTS");
        Lufia2AchievementsDrawSettings();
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
    set(_game_card_end "        draw_save_row(m, th);\n    }\n    end_panel();")
    set(_frue_row [=[
        draw_save_row(m, th);
    }
    static bool frue_rejected = false;
    const bool frue_installed = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY);
    const bool frue_complete = frue_installed &&
        Lufia2FoomyAvailable(LUFIA2_GAME_DATA_DIRECTORY);
    ImGui::Dummy(ImVec2(0, px(4)));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(col(th.text_muted), "Frue Lufia");
    ImGui::SameLine(px(110));
    if (frue_complete)
        ImGui::TextColored(col(th.good), "8.2 installed");
    else if (frue_rejected)
        ImGui::TextColored(col(th.warn), "not Frue Lufia 8.2");
    else if (frue_installed)
        ImGui::TextColored(col(th.good), "8.2 without Foomy");
    else
        ImGui::TextColored(col(th.text_muted), "not installed");
    if (!frue_complete) {
        const float width = px(84);
        ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - width);
        if (ImGui::Button("Install", ImVec2(width, px(30))))
            ui_pick_file(m, "Select Frue Lufia 8.2", {"*.zip", "*.ips"},
                         "Frue Lufia 8.2 (ZIP or IPS)", [](const char *path) {
                if (path)
                    frue_rejected = !Lufia2FrueImport(LUFIA2_GAME_DATA_DIRECTORY, path);
            });
    }
    end_panel();]=])
    string(FIND "${_source}" "${_game_card_end}" _pos)
    if(_pos EQUAL -1)
        message(FATAL_ERROR "The pinned recomp-ui game card context changed")
    endif()
    string(REPLACE "${_game_card_end}" "${_frue_row}" _source "${_source}")
    # The art shrinks by the height of the new row.
    set(_reserve "        reserve += draw_home_files(m, th, availw, /*measure=*/true);")
    string(FIND "${_source}" "${_reserve}" _pos)
    if(_pos EQUAL -1)
        message(FATAL_ERROR "The pinned recomp-ui artwork context changed")
    endif()
    string(REPLACE "${_reserve}" "${_reserve}\n        reserve += px(46.0f);" _source "${_source}")
    set(_reset "            launcher_model_restore_defaults(m);")
    string(FIND "${_source}" "${_reset}" _pos)
    if(_pos EQUAL -1)
        message(FATAL_ERROR "The pinned recomp-ui Defaults context changed")
    endif()
    string(REPLACE "${_reset}"
        "${_reset}\n            Lufia2SoundMenuSetFixEnabled(true);\n            Lufia2LanguageSelect(\"\");\n            Lufia2LanguageRefresh(LUFIA2_GAME_DATA_DIRECTORY);\n            Lufia2FrueSetEnabled(false);\n            Lufia2FoomySetEnabled(false);"
        _source "${_source}")
    file(WRITE "${_overlay}"
        "#include \"patches/lufia2_sound_menu.h\"\n#include \"src/lufia2_game_data.h\"\n#include \"src/achievements/client.h\"\n${_source}")
    lufia2_target_game_data(${target})
    lufia2_target_achievements(${target})
endfunction()
