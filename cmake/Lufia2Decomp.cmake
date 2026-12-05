include_guard(GLOBAL)

# Only cfg entries whose 65816 call/return contract was reviewed belong here.
# This deliberately does not consume a runtime coverage JSON/JSONL file.
option(LUFIA2_ENABLE_REVIEWED_AOT
    "Compile reviewed Lufia II CFG roots without profile promotion" ON)

option(LUFIA2_ENABLE_DECOMP
    "Enable verified standalone-decomp replacements when available" ON)
set(LUFIA2_DECOMP_ROOT "" CACHE PATH
    "Lufia2Decomp checkout; otherwise use lib/lufia2-decomp")
option(LUFIA2_DECOMP_REFERENCE_ONLY
    "Expose the decomp dependency without selecting native replacements" OFF)
option(LUFIA2_DECOMP_ALLOW_DRAFT_REPLACEMENTS
    "Allow explicitly opted-in draft replacements for runtime validation" ON)

function(lufia2_write_decomp_fallback_report path reason)
    get_filename_component(_report_dir "${path}" DIRECTORY)
    file(MAKE_DIRECTORY "${_report_dir}")
    file(WRITE "${path}"
        "Lufia II function source report\n"
        "================================\n\n"
        "Standalone decomp replacements used (0):\n"
        "- None\n\n"
        "Semantic replacement status:\n"
        "- ${reason}\n\n"
        "All game functions use the generated static recomp/LLE path.\n")
endfunction()

function(lufia2_prepare_decomp)
    set(options)
    set(one_value_args CFG_DIR OUTPUT_DIR REPORT TEXT_REPORT OUT_CFG_DIR)
    cmake_parse_arguments(DECOMP "${options}" "${one_value_args}" "" ${ARGN})
    foreach(required CFG_DIR OUTPUT_DIR REPORT OUT_CFG_DIR)
        if(NOT DECOMP_${required})
            message(FATAL_ERROR "lufia2_prepare_decomp requires ${required}")
        endif()
    endforeach()

    set(_root "${LUFIA2_DECOMP_ROOT}")
    if(NOT _root AND EXISTS "${CMAKE_SOURCE_DIR}/lib/lufia2-decomp/CMakeLists.txt")
        set(_root "${CMAKE_SOURCE_DIR}/lib/lufia2-decomp")
    endif()

    if(NOT _root)
        message(FATAL_ERROR
            "Lufia2Decomp is required. Initialize lib/lufia2-decomp or set LUFIA2_DECOMP_ROOT.")
    endif()
    if(NOT EXISTS "${_root}/metadata/functions.toml" OR
       NOT EXISTS "${_root}/CMakeLists.txt")
        message(FATAL_ERROR "LUFIA2_DECOMP_ROOT is not a Lufia2Decomp tree: ${_root}")
    endif()

    get_filename_component(_root "${_root}" ABSOLUTE)
    if(NOT TARGET Lufia2::Decomp)
        add_subdirectory("${_root}" "${CMAKE_BINARY_DIR}/_deps/lufia2-decomp")
    endif()
    if(NOT TARGET Lufia2::Decomp)
        message(FATAL_ERROR "Lufia2Decomp did not define Lufia2::Decomp")
    endif()
    if(NOT TARGET Lufia2::ResourceFormat)
        message(FATAL_ERROR "Lufia2Decomp did not define Lufia2::ResourceFormat")
    endif()
    set(LUFIA2_DECOMP_AVAILABLE TRUE PARENT_SCOPE)

    if(NOT LUFIA2_ENABLE_DECOMP)
        message(STATUS "Lufia2 semantic replacements OFF; using source cfg files")
        lufia2_write_decomp_fallback_report(
            "${DECOMP_TEXT_REPORT}" "disabled by LUFIA2_ENABLE_DECOMP=OFF")
        set(${DECOMP_OUT_CFG_DIR} "${DECOMP_CFG_DIR}" PARENT_SCOPE)
        set(LUFIA2_DECOMP_RESOLVED_ROOT "${_root}" PARENT_SCOPE)
        set(LUFIA2_DECOMP_TEXT_REPORT
            "${DECOMP_TEXT_REPORT}" PARENT_SCOPE)
        return()
    endif()

    # Re-run the manifest when metadata or bindings change.
    set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY
        CMAKE_CONFIGURE_DEPENDS
            "${_root}/metadata/functions.toml"
            "${CMAKE_SOURCE_DIR}/recomp/decomp_bindings.toml")

    set(_args)
    if(LUFIA2_DECOMP_REFERENCE_ONLY)
        list(APPEND _args --reference-only)
    endif()
    if(LUFIA2_DECOMP_ALLOW_DRAFT_REPLACEMENTS)
        list(APPEND _args --allow-draft)
    endif()
    execute_process(
        COMMAND
            "${CMAKE_COMMAND}" -E env "PYTHONDONTWRITEBYTECODE=1"
            "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/decomp_manifest.py"
            --decomp-root "${_root}"
            --bindings "${CMAKE_SOURCE_DIR}/recomp/decomp_bindings.toml"
            --cfg-dir "${DECOMP_CFG_DIR}"
            --out-dir "${DECOMP_OUTPUT_DIR}"
            --report "${DECOMP_REPORT}"
            --text-report "${DECOMP_TEXT_REPORT}"
            ${_args}
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        RESULT_VARIABLE _result
        COMMAND_ECHO STDOUT)
    if(NOT _result EQUAL 0)
        message(FATAL_ERROR "Lufia2 decomp manifest generation failed")
    endif()

    set(${DECOMP_OUT_CFG_DIR} "${DECOMP_OUTPUT_DIR}" PARENT_SCOPE)
    set(LUFIA2_DECOMP_RESOLVED_ROOT "${_root}" PARENT_SCOPE)
    set(LUFIA2_DECOMP_TEXT_REPORT "${DECOMP_TEXT_REPORT}" PARENT_SCOPE)
    message(STATUS "Lufia2 decomp source: ${_root}")
    if(LUFIA2_DECOMP_REFERENCE_ONLY)
        message(STATUS "Lufia2 decomp reference-only mode: replacements disabled")
    else()
        if(LUFIA2_DECOMP_ALLOW_DRAFT_REPLACEMENTS)
            message(STATUS "Lufia2 decomp draft validation: explicitly opted-in drafts enabled")
        endif()
        message(STATUS "Lufia2 decomp selection report: ${DECOMP_REPORT}")
    endif()
