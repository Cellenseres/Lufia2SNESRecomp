include_guard(GLOBAL)

function(lufia2_field_region_continuations_available output)
    set(${output} FALSE PARENT_SCOPE)
    set(_header "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/field_region_continuations.h")
    set(_source "${LUFIA2_DECOMP_RESOLVED_ROOT}/src/field/field_triggers.c")
    if(NOT EXISTS "${_header}" OR NOT EXISTS "${_source}")
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_header}" "${_source}")
    file(READ "${_header}" _api)
    file(READ "${_source}" _body)
    if(NOT _api MATCHES "#define[ \t]+LUFIA2_FIELD_REGION_CONTINUATIONS[ \t]+1([ \t\r\n]|$)" OR
       NOT _api MATCHES "Lufia2FieldContinueRegionProbe[(]" OR
       NOT _body MATCHES "Lufia2ExecutionResult[ \r\n]+Lufia2FieldContinueRegionProbe[(]")
        return()
    endif()
    set(_metadata "${LUFIA2_DECOMP_RESOLVED_ROOT}/metadata/functions.toml")
    if(NOT EXISTS "${_metadata}")
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_metadata}")
    file(READ "${_metadata}" _contracts)
    string(REGEX MATCH
        "\\[\\[function\\]\\][^[]*name[ \t]*=[ \t]*\"Lufia2FieldTriggerUpdateWithServices\"[^[]*"
        _contract "${_contracts}")
    if(NOT _contract MATCHES "address[ \t]*=[ \t]*\"83:81C6\"" OR
       NOT _contract MATCHES "status[ \t]*=[ \t]*\"verified\"")
        return()
    endif()
    set(${output} TRUE PARENT_SCOPE)
endfunction()
