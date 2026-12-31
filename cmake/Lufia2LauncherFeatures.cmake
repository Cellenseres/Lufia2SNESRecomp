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
        const bool has81 = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_81);
        const bool has82 = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_82);
        if (has81 && has82 &&
            ImGui::BeginCombo("Frue version", Lufia2FrueSelected() == LUFIA2_FRUE_81 ? "8.1" : "8.2")) {
            if (ImGui::Selectable("8.1", Lufia2FrueSelected() == LUFIA2_FRUE_81))
                Lufia2FrueSelect(LUFIA2_FRUE_81);
            if (ImGui::Selectable("8.2", Lufia2FrueSelected() == LUFIA2_FRUE_82))
                Lufia2FrueSelect(LUFIA2_FRUE_82);
            ImGui::EndCombo();
        }
        const bool version81 = Lufia2FrueSelected() == LUFIA2_FRUE_81;
        const bool installed = version81 ? has81 : has82;
        const bool ready = !version81 || Lufia2Frue81Ready(LUFIA2_GAME_DATA_DIRECTORY);
        bool frue = Lufia2FrueEnabled() && installed;
        ImGui::BeginDisabled(!installed || (!ready && !frue));
        if (ImGui::Checkbox("Frue Lufia Experience", &frue))
            Lufia2FrueSetEnabled(frue);
        ImGui::EndDisabled();
        if (installed && !ready)
            ImGui::TextWrapped("Select US ROM next to Frue Lufia on the main page to finish installing 8.1.");
        else
            ImGui::TextWrapped("Balance changes and fixes by Artemis. English also gets a new translation.");
        if (!version81) {
            const bool bonus = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_FOOMY);
            bool foomy = Lufia2FoomyEnabled() && bonus;
            ImGui::BeginDisabled(!frue || !bonus);
            if (ImGui::Checkbox("The Wrath of Foomy", &foomy))
                Lufia2FoomySetEnabled(foomy);
            ImGui::EndDisabled();
            ImGui::TextWrapped("Foomy replaces the last boss. Install the full 8.2 ZIP to add it.");
        }
    }
    end_panel();
    ImGui::Spacing();
#ifndef LUFIA2_NO_ACHIEVEMENTS
    if (begin_panel("lufia2_achievements")) {
        eyebrow("RETROACHIEVEMENTS");
        Lufia2AchievementsDrawSettings();
    }
    end_panel();
    ImGui::Spacing();
#endif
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
    static const char *frue_error = nullptr;
    const bool has81 = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_81);
    const bool has82 = Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_82);
    const bool needs_rom = has81 && !Lufia2Frue81Ready(LUFIA2_GAME_DATA_DIRECTORY);
    ImGui::Dummy(ImVec2(0, px(4)));
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(col(th.text_muted), "Frue Lufia");
    ImGui::SameLine(px(110));
    if (frue_error)
        ImGui::TextColored(col(th.warn), "%s", frue_error);
    else if (needs_rom)
        ImGui::TextColored(col(th.warn), "8.1 needs ROM");
    else if (has81 || has82)
        ImGui::TextColored(col(th.good), "%s", has81 && has82 ? "8.1 + 8.2" : has81 ? "8.1" : "8.2");
    else
        ImGui::TextColored(col(th.text_muted), "not installed");
    const float width = px(84);
    const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    if (has81 || has82) {
        ImGui::SameLine(right - width * 2 - px(8));
        if (ImGui::Button("US ROM", ImVec2(width, px(30))))
            ui_pick_file(m, "Select the original US ROM", {"*.sfc", "*.smc"},
                         "Lufia II (USA)", [](const char *path) {
                if (path)
                    frue_error = Lufia2FruePrepareFromFile(path) ? nullptr : "Check US ROM";
            });
        ImGui::SetItemTooltip("Select the original US ROM once for 8.1 and achievement detection.");
    }
    ImGui::SameLine(right - width);
    if (ImGui::Button("Install", ImVec2(width, px(30))))
        ui_pick_file(m, "Select Frue Lufia", {"*.zip", "*.ips", "*.bps"},
                     "Frue Lufia 8.1 (BPS) or 8.2 (IPS), ZIP accepted", [m](const char *path) {
            if (!path)
                return;
            frue_error = Lufia2FrueImport(LUFIA2_GAME_DATA_DIRECTORY, path) ? nullptr : "Check patch";
            if (!frue_error && m->rom_full[0])
                Lufia2FruePrepareFromFile(m->rom_full);
        });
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
    set(_capture "            if (try_capture(m, ev)) continue;")
    string(FIND "${_source}" "${_capture}" _pos)
    if(_pos EQUAL -1)
        message(FATAL_ERROR "The pinned recomp-ui input capture context changed")
    endif()
    string(REPLACE "${_capture}"
        "            if (Lufia2AchievementCaptureKey(&ev)) continue;\n${_capture}"
        _source "${_source}")
    set(_reset "            launcher_model_restore_defaults(m);")
    string(FIND "${_source}" "${_reset}" _pos)
    if(_pos EQUAL -1)
        message(FATAL_ERROR "The pinned recomp-ui Defaults context changed")
    endif()
    string(REPLACE "${_reset}"
        "${_reset}\n            Lufia2SoundMenuSetFixEnabled(true);\n            Lufia2LanguageSelect(\"\");\n            Lufia2LanguageRefresh(LUFIA2_GAME_DATA_DIRECTORY);\n            Lufia2FrueSelect(Lufia2FrueAvailable(LUFIA2_GAME_DATA_DIRECTORY, LUFIA2_FRUE_82) ? LUFIA2_FRUE_82 : LUFIA2_FRUE_81);\n            Lufia2FrueSetEnabled(false);\n            Lufia2FoomySetEnabled(false);\n            Lufia2UnlockSetSoundEnabled(true);\n            Lufia2AchievementSetKey(nullptr);"
        _source "${_source}")
    file(WRITE "${_overlay}"
        "#include \"patches/lufia2_sound_menu.h\"\n#include \"src/lufia2_game_data.h\"\n#include \"src/achievements/client.h\"\n#include \"src/achievements/menu.h\"\n#include \"src/achievements/unlock.h\"\n${_source}")
    lufia2_target_game_data(${target})
    lufia2_target_achievements(${target})
endfunction()
