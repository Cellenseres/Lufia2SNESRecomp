include_guard(GLOBAL)

function(lufia2_native_fade_wait_available output)
    set(${output} FALSE PARENT_SCOPE)
    set(_header "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/text_print_steps.h")
    set(_source "${LUFIA2_DECOMP_RESOLVED_ROOT}/src/text/text_recovery_command.c")
    set(_build "${LUFIA2_DECOMP_RESOLVED_ROOT}/CMakeLists.txt")
    if(NOT EXISTS "${_header}" OR NOT EXISTS "${_source}" OR NOT EXISTS "${_build}")
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${_header}" "${_source}" "${_build}")
    file(READ "${_header}" _api)
    file(READ "${_source}" _body)
    file(READ "${_build}" _sources)
    if(NOT _api MATCHES "#define[ \t]+LUFIA2_TEXT_RECOVERY_FADE_API[ \t]+1([ \t\r\n]|$)" OR
       NOT _api MATCHES "Lufia2TextRecoveryFadePollStep[(]" OR
       NOT _body MATCHES "Lufia2ExecutionResult[ \r\n]+Lufia2TextRecoveryFadePollStep[(][^;{]*[{]" OR
       NOT _sources MATCHES "src/text/text_recovery_command[.]c")
        return()
    endif()
    set(${output} TRUE PARENT_SCOPE)
endfunction()
