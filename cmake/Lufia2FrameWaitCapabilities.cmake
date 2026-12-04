function(lufia2_frame_wait_capabilities out _api _metadata)
    set(_definitions)
    set(_frame_polls FALSE)
    if(_api MATCHES "Lufia2FrameWaitPollStep[(]")
        set(_frame_polls TRUE)
        foreach(_frame_address IN ITEMS "82:93C2" "83:900C" "8E:B550"
                                        "86:8B48" "86:974F")
            string(REGEX MATCH
                "\\[\\[function\\]\\][^[]*address[ \t]*=[ \t]*\"${_frame_address}\"[^[]*"
                _frame_contract "${_metadata}")
            if(NOT _frame_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
                set(_frame_polls FALSE)
            endif()
        endforeach()
    endif()
    if(_frame_polls)
        list(APPEND _definitions LUFIA2_HAVE_NATIVE_FRAME_POLL_RUNS=1)
        string(REGEX MATCH
            "\\[\\[function\\]\\][^[]*address[ \t]*=[ \t]*\"84:8D4D\"[^[]*"
            _cave_wait_contract "${_metadata}")
        if(_api MATCHES "Lufia2FrameWaitCounterStep[(]" AND
           _cave_wait_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
            list(APPEND _definitions LUFIA2_HAVE_NATIVE_FRAME_COUNTER_STEPS=1)
            string(REGEX MATCH
                "\\[\\[function\\]\\][^[]*address[ \t]*=[ \t]*\"80:BF0B\"[^[]*"
                _text_wait_contract "${_metadata}")
            if(_api MATCHES "Lufia2TextWaitForNextFrame[(]" AND
               _text_wait_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
                list(APPEND _definitions LUFIA2_HAVE_NATIVE_TEXT_FRAME_WAIT=1)
            endif()
            set(_additional_waits FALSE)
            if(_api MATCHES "Lufia2FrameWaitAdditionalStep[(]")
                set(_additional_waits TRUE)
                foreach(_wait_address IN ITEMS "80:9378" "84:A5A8" "8E:B288"
                                              "84:8363" "85:851C" "85:EC81" "8E:C1DE")
                    string(REGEX MATCH
                        "\\[\\[function\\]\\][^[]*address[ \t]*=[ \t]*\"${_wait_address}\"[^[]*"
                        _wait_contract "${_metadata}")
                    if(NOT _wait_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
                        set(_additional_waits FALSE)
                    endif()
                endforeach()
            endif()
            if(_additional_waits)
                list(APPEND _definitions LUFIA2_HAVE_NATIVE_ADDITIONAL_FRAME_WAITS=1)
            endif()
        endif()
    endif()
    set(_cursor_header "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/menu_input_phase.h")
    if(_frame_polls AND EXISTS "${_cursor_header}")
        file(READ "${_cursor_header}" _cursor_api)
        string(REGEX MATCH
            "\\[\\[function\\]\\][^[]*name[ \t]*=[ \t]*\"Lufia2MenuInputLoop\"[^[]*"
            _cursor_contract "${_metadata}")
        if(_cursor_api MATCHES "Lufia2MenuPrepareCursorPoll[(]" AND
           _cursor_contract MATCHES "address[ \t]*=[ \t]*\"82:8B08\"" AND
           _cursor_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
            list(APPEND _definitions LUFIA2_HAVE_NATIVE_MENU_CURSOR_POLL=1)
        endif()
    endif()
    set(_save_header "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/frame_wait.h")
    if(_frame_polls AND EXISTS "${_save_header}")
        file(READ "${_save_header}" _save_api)
        set(_save_steps TRUE)
        if(NOT _save_api MATCHES "Lufia2FrameWaitSaveRegistersStep[(]")
            set(_save_steps FALSE)
        endif()
        foreach(_save_owner IN ITEMS
                "Lufia2WaitMenuFrameChange|82:93C2"
                "Lufia2MenuWaitForNextFrame|86:8B48"
                "Lufia2WorldWaitForNextFrame|86:974F"
                "Lufia2WaitFramePreserveStatus|80:9378"
                "Lufia2WaitFramePreserveAccumulator|84:A5A8")
            string(REPLACE "|" ";" _save_fields "${_save_owner}")
            list(GET _save_fields 0 _save_name)
            list(GET _save_fields 1 _save_address)
            string(REGEX MATCH
                "\\[\\[function\\]\\][^[]*name[ \t]*=[ \t]*\"${_save_name}\"[^[]*"
                _save_contract "${_metadata}")
            if(NOT _save_contract MATCHES "address[ \t]*=[ \t]*\"${_save_address}\"" OR
               NOT _save_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
                set(_save_steps FALSE)
            endif()
        endforeach()
        if(_save_steps)
            list(APPEND _definitions LUFIA2_HAVE_NATIVE_FRAME_SAVE_STEPS=1)
        endif()
    endif()
    set(_session_initializers_ready ${_frame_polls})
    foreach(_initializer_spec
        "84:9C9B|Lufia2BattleInitializePreviewBackground|battle.h|battle/battle_frame_setup.c"
        "86:920E|Lufia2WorldMapRunFixedStartSession|world_map.h|world/world_scene.c")
        string(REPLACE "|" ";" _initializer_fields "${_initializer_spec}")
        list(GET _initializer_fields 0 _initializer_address)
        list(GET _initializer_fields 1 _initializer_name)
        list(GET _initializer_fields 2 _initializer_header)
        list(GET _initializer_fields 3 _initializer_source)
        string(REGEX MATCH
            "\\[\\[function\\]\\][^[]*name[ \t]*=[ \t]*\"${_initializer_name}\"[^[]*"
            _initializer_contract "${_metadata}")
        if(NOT _initializer_contract MATCHES "address[ \t]*=[ \t]*\"${_initializer_address}\"" OR
           NOT _initializer_contract MATCHES "entry_mx[ \t]*=[ \t]*\"M1X0\"" OR
           NOT _initializer_contract MATCHES "exit_mx[ \t]*=[ \t]*\"M1X0\"" OR
           NOT _initializer_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
            set(_session_initializers_ready FALSE)
        endif()
        foreach(_initializer_path
            "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/${_initializer_header}"
            "${LUFIA2_DECOMP_RESOLVED_ROOT}/src/${_initializer_source}")
            if(EXISTS "${_initializer_path}")
                file(READ "${_initializer_path}" _initializer_text)
                if(NOT _initializer_text MATCHES "${_initializer_name}[(]")
                    set(_session_initializers_ready FALSE)
                endif()
            else()
                set(_session_initializers_ready FALSE)
            endif()
        endforeach()
    endforeach()
    if(_session_initializers_ready)
        list(APPEND _definitions LUFIA2_HAVE_NATIVE_SESSION_INITIALIZERS=1)
    endif()
    set(_dissolve_header "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/battle.h")
    set(_dissolve_source "${LUFIA2_DECOMP_RESOLVED_ROOT}/src/battle/battle_transition_setup.c")
    if(_frame_polls AND EXISTS "${_dissolve_header}" AND EXISTS "${_dissolve_source}")
        file(READ "${_dissolve_header}" _dissolve_api)
        file(READ "${_dissolve_source}" _dissolve_implementation)
        string(REGEX MATCH
            "\\[\\[function\\]\\][^[]*name[ \t]*=[ \t]*\"Lufia2BattleRunDissolveEffect\"[^[]*"
            _dissolve_contract "${_metadata}")
        string(REGEX MATCH
            "\\[\\[function\\]\\][^[]*name[ \t]*=[ \t]*\"Lufia2BattleRunDissolveTransition\"[^[]*"
            _dissolve_transition_contract "${_metadata}")
        if(_dissolve_api MATCHES "LUFIA2_BATTLE_DISSOLVE_PIXEL_API[ \t]+1" AND
           _dissolve_api MATCHES "Lufia2BattleRunDissolveEffectWithBudget[(]" AND
           _dissolve_api MATCHES "Lufia2BattleContinueDissolveMask[(]" AND
           _dissolve_api MATCHES "Lufia2BattleRunDissolveTransitionWithBudget[(]" AND
           _dissolve_implementation MATCHES "Lufia2BattleContinueDissolveMask[(][^;{]*[{]" AND
           _dissolve_contract MATCHES "address[ \t]*=[ \t]*\"85:E7C5\"" AND
           _dissolve_contract MATCHES "entry_mx[ \t]*=[ \t]*\"M1X0\"" AND
           _dissolve_contract MATCHES "exit_mx[ \t]*=[ \t]*\"M1X0\"" AND
           _dissolve_contract MATCHES "status[ \t]*=[ \t]*\"verified\"" AND
           _dissolve_transition_contract MATCHES "address[ \t]*=[ \t]*\"85:E8E8\"" AND
           _dissolve_transition_contract MATCHES "entry_mx[ \t]*=[ \t]*\"M1X0\"" AND
           _dissolve_transition_contract MATCHES "exit_mx[ \t]*=[ \t]*\"M1X0\"" AND
           _dissolve_transition_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
            list(APPEND _definitions LUFIA2_HAVE_NATIVE_DISSOLVE_SETUP=1)
        endif()
    endif()
    set(_rectangle_header "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/menu_rectangle.h")
    if(_frame_polls AND EXISTS "${_rectangle_header}")
        file(READ "${_rectangle_header}" _rectangle_api)
        string(REGEX MATCH
            "\\[\\[function\\]\\][^[]*name[ \t]*=[ \t]*\"Lufia2MenuClearLayerRectangle\"[^[]*"
            _rectangle_contract "${_metadata}")
        if(_rectangle_api MATCHES "Lufia2MenuClearLayerRectangleStep[(]" AND
           _rectangle_contract MATCHES "address[ \t]*=[ \t]*\"82:83B5\"" AND
           _rectangle_contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
            list(APPEND _definitions LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_STEPS=1)
            set(_rectangle_source "${LUFIA2_DECOMP_RESOLVED_ROOT}/src/menu/menu_tile_clear.c")
            if(EXISTS "${_rectangle_source}" AND _rectangle_api MATCHES "Lufia2MenuClearLayerRectangleColumns[(]")
                file(READ "${_rectangle_source}" _rectangle_implementation)
                if(_rectangle_implementation MATCHES "Lufia2MenuClearLayerRectangleColumns[(][^;{]*[{]")
                    list(APPEND _definitions LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_SPANS=1)
                endif()
            endif()
        endif()
    endif()
    set(${out} "${_definitions}" PARENT_SCOPE)
endfunction()
