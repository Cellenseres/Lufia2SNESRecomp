include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/Lufia2Program.cmake")

function(lufia2_add_japanese_program target sources_var)
    lufia2_assemble_program(japan _image)
    set(_script "${CMAKE_SOURCE_DIR}/scripts/japanese_program.py")
    set(_output "${CMAKE_BINARY_DIR}/generated/decomp-nmi/japanese_program.c")
    add_custom_command(OUTPUT "${_output}"
        COMMAND "${CMAKE_COMMAND}" -E env "PYTHONDONTWRITEBYTECODE=1"
            "${Python3_EXECUTABLE}" "${_script}" "${_image}" "${_output}"
        DEPENDS "${_script}" "${CMAKE_SOURCE_DIR}/scripts/native_continuations.py"
            "${CMAKE_SOURCE_DIR}/scripts/cfg65816.py" "${CMAKE_SOURCE_DIR}/scripts/port_routines.py"
            "${CMAKE_SOURCE_DIR}/scripts/frue_routines.py"
            "${_image}"
        COMMENT "Generating the native Japanese program"
        VERBATIM)
    target_compile_definitions(${target} PRIVATE LUFIA2_HAVE_JAPANESE_PROGRAM=1)
    set(${sources_var} ${${sources_var}} "${_output}" "${CMAKE_SOURCE_DIR}/src/lufia2_program.c" PARENT_SCOPE)
endfunction()
