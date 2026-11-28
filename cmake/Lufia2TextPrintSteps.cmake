include_guard(GLOBAL)

function(lufia2_text_print_steps_available output)
    set(${output} FALSE PARENT_SCOPE)
    set(_header "${LUFIA2_DECOMP_RESOLVED_ROOT}/include/lufia2/text_print_steps.h")
    set(_source "${LUFIA2_DECOMP_RESOLVED_ROOT}/src/text/text_engine.c")
    if(NOT EXISTS "${_header}" OR NOT EXISTS "${_source}")
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_header}" "${_source}")
    file(READ "${_header}" _api)
    file(READ "${_source}" _body)
    if(NOT _api MATCHES "#define[ \t]+LUFIA2_TEXT_PRINT_STEPS_API[ \t]+1([ \t\r\n]|$)" OR
       NOT _api MATCHES "#define[ \t]+LUFIA2_TEXT_PRINT_MAX_OPCODES[ \t]+20u([ \t\r\n]|$)" OR
       NOT _api MATCHES "#define[ \t]+LUFIA2_TEXT_LOOP_STEPS_API[ \t]+1([ \t\r\n]|$)" OR
       NOT _api MATCHES "#define[ \t]+LUFIA2_TEXT_LOOP_MAX_OPCODES[ \t]+22u([ \t\r\n]|$)" OR
       NOT _api MATCHES "Lufia2TextEngineLoopStep[(]" OR
       NOT _body MATCHES "Lufia2ExecutionResult[ \r\n]+Lufia2TextEngineLoopStep[(][^;{]*[{]" OR
       NOT _api MATCHES "Lufia2TextPrintStep[(]" OR
       NOT _body MATCHES "Lufia2ExecutionResult[ \r\n]+Lufia2TextPrintStep[(][^;{]*[{]")
        return()
    endif()
    set(_build "${LUFIA2_DECOMP_RESOLVED_ROOT}/CMakeLists.txt")
    if(NOT EXISTS "${_build}")
        return()
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_build}")
    file(READ "${_build}" _sources)
    if(NOT _sources MATCHES "src/text/text_engine[.]c")
        return()
    endif()
    set(${output} TRUE PARENT_SCOPE)
endfunction()
