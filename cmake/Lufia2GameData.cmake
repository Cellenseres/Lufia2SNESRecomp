include_guard(GLOBAL)

# Reports reads of image bytes that no exported file provides.
function(lufia2_target_game_data target)
    get_target_property(_sources ${target} SOURCES)
    set(_runtime ${_sources})
    list(FILTER _runtime INCLUDE REGEX "/generated/.*/common_rtl\\.c$")
    list(LENGTH _runtime _count)
    if(NOT _count EQUAL 1)
        message(FATAL_ERROR "Game data expects one generated common_rtl.c")
    endif()
    file(READ "${_runtime}" _source)
    set(_old "  return mapped ? mapped : (uint8 *)&g_rom[0];")
    string(FIND "${_source}" "${_old}" _at)
    if(_at EQUAL -1)
        message(FATAL_ERROR "The pinned RomPtr context changed")
    endif()
    string(REPLACE "${_old}"
        "  if (mapped && *mapped == LUFIA2_GAME_DATA_GAP)\n    Lufia2GameDataCheckRead(g_snes->cart->rom, mapped, addr);\n${_old}"
        _source "${_source}")
    file(WRITE "${_runtime}" "#include \"src/lufia2_game_data.h\"\n${_source}")
    target_sources(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/lufia2_game_data.c")
endfunction()