endfunction()

function(lufia2_add_decomp_bridge target snesrecomp_root)
    # Interpreter-backed subscribers also need this when native decomp is off.
    get_target_property(_host_sources ${target} SOURCES)
    string(REPLACE "\\" "/" _host_sources "${_host_sources}")
    if(NOT _host_sources MATCHES "src/decomp_bridge/host_events[.]c")
        set(_host_events "${CMAKE_SOURCE_DIR}/src/decomp_bridge/host_events.c")
        target_sources(${target} PRIVATE "${_host_events}")
        source_group("Decomp Bridge" FILES "${_host_events}")
    endif()
    if(LUFIA2_DECOMP_TEXT_REPORT)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${LUFIA2_DECOMP_TEXT_REPORT}"
                "$<TARGET_FILE_DIR:${target}>/LUFIA2_FUNCTION_SOURCES.txt")
    endif()
    if(NOT LUFIA2_ENABLE_DECOMP)
        return()
    endif()
    set(_hook_sources
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/actor_bridge.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/session_initializer_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/continuation_entry_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/native_opcode_window.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_action_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_target_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_command_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/actor_scene_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_scene_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_diagnostic.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_diagnostic_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_inventory_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_turn_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_effect_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_timer_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/nmi_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/nmi_display_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/nmi_dma_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_graphics_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_hdma_entries.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/runtime_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/sound_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/frame_wait_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_timing_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/special_menu_entries.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_clear_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/raster_edge_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_spell_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/post_return_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_leaf_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_text_width.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/reset_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_hud_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_interaction_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_line.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_line_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_symbol.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_symbol_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_search.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_search_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_round.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_round_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_outcome.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_outcome_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_session.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_table_session_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/game_result.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/game_result_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/minigame_timed_span.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/board_group_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/split_ripple_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/dissolve_pixel_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/member_change_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/decompress_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_palette_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/special_window_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_leaf_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/fixed_oam_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/fixed_tile_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_sprite_clock.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_action_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_message_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/event_phase_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/event_slot_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/world_frame_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/world_window_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/equipment_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/board_border_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/boot_controller_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/idle_return_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_rectangle_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_rectangle_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_tick_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_frame_children.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/field_frame_requests.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_target_effect_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/gray_palette_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_window_hdma_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_stat_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_continuation_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/special_arithmetic_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/staged_gold_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/party_swap_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/timed_call_return.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/text_scene_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_score_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_animation_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/menu_replay_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/special_fade_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/scene_operation_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/poker_stake_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/poker_stake.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/poker_animation_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/poker_run.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/poker_run_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/poker_player.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/poker_player_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/cursor_payout.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/cursor_payout_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_opening.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/card_opening_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/round_selection.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/round_selection_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/poker_animation.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/main_menu_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/main_menu_selection.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/main_menu_clock.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/main_menu_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/capsule_inventory_hooks.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/game_session.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/game_session_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/stake_dialog.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/stake_dialog_timing.c"
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/text_hooks.c")
    set(_bridge_sources
        "${CMAKE_SOURCE_DIR}/src/decomp_bridge/player_update_bridge.c"
        ${_hook_sources})
    set_property(TARGET ${target} PROPERTY LUFIA2_NATIVE_HOOK_SOURCES ${_hook_sources})
    target_sources(${target} PRIVATE ${_bridge_sources})
    source_group("Decomp Bridge" FILES ${_bridge_sources})
    target_include_directories(${target} PRIVATE
        "${CMAKE_SOURCE_DIR}/recomp"
        "${snesrecomp_root}/runner/src"
        "${snesrecomp_root}/runner/src/snes")
    target_link_libraries(${target} PRIVATE Lufia2::Decomp)
    include("${CMAKE_SOURCE_DIR}/cmake/Lufia2LinearLeafEntries.cmake")
    lufia2_add_linear_leaf_entries(${target} "${snesrecomp_root}")
    include("${CMAKE_SOURCE_DIR}/cmake/Lufia2NmiContinuations.cmake")
    lufia2_add_nmi_continuations(${target} "${snesrecomp_root}")
endfunction()
