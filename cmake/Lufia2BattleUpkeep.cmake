include_guard(GLOBAL)

function(lufia2_battle_upkeep_available output)
    set(${output} FALSE PARENT_SCOPE)
    set(_header "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/battle_upkeep_steps.h")
    set(_source "${LUFIA2_DECOMP_RESOLVED_ROOT}/src/battle/battle_frame_input.c")
    if(NOT EXISTS "${_header}" OR NOT EXISTS "${_source}")
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_header}" "${_source}")
    file(READ "${_header}" _api)
    file(READ "${_source}" _body)
    if(NOT _api MATCHES "#define[ \t]+LUFIA2_BATTLE_UPKEEP_STEPS[ \t]+1([ \t\r\n]|$)" OR
       NOT _api MATCHES "Lufia2BattleContinueFrameUpkeep[(]" OR
       NOT _body MATCHES "Lufia2ExecutionResult[ \r\n]+Lufia2BattleContinueFrameUpkeep[(]")
        return()
    endif()
    set(_metadata "${LUFIA2_DECOMP_RESOLVED_ROOT}/metadata/functions.toml")
    if(NOT EXISTS "${_metadata}")
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_metadata}")
    file(READ "${_metadata}" _contracts)
    string(REGEX MATCH
        "\\[\\[function\\]\\][^[]*name[ \t]*=[ \t]*\"Lufia2BattleFrameInput\"[^[]*"
        _contract "${_contracts}")
    if(NOT _contract MATCHES "address[ \t]*=[ \t]*\"85:EC81\"" OR
       NOT _contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
        return()
    endif()
    set(${output} TRUE PARENT_SCOPE)
endfunction()

function(lufia2_compose_battle_upkeep output source)
    set(_marker "        const uint8_t  op = bridge_bus_read(cpu, pc_before);")
    string(REGEX MATCHALL "const uint8_t  op = bridge_bus_read[(]cpu, pc_before[)]"
        _matches "${source}")
    list(LENGTH _matches _count)
    string(FIND "${source}" "${_marker}" _position)
    if(NOT _count EQUAL 1 OR _position EQUAL -1 OR
       source MATCHES "battle_upkeep_owner[.]inc|Lufia2DecompBattleUpkeepCanResume")
        message(FATAL_ERROR "Battle upkeep continuation requires one reviewed opcode boundary")
    endif()
    string(REPLACE "${_marker}"
        "#include \"${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_upkeep_owner.inc\"\n${_marker}"
        _text "${source}")
    string(PREPEND _text
        "#define LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER 1\n#include \"${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_upkeep_owner.h\"\n")
    string(APPEND _text
        "\n#include \"${CMAKE_SOURCE_DIR}/src/decomp_bridge/battle_upkeep_owner_runtime.inc\"\n")
    set(${output} "${_text}" PARENT_SCOPE)
endfunction()
