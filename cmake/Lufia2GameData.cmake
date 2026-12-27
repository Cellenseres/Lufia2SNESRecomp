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
    set(_patches "")
    foreach(_name EuropeDe EuropeEs EuropeNl Japan FrueEnglish FrueEurope FrueJapan
            Frue81English Frue81Europe Frue81Japan FoomyEnglish FoomyEurope FoomyJapan)
        string(REGEX REPLACE "([a-z0-9])([A-Z])" "\\1_\\2" _file "${_name}")
        string(TOLOWER "${_file}" _file)
        set(_patch "${CMAKE_SOURCE_DIR}/patches/data/${_file}.bps")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_patch}")
        file(READ "${_patch}" _bytes HEX)
        string(REGEX REPLACE "(................................)" "\\1\n" _bytes "${_bytes}")
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_bytes}")
        string(APPEND _patches
            "static const uint8_t kLufia2${_name}[] = {\n${_bytes}};\n")
    endforeach()
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/lufia2_import_patches.h"
        CONTENT "${_patches}" @ONLY)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
    target_sources(${target} PRIVATE "${CMAKE_SOURCE_DIR}/src/lufia2_game_data.c")
endfunction()
