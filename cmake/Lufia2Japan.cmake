include_guard(GLOBAL)

set(LUFIA2_JAPANESE_ROM "${CMAKE_SOURCE_DIR}/lufia2-jp.sfc" CACHE FILEPATH
    "Path to the Estpolis Denki II ROM; without it the build cannot run the Japanese release")

# The Japanese release has its own code, so its steps come from its own ROM.
function(lufia2_add_japanese_program target sources_var)
    if(NOT EXISTS "${LUFIA2_JAPANESE_ROM}")
        message(STATUS "Lufia2 Japanese release OFF: ${LUFIA2_JAPANESE_ROM} not found")
        return()
    endif()
    file(SHA1 "${LUFIA2_JAPANESE_ROM}" _hash)
    if(NOT _hash STREQUAL "fb532e487094037aba6cffa0f3d922383e73cb5f")
        message(FATAL_ERROR "LUFIA2_JAPANESE_ROM is not the clean Estpolis Denki II release.")
    endif()
    set(_script "${CMAKE_SOURCE_DIR}/scripts/japanese_program.py")
    set(_output "${CMAKE_BINARY_DIR}/generated/decomp-nmi/japanese_program.c")
    add_custom_command(OUTPUT "${_output}"
        COMMAND "${CMAKE_COMMAND}" -E env "PYTHONDONTWRITEBYTECODE=1"
            "${Python3_EXECUTABLE}" "${_script}" "${LUFIA2_JAPANESE_ROM}" "${_output}"
        DEPENDS "${_script}" "${CMAKE_SOURCE_DIR}/scripts/native_continuations.py"
            "${CMAKE_SOURCE_DIR}/scripts/cfg65816.py" "${CMAKE_SOURCE_DIR}/scripts/port_routines.py"
            "${LUFIA2_JAPANESE_ROM}"
        COMMENT "Generating the native Japanese program"
        VERBATIM)
    target_compile_definitions(${target} PRIVATE LUFIA2_HAVE_JAPANESE_PROGRAM=1)
    set(${sources_var} ${${sources_var}} "${_output}" "${CMAKE_SOURCE_DIR}/src/lufia2_program.c" PARENT_SCOPE)
    message(STATUS "Lufia2 Japanese release ON")
endfunction()
