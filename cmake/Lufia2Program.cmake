include_guard(GLOBAL)

# The game's code comes from the listings in recomp/program, so a build needs no ROM.
function(lufia2_assemble_program release image_var)
    set(_script "${CMAKE_SOURCE_DIR}/scripts/program_listing.py")
    set(_listing "${CMAKE_SOURCE_DIR}/recomp/program/${release}.asm")
    set(_image "${CMAKE_BINARY_DIR}/generated/program/${release}.bin")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${_script}" "${_listing}" "${CMAKE_SOURCE_DIR}/scripts/cfg65816.py")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env "PYTHONDONTWRITEBYTECODE=1"
        "${Python3_EXECUTABLE}" "${_script}" "${_listing}" "${_image}"
        RESULT_VARIABLE _result)
    if(NOT _result EQUAL 0)
        message(FATAL_ERROR "Could not assemble ${_listing}")
    endif()
    set(${image_var} "${_image}" PARENT_SCOPE)
endfunction()
